#include "material_table.hpp"

#include <bytee/math/scalar.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace bytee::render::detail {

namespace {

bool is_color(math::Vec3 color) noexcept {
    return std::isfinite(color.x + color.y + color.z) && color.x >= 0.0f && color.y >= 0.0f && color.z >= 0.0f;
}

bool is_fraction(float value) noexcept {
    return value >= 0.0f && value <= 1.0f; // false for NaN
}

constexpr std::array k_texture_members{&MaterialDesc::base_color_texture, &MaterialDesc::metallic_roughness_texture,
                                       &MaterialDesc::normal_texture, &MaterialDesc::emissive_texture};

std::uint32_t texture_index(TextureId id, const TexturePool& textures, const gpu::Texture& fallback) noexcept {
    const gpu::Texture* texture = textures.try_get(id);
    return gpu::bindless_index((texture != nullptr && texture->handle().is_valid() ? *texture : fallback).handle());
}

GpuMaterial to_gpu(const MaterialDesc& desc, const TexturePool& textures, const DefaultTextures& defaults) noexcept {
    return {.base_color = desc.base_color,
            .roughness = desc.roughness,
            .emissive = desc.emissive,
            .metallic = desc.metallic,
            .normal_strength = desc.normal_strength,
            .base_color_texture = texture_index(desc.base_color_texture, textures, defaults.white),
            .metallic_roughness_texture = texture_index(desc.metallic_roughness_texture, textures, defaults.white),
            .normal_texture = texture_index(desc.normal_texture, textures, defaults.flat_normal),
            .emissive_texture = texture_index(desc.emissive_texture, textures, defaults.white),
            .opacity = desc.opacity,
            .alpha_cutoff = desc.alpha_cutoff,
            .parameters = desc.parameters,
            .max_offset = desc.max_offset};
}

} // namespace

core::Result<void> validate(const MaterialDesc& desc) {
    if (!is_color(desc.base_color) || !is_color(desc.emissive) || !is_fraction(desc.metallic) ||
        !is_fraction(desc.roughness) || !is_fraction(desc.opacity) || !is_fraction(desc.alpha_cutoff) ||
        !std::isfinite(desc.normal_strength)) {
        return core::make_error(
            core::ErrorCode::InvalidArgument,
            "material '{}': a negative color, or metallic, roughness, opacity or alpha_cutoff outside 0 to 1",
            desc.debug_name);
    }
    if (!std::isfinite(desc.max_offset) || desc.max_offset < 0.0f) {
        return core::make_error(core::ErrorCode::InvalidArgument, "material '{}': max_offset is {}", desc.debug_name,
                                desc.max_offset);
    }
    return {};
}

MaterialTable::MaterialTable(std::uint32_t capacity, std::vector<KnownSurface> surfaces,
                             const DefaultTextures& defaults)
    : surfaces_(std::move(surfaces))
    , materials_(capacity) {
    const TexturePool no_textures{0};
    gpu_materials_.push_back(to_gpu({.base_color = {0.5f, 0.5f, 0.5f}}, no_textures, defaults));
    slots_.push_back({.has_material = true}); // k_plain_material
}

MaterialId MaterialTable::add(const MaterialDesc& desc, const TexturePool& textures, const DefaultTextures& defaults) {
    const MaterialId id = materials_.insert(Material{.desc = desc});
    if (id.is_valid()) {
        Material& material = materials_.get(id);
        material.desc.debug_name = {}; // the caller's text; nothing here outlives it
        material.slot = take_slot();
        write(material.slot, to_gpu(desc, textures, defaults));
        slots_[material.slot].surface = traits_of(desc);
    }
    return id;
}

void MaterialTable::set(MaterialId id, const MaterialDesc& desc, const TexturePool& textures,
                        const DefaultTextures& defaults) {
    if (Material* material = materials_.try_get(id)) {
        material->desc = desc;
        material->desc.debug_name = {};
        write(material->slot, to_gpu(desc, textures, defaults));
        slots_[material->slot].surface = traits_of(desc);
    }
}

void MaterialTable::remove(MaterialId id) {
    if (const Material* material = materials_.try_get(id)) {
        const std::uint32_t slot = material->slot;
        materials_.remove(id);
        slots_[slot].has_material = false;
        slots_[slot].surface = {};
        write(slot, gpu_materials_[k_plain_material]);
        free_slot_if_unused(slot);
    }
}

void MaterialTable::update_texture(TextureId texture, const TexturePool& textures, const DefaultTextures& defaults) {
    materials_.for_each([&](MaterialId, const Material& material) {
        if (std::ranges::any_of(k_texture_members, [&](auto member) { return material.desc.*member == texture; })) {
            write(material.slot, to_gpu(material.desc, textures, defaults));
        }
    });
}

void MaterialTable::forget_texture(TextureId texture, const TexturePool& textures, const DefaultTextures& defaults) {
    materials_.for_each([&](MaterialId, Material& material) {
        bool used = false;
        for (TextureId MaterialDesc::* member : k_texture_members) {
            if (material.desc.*member == texture) {
                material.desc.*member = {};
                used = true;
            }
        }
        if (used) {
            write(material.slot, to_gpu(material.desc, textures, defaults));
        }
    });
}

core::Result<void> MaterialTable::check_surface(const MaterialDesc& desc) const {
    if (!desc.surface.is_valid()) {
        return {};
    }
    const auto surface = std::ranges::find(surfaces_, desc.surface, &KnownSurface::id);
    if (surface == surfaces_.end()) {
        return core::make_error(core::ErrorCode::InvalidArgument,
                                "material '{}': its surface is not one of RendererDesc::surfaces", desc.debug_name);
    }
    if (surface->moves_vertices && desc.max_offset == 0.0f) {
        return core::make_error(core::ErrorCode::InvalidArgument,
                                "material '{}': its surface moves vertices, so max_offset must say how far at most",
                                desc.debug_name);
    }
    return {};
}

std::uint32_t MaterialTable::slot(MaterialId id) const noexcept {
    const Material* material = materials_.try_get(id);
    return material != nullptr ? material->slot : k_plain_material;
}

const MaterialDesc* MaterialTable::find(MaterialId id) const noexcept {
    const Material* material = materials_.try_get(id);
    return material != nullptr ? &material->desc : nullptr;
}

void MaterialTable::remove_static_user(std::uint32_t slot) {
    --slots_[slot].static_users;
    free_slot_if_unused(slot);
}

SurfaceTraits MaterialTable::traits_of(const MaterialDesc& desc) const noexcept {
    SurfaceTraits traits{
        .alpha = desc.alpha_mode, .two_sided = desc.two_sided, .opacity = desc.opacity, .max_offset = desc.max_offset};
    if (desc.surface.is_valid()) {
        const auto place = std::ranges::find(surfaces_, desc.surface, &KnownSurface::id) - surfaces_.begin();
        traits.surface = k_plain_surface + 1 + static_cast<std::uint32_t>(place);
    }
    return traits;
}

std::uint32_t MaterialTable::take_slot() {
    if (free_slots_.empty()) {
        slots_.push_back({.has_material = true});
        gpu_materials_.emplace_back();
        return static_cast<std::uint32_t>(slots_.size() - 1);
    }
    const std::uint32_t slot = free_slots_.back();
    free_slots_.pop_back();
    slots_[slot].has_material = true;
    return slot;
}

void MaterialTable::free_slot_if_unused(std::uint32_t slot) {
    if (!slots_[slot].has_material && slots_[slot].static_users == 0) {
        free_slots_.push_back(slot);
    }
}

void MaterialTable::write(std::uint32_t slot, const GpuMaterial& material) {
    gpu_materials_[slot] = material;
    ++version_;
}

} // namespace bytee::render::detail
