#include "scenes.hpp"

#include <bytee/math/quat.hpp>
#include <bytee/math/scalar.hpp>

#include <cmath>
#include <random>
#include <utility>

namespace bytee::benchmarks {

core::Result<Field> make_field(render::Assets& assets, const FieldDesc& desc) {
    std::mt19937 engine{1}; // NOLINT: the same numbers every time
    std::uniform_real_distribution<float> fraction{0.0f, 1.0f};
    std::vector<render::MeshId> meshes;
    for (std::uint32_t i = 0; i < desc.meshes; ++i) { // distinct meshes, all small: the CPU is measured, not the GPU
        const float size = 0.2f + 0.3f * fraction(engine);
        core::Result<render::MeshId> mesh = assets.add_mesh(render::make_box({size, size, size}));
        if (!mesh) {
            return std::move(mesh).error();
        }
        meshes.push_back(*mesh);
    }
    std::vector<render::MaterialId> materials;
    for (int i = 0; i < 256; ++i) {
        core::Result<render::MaterialId> material = assets.add_material(
            {.base_color = {fraction(engine), fraction(engine), fraction(engine)}, .roughness = fraction(engine)});
        if (!material) {
            return std::move(material).error();
        }
        materials.push_back(*material);
    }
    Field field{.objects = {},
                .group = {},
                .camera = {.vertical_fov = math::radians(22.0f),
                           .ambient_occlusion = desc.ambient_occlusion}, // 38 degrees wide at 16:9: a tenth of a circle
                .lights = {}};
    field.objects.reserve(desc.objects);
    for (std::uint32_t i = 0; i < desc.objects; ++i) {
        const float angle = fraction(engine) * math::k_two_pi;
        const float distance = 5.0f + 100.0f * std::sqrt(fraction(engine));
        field.objects.push_back({.mesh = meshes[i % meshes.size()],
                                 .material = materials[i % materials.size()],
                                 .transform = {.translation = {distance * std::sin(angle), fraction(engine) - 0.5f,
                                                               distance * std::cos(angle)},
                                               .rotation = math::from_axis_angle(math::axis::y, angle)}});
    }
    for (std::uint32_t i = 0; i < desc.lights; ++i) {
        const float angle = fraction(engine) * math::k_two_pi;
        const float distance = 5.0f + 100.0f * std::sqrt(fraction(engine));
        field.lights.push_back(
            {.position = {distance * std::sin(angle), 1.0f, distance * std::cos(angle)}, .range = 5.0f});
    }
    for (std::uint32_t i = 0; i < desc.lamps; ++i) {
        field.lights.push_back({.position = {0.0f, 1.0f, -10.0f * static_cast<float>(i + 1)},
                                .intensity = 5.0f,
                                .range = 10.0f,
                                .casts_shadows = true});
    }
    if (desc.is_static) {
        core::Result<render::StaticGroupId> group = assets.add_static_group(field.objects);
        if (!group) {
            return std::move(group).error();
        }
        field.group = *group;
        field.objects.clear();
    }
    return field;
}

} // namespace bytee::benchmarks
