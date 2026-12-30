// A field of tentacles, each bent by eight joints in its own way. The lines along their joints are debug lines: hold
// Space to see them.

#include "loading.hpp"
#include "sample.hpp"

#include <bytee/render/color.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace core = bytee::core;
namespace math = bytee::math;
namespace platform = bytee::platform;
namespace render = bytee::render;

namespace {

constexpr std::size_t k_joints = 8;
constexpr float k_joint_length = 0.35f;
constexpr int k_side = 12;

using Pose = std::array<math::Mat4, k_joints>; // of the joints: where they are, not yet relative to the rest pose

// A cone standing on the ground; every vertex moves with the two joints nearest to it.
render::MeshData make_tentacle() {
    constexpr std::uint32_t k_rings = 40;
    constexpr std::uint32_t k_segments = 16;
    constexpr float k_height = k_joint_length * k_joints;
    render::MeshData mesh;
    for (std::uint32_t ring = 0; ring <= k_rings; ++ring) {
        const float up = static_cast<float>(ring) / k_rings;
        const float radius = 0.22f * (1.0f - up) + 0.02f;
        const float joint = math::min(up * k_joints, k_joints - 1.001f);
        const auto lower = static_cast<std::uint16_t>(joint);
        const float upper_weight = joint - static_cast<float>(lower);
        for (std::uint32_t segment = 0; segment <= k_segments; ++segment) {
            const float around = static_cast<float>(segment) / k_segments;
            const math::Vec3 out{std::sin(around * math::k_two_pi), 0.0f, std::cos(around * math::k_two_pi)};
            mesh.vertices.push_back({.position = out * radius + math::axis::y * (up * k_height),
                                     .normal = math::normalize(out + math::axis::y * 0.07f),
                                     .uv = {around, 1.0f - up}});
            mesh.skin.push_back({.joints = {lower, static_cast<std::uint16_t>(lower + 1), 0, 0},
                                 .weights = {1.0f - upper_weight, upper_weight, 0.0f, 0.0f}});
        }
    }
    for (std::uint32_t ring = 0; ring < k_rings; ++ring) {
        for (std::uint32_t segment = 0; segment < k_segments; ++segment) {
            const std::uint32_t bottom = ring * (k_segments + 1) + segment;
            const std::uint32_t top = bottom + k_segments + 1;
            for (const std::uint32_t index : {bottom, bottom + 1, top + 1, bottom, top + 1, top}) {
                mesh.indices.push_back(index);
            }
        }
    }
    return mesh;
}

Pose pose_at(float time, float phase) {
    Pose pose;
    math::Transform joint;
    for (std::size_t i = 0; i < k_joints; ++i) {
        const float bend = 0.22f * std::sin(1.7f * time + phase - 0.6f * static_cast<float>(i));
        const float lean = 0.14f * std::cos(1.1f * time + 2.0f * phase);
        joint.rotation =
            joint.rotation * math::from_axis_angle(math::axis::z, bend) * math::from_axis_angle(math::axis::x, lean);
        pose[i] = math::to_mat4(joint);
        joint.translation += joint.rotation * (math::axis::y * k_joint_length);
    }
    return pose;
}

class SkinningScene final : public bytee::samples::Scene {
private:
    render::MeshId tentacle_;
    render::MeshId ground_;
    std::array<render::MaterialId, 3> skins_;
    render::MaterialId sand_;
    float time_ = 0.0f;

public:
    core::Result<void> load(render::Assets& assets) override {
        bytee::samples::Loader loader{assets};
        tentacle_ = loader.mesh(make_tentacle());
        ground_ = loader.mesh(render::make_plane({20.0f, 20.0f}));
        skins_ = {loader.material({.base_color = render::srgb(0xC25B7A), .roughness = 0.35f}),
                  loader.material({.base_color = render::srgb(0x7A5BC2), .roughness = 0.35f}),
                  loader.material({.base_color = render::srgb(0x3F8F8C), .roughness = 0.35f})};
        sand_ = loader.material({.base_color = render::srgb(0xD8C49A), .roughness = 1.0f});
        return std::move(loader).result();
    }

    render::Camera update(float seconds, const platform::Input& input, render::Frame& frame) override {
        time_ += seconds;
        frame.background = render::srgb(0x9CC3D8);
        frame.sun = render::Sun{.intensity = 0.9f};
        frame.add({.mesh = ground_, .material = sand_});
        const bool show_joints = input.keyboard.down(platform::Key::Space);
        for (int i = 0; i < k_side * k_side; ++i) {
            const math::Vec3 place{1.1f * static_cast<float>(i % k_side - k_side / 2), 0.0f,
                                   1.1f * static_cast<float>(i / k_side - k_side / 2)};
            const Pose pose = pose_at(time_, 0.7f * static_cast<float>(i));
            add_tentacle(frame, place, pose, skins_[static_cast<std::size_t>(i) % skins_.size()]);
            if (show_joints) {
                add_joint_lines(frame, place, pose);
            }
        }
        return render::camera_looking_at({0.0f, 4.0f, 10.5f}, {0.0f, 1.2f, 0.0f});
    }

private:
    void add_tentacle(render::Frame& frame, math::Vec3 place, const Pose& pose, render::MaterialId skin) const {
        Pose joints;
        for (std::size_t i = 0; i < k_joints; ++i) { // at rest, joint i is straight above the first
            const float height = static_cast<float>(i) * k_joint_length;
            joints[i] = pose[i] * math::translation_matrix({0.0f, -height, 0.0f});
        }
        frame.add({.mesh = tentacle_, .material = skin, .transform = {.translation = place}}, joints);
    }
    static void add_joint_lines(render::Frame& frame, math::Vec3 place, const Pose& pose) {
        for (std::size_t i = 1; i < k_joints; ++i) {
            frame.add_line(place + math::transform_point(pose[i - 1], {}), place + math::transform_point(pose[i], {}),
                           {1.0f, 1.0f, 0.0f, 1.0f});
        }
    }
};

} // namespace

int main(int argc, char** argv) {
    SkinningScene scene;
    return bytee::samples::run_sample("ByteRender: skinning", scene, argc, argv);
}
