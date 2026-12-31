#pragma once

#include <bytee/math/transform.hpp>
#include <bytee/math/vec.hpp>
#include <bytee/render/ids.hpp>

#include <cstdint>

namespace bytee::render {

// One mesh at one place.
struct Object {
    MeshId mesh;
    MaterialId material; // none: plain grey
    math::Transform transform;
    math::Vec4 tint{1.0f, 1.0f, 1.0f, 1.0f}; // multiplies base color and opacity; linear, 0 to 1
    std::uint64_t tag = 0;                   // the caller's own name for it; only ever handed back
};

} // namespace bytee::render
