#pragma once

#include "default_textures.hpp"
#include "gpu_types.hpp"
#include "mesh_draw.hpp"
#include "texture_table.hpp"

#include <bytee/core/pool.hpp>
#include <bytee/core/result.hpp>
#include <bytee/render/ids.hpp>
#include <bytee/render/material.hpp>

#include <array>
#include <cstdint>
#include <vector>

namespace bytee::render::detail {

// Every texture a material can have.
inline constexpr std::array k_material_textures{&MaterialDesc::base_color_texture,
                                                &MaterialDesc::metallic_roughness_texture,
                                                &MaterialDesc::normal_texture, &MaterialDesc::emissive_texture};

[[nodiscard]] core::Result<void> validate(const MaterialDesc& desc);

// A Surface, as far as materials are concerned.
struct KnownSurface {
    SurfaceId id;
    bool moves_vertices = false;
};

inline constexpr std::uint32_t k_plain_material = 0; // of objects without a material: plain grey

// Materials as given and as the GPU reads them, always both.
class MaterialTable {
private:
    struct Material {
        MaterialDesc desc;
        std::uint32_t slot = 0;
    };
    // A place in the GPU's list. Static groups have it written into their instances, so it outlives a removed material
    // until the last of them is gone.
    struct Slot {
        std::uint32_t static_users = 0;
        bool has_material = false;
        SurfaceTraits surface;
    };

    DefaultTextures default_textures_;
    std::vector<KnownSurface> surfaces_; // the renderer's, by MeshVariant::surface - 1
    core::Pool<Material, MaterialTag> materials_;
    std::vector<GpuMaterial> gpu_materials_; // by slot
    std::vector<Slot> slots_;
    std::vector<std::uint32_t> free_slots_;
    std::uint64_t version_ = 1; // changes with every change

public:
    MaterialTable(std::uint32_t capacity, std::vector<KnownSurface> surfaces, DefaultTextures default_textures);

    [[nodiscard]] MaterialId add(const MaterialDesc& desc, const TextureTable& textures); // invalid: the table is full
    void set(MaterialId id, const MaterialDesc& desc, const TextureTable& textures);
    void remove(MaterialId id);
    // Its data has arrived: tells the materials that use it.
    void update_texture(TextureId texture, const TextureTable& textures);
    // Materials that used the texture do without it from now on.
    void forget_texture(TextureId texture, const TextureTable& textures);

    // The material's surface exists and gets what it needs.
    [[nodiscard]] core::Result<void> check_surface(const MaterialDesc& desc) const;
    [[nodiscard]] std::uint32_t capacity() const noexcept { return materials_.capacity(); }
    [[nodiscard]] std::uint32_t
    slot(MaterialId id) const noexcept; // of no material, or a removed one: k_plain_material
    [[nodiscard]] const MaterialDesc* find(MaterialId id) const noexcept; // nullptr: there is none
    [[nodiscard]] const SurfaceTraits& surface(std::uint32_t slot) const noexcept { return slots_[slot].surface; }
    void add_static_user(std::uint32_t slot) { ++slots_[slot].static_users; }
    void remove_static_user(std::uint32_t slot);
    [[nodiscard]] const std::vector<GpuMaterial>& gpu_materials() const noexcept { return gpu_materials_; }
    [[nodiscard]] std::uint64_t version() const noexcept { return version_; }

private:
    [[nodiscard]] GpuMaterial to_gpu(const MaterialDesc& desc, const TextureTable& textures) const noexcept;
    [[nodiscard]] SurfaceTraits traits_of(const MaterialDesc& desc) const noexcept;
    [[nodiscard]] std::uint32_t take_slot();
    void free_slot_if_unused(std::uint32_t slot);
    void write(std::uint32_t slot, const GpuMaterial& material);
};

} // namespace bytee::render::detail
