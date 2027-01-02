#include <bytee/core/assert.hpp>
#include <bytee/render/frame.hpp>

namespace bytee::render {

void Frame::clear() noexcept {
    objects_.clear();
    static_groups_.clear();
    skinned_objects_.clear();
    joints_.clear();
    line_vertices_.clear();
    point_lights_.clear();
    spot_lights_.clear();
    sun.reset();
    sky.reset();
    background = Frame{}.background;
    time = 0.0f;
}

void Frame::add(const Object& object, std::span<const math::Mat4> joints) {
    skinned_objects_.push_back({.object = object,
                                .first_joint = static_cast<std::uint32_t>(joints_.size()),
                                .joint_count = static_cast<std::uint32_t>(joints.size())});
    joints_.insert(joints_.end(), joints.begin(), joints.end());
}

void Frame::add_line(math::Vec3 from, math::Vec3 to, math::Vec4 color) {
    line_vertices_.push_back({.position = from, .color = color});
    line_vertices_.push_back({.position = to, .color = color});
}

void Frame::add_lines(std::span<const LineVertex> vertices) {
    BYTEE_ASSERT(vertices.size() % 2 == 0, "Frame::add_lines: {} vertices, not two per line", vertices.size());
    line_vertices_.insert(line_vertices_.end(), vertices.begin(), vertices.end());
}

} // namespace bytee::render
