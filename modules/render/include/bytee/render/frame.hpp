#pragma once

#include <bytee/math/mat.hpp>
#include <bytee/math/vec.hpp>
#include <bytee/render/ids.hpp>
#include <bytee/render/lights.hpp>
#include <bytee/render/object.hpp>
#include <bytee/render/sky.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace bytee::render {

inline constexpr std::uint32_t k_max_frame_objects = 1u
                                                     << 20; // posed ones included; those of static groups do not count
inline constexpr std::uint32_t k_max_frame_static_groups = 4095;

// An object whose mesh is bent by a skeleton. Frame keeps the matrices.
struct SkinnedObject {
    Object object;
    std::uint32_t first_joint = 0;
    std::uint32_t joint_count = 0;
};

// Lines go from each vertex with an even index to the next. Linear color and opacity.
struct LineVertex {
    math::Vec3 position;
    math::Vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
};

// Everything visible at one moment, as plain data: it refers to nothing but assets, so it can be filled on one thread
// and drawn on another, copied and drawn again. Keep one and clear() it: its memory is reused.
class Frame {
private:
    std::vector<Object> objects_;
    std::vector<StaticGroupId> static_groups_;
    std::vector<SkinnedObject> skinned_objects_;
    std::vector<math::Mat4> joints_; // of all skinned objects
    std::vector<LineVertex> line_vertices_;
    std::vector<PointLight> point_lights_;
    std::vector<SpotLight> spot_lights_;

public:
    std::optional<Sun> sun;
    std::optional<Sky> sky;
    // Without a sky: what is seen where nothing is drawn, and the light that comes from there (ambient light); linear.
    math::Vec3 background{0.2f, 0.2f, 0.2f};
    // Seconds since whenever, for surfaces that move (Surface). Start again now and then: after a day, a float cannot
    // count single frames any more.
    float time = 0.0f;

    // Forgets everything, also what is set directly.
    void clear() noexcept;

    void add(const Object& object) { objects_.push_back(object); }
    void add(StaticGroupId group) { static_groups_.push_back(group); }
    // An object in a pose. `joints`: for each joint of the mesh's skin, from the mesh as it was added to where the
    // joint takes it (joint in the pose * inverse of the joint in the rest pose), before the object's own transform.
    // Copied.
    void add(const Object& object, std::span<const math::Mat4> joints);

    void add_light(const PointLight& light) { point_lights_.push_back(light); }
    void add_light(const SpotLight& light) { spot_lights_.push_back(light); }

    // Lines are for debugging: they are drawn over everything, one pixel wide, in exactly their color.
    void add_line(math::Vec3 from, math::Vec3 to, math::Vec4 color);
    void add_lines(std::span<const LineVertex> vertices); // two per line

    [[nodiscard]] std::span<const Object> objects() const noexcept { return objects_; }
    [[nodiscard]] std::span<const StaticGroupId> static_groups() const noexcept { return static_groups_; }
    [[nodiscard]] std::span<const SkinnedObject> skinned_objects() const noexcept { return skinned_objects_; }
    [[nodiscard]] std::span<const math::Mat4> joints(const SkinnedObject& object) const noexcept {
        return std::span{joints_}.subspan(object.first_joint, object.joint_count);
    }
    [[nodiscard]] std::span<const LineVertex> line_vertices() const noexcept { return line_vertices_; }
    [[nodiscard]] std::span<const PointLight> point_lights() const noexcept { return point_lights_; }
    [[nodiscard]] std::span<const SpotLight> spot_lights() const noexcept { return spot_lights_; }
};

} // namespace bytee::render
