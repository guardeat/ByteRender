#include "material_table.hpp"

#include <bytee/math/scalar.hpp>

#include <array>
#include <cmath>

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
    return gpu::bindless_index((texture != nullptr ? *texture : fallback).handle());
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
            .emissive_texture = texture_index(desc.emissive_texture, textures, defaults.white)};
}

} // namespace

core::Result<void> validate(const MaterialDesc& desc) {
    if (!is_color(desc.base_color) || !is_color(desc.emissive) || !is_fraction(desc.metallic) ||
        !is_fraction(desc.roughness) || !std::isfinite(desc.normal_strength)) {
        return core::make_error(core::ErrorCode::InvalidArgument,
                                "material '{}': a negative color, or metallic or roughness outside 0 to 1",
                                desc.debug_name);
    }
    return {};
}

MaterialTable::MaterialTable(std::uint32_t capacity, const DefaultTextures& defaults)
    : materials_(capacity) {
    const TexturePool no_textures{0};
    gpu_materials_.push_back(to_gpu({.base_color = {0.5f, 0.5f, 0.5f}}, no_textures, defaults));
}

MaterialId MaterialTable::add(const MaterialDesc& desc, const TexturePool& textures, const DefaultTextures& defaults) {
    const MaterialId id = materials_.insert(desc);
    if (id.is_valid()) {
        materials_.get(id).debug_name = {}; // the caller's text; nothing here outlives it
        write(id, desc, textures, defaults);
    }
    return id;
}

void MaterialTable::set(MaterialId id, const MaterialDesc& desc, const TexturePool& textures,
                        const DefaultTextures& defaults) {
    if (MaterialDesc* material = materials_.try_get(id)) {
        *material = desc;
        material->debug_name = {};
        write(id, desc, textures, defaults);
    }
}

void MaterialTable::remove(MaterialId id) {
    if (materials_.contains(id)) {
        materials_.remove(id);
    }
}

void MaterialTable::forget_texture(TextureId texture, const TexturePool& textures, const DefaultTextures& defaults) {
    materials_.for_each([&](MaterialId id, MaterialDesc& material) {
        bool used = false;
        for (TextureId MaterialDesc::* member : k_texture_members) {
            if (material.*member == texture) {
                material.*member = {};
                used = true;
            }
        }
        if (used) {
            write(id, material, textures, defaults);
        }
    });
}

std::optional<std::uint32_t> MaterialTable::gpu_index(MaterialId id) const noexcept {
    return materials_.contains(id) ? std::optional{id.index() + 1} : std::nullopt;
}

void MaterialTable::write(MaterialId id, const MaterialDesc& desc, const TexturePool& textures,
                          const DefaultTextures& defaults) {
    const std::size_t index = std::size_t{id.index()} + 1;
    if (gpu_materials_.size() <= index) {
        gpu_materials_.resize(index + 1, gpu_materials_.front());
    }
    gpu_materials_[index] = to_gpu(desc, textures, defaults);
    ++version_;
}

} // namespace bytee::render::detail
