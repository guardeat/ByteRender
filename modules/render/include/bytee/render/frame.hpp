#pragma once

#include <bytee/math/transform.hpp>
#include <bytee/math/vec.hpp>
#include <bytee/render/ids.hpp>
#include <bytee/render/lights.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace bytee::render {

// One mesh at one place.
struct Object {
    MeshId mesh;
    MaterialId material; // none: plain grey
    math::Transform transform;
    math::Vec4 tint{1.0f, 1.0f, 1.0f, 1.0f}; // multiplies the base color; linear, 0 to 1
    std::uint64_t tag = 0;                   // the caller's own name for it; only ever handed back
};

// Everything visible at one moment, as plain data: it refers to nothing but assets, so it can be filled on one thread
// and drawn on another, copied and drawn again. Keep one and clear() it: its memory is reused.
class Frame {
private:
    std::vector<Object> objects_;

public:
    std::optional<Sun> sun;
    // Where nothing is drawn, and the light that comes from there (ambient light); linear.
    math::Vec3 background{0.2f, 0.2f, 0.2f};

    // Forgets everything, also what is set directly.
    void clear() noexcept;

    void add(const Object& object) { objects_.push_back(object); }

    [[nodiscard]] std::span<const Object> objects() const noexcept { return objects_; }
};

} // namespace bytee::render
