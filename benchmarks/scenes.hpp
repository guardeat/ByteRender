#pragma once

#include <bytee/core/result.hpp>
#include <bytee/render/assets.hpp>
#include <bytee/render/camera.hpp>
#include <bytee/render/frame.hpp>

#include <cstdint>
#include <vector>

namespace bytee::benchmarks {

// A field of small objects around the camera, which sees about a tenth of them.
struct Field {
    std::vector<render::Object> objects;
    render::Camera camera;
};

struct FieldDesc {
    std::uint32_t objects = 0;
    std::uint32_t meshes = 0;
};

[[nodiscard]] core::Result<Field> make_field(render::Assets& assets, const FieldDesc& desc);

} // namespace bytee::benchmarks
