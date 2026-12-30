#pragma once

#include <bytee/math/vec.hpp>
#include <bytee/render/ids.hpp>
#include <bytee/render/lights.hpp>
#include <bytee/render/object.hpp>

#include <optional>
#include <span>
#include <vector>

namespace bytee::render {

// Everything visible at one moment, as plain data: it refers to nothing but assets, so it can be filled on one thread
// and drawn on another, copied and drawn again. Keep one and clear() it: its memory is reused.
class Frame {
private:
    std::vector<Object> objects_;
    std::vector<StaticGroupId> static_groups_;

public:
    std::optional<Sun> sun;
    // Where nothing is drawn, and the light that comes from there (ambient light); linear.
    math::Vec3 background{0.2f, 0.2f, 0.2f};

    // Forgets everything, also what is set directly.
    void clear() noexcept;

    void add(const Object& object) { objects_.push_back(object); }
    void add(StaticGroupId group) { static_groups_.push_back(group); }

    [[nodiscard]] std::span<const Object> objects() const noexcept { return objects_; }
    [[nodiscard]] std::span<const StaticGroupId> static_groups() const noexcept { return static_groups_; }
};

} // namespace bytee::render
