#pragma once

#include <bytee/core/result.hpp>
#include <bytee/render/assets.hpp>
#include <bytee/render/camera.hpp>
#include <bytee/render/frame.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace bytee::benchmarks {

// A field of small objects around the camera, which sees about a tenth of them.
struct Field {
    std::vector<render::Object> objects; // empty if they are a static group
    std::optional<render::StaticGroupId> group;
    render::Camera camera;
    std::vector<render::PointLight> lights;
};

struct FieldDesc {
    std::uint32_t objects = 0;
    std::uint32_t meshes = 0;
    bool is_static = false;
    std::uint32_t lights = 0;
    std::uint32_t lamps = 0; // lights with shadows, in view
    float ambient_occlusion = 0.0f;
};

[[nodiscard]] core::Result<Field> make_field(render::Assets& assets, const FieldDesc& desc);

} // namespace bytee::benchmarks
