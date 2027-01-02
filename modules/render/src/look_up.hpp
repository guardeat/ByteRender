#pragma once

#include "asset_store.hpp"
#include "culling.hpp"
#include "mesh_data.hpp"
#include "scene_items.hpp"

#include <bytee/render/frame.hpp>
#include <bytee/render/report.hpp>

#include <concepts>
#include <cstdint>

namespace bytee::render::detail {

// All that can be found out about an object without knowing the others, and thus on any thread. Calls
// `on_problem(kind)` for what is wrong with it.
template <std::invocable<ProblemKind> Function_>
[[nodiscard]] SceneItem look_up(const Object& object, std::uint32_t index, const AssetStore::Reader& assets,
                                const Function_& on_problem) {
    const Mesh* mesh = assets.mesh(object.mesh);
    if (mesh == nullptr) {
        if (!assets.is_loading(object.mesh)) {
            on_problem(ProblemKind::UnknownMesh);
        }
        return {};
    }
    const Sphere bounds = transform_sphere(object.transform, mesh->bounds);
    if (!is_finite(bounds)) {
        on_problem(ProblemKind::InvalidTransform);
        return {};
    }
    const std::uint32_t material = assets.materials().slot(object.material);
    if (material == k_plain_material && object.material.is_valid()) {
        on_problem(ProblemKind::UnknownMaterial);
    }
    const SurfaceTraits& surface = assets.materials().surface(material);
    return {.bounds = widened(bounds, surface.max_offset),
            .batch = batch_key(object.mesh.index(), variant_of(surface, is_mirrored(object.transform))),
            .object = index,
            .is_drawn = shows(surface, object.tint)};
}

// The same for an object of a static group; `list`: that of the group's instances.
template <std::invocable<ProblemKind> Function_>
[[nodiscard]] SceneItem look_up(const StaticGroup& group, std::uint32_t index, std::uint32_t list,
                                const AssetStore::Reader& assets, const Function_& on_problem) {
    const StaticItem& item = group.items[index];
    if (assets.mesh(item.mesh) == nullptr) {
        on_problem(ProblemKind::UnknownMesh);
        return {};
    }
    const SurfaceTraits& surface = assets.materials().surface(item.material_slot);
    return {.bounds = widened(item.bounds, surface.max_offset),
            .batch = batch_key(item.mesh.index(), variant_of(surface, item.mirrored)),
            .object = index,
            .instance = instance_ref(list, index),
            // Few are transparent: the tints of the others are not even read.
            .is_drawn = surface.alpha != AlphaMode::Transparent || shows(surface, group.objects[index].tint)};
}

} // namespace bytee::render::detail
