#pragma once

#include "gpu_types.hpp"

#include <bytee/core/pool.hpp>
#include <bytee/core/result.hpp>
#include <bytee/gpu/handles.hpp>
#include <bytee/render/ids.hpp>
#include <bytee/render/material.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace bytee::render::detail {

using TexturePool = core::Pool<gpu::Texture, TextureTag>;

// Stand in for textures a material does not have.
struct DefaultTextures {
    gpu::Texture white;
    gpu::Texture flat_normal;
};

[[nodiscard]] core::Result<void> validate(const MaterialDesc& desc);

inline constexpr std::uint32_t k_plain_material = 0; // of objects without a material: plain grey

// Materials as given and as the GPU reads them, always both.
class MaterialTable {
private:
    core::Pool<MaterialDesc, MaterialTag> materials_;
    std::vector<GpuMaterial> gpu_materials_;
    std::uint64_t version_ = 1; // changes with every change

public:
    MaterialTable(std::uint32_t capacity, const DefaultTextures& defaults);

    [[nodiscard]] MaterialId add(const MaterialDesc& desc, const TexturePool& textures,
                                 const DefaultTextures& defaults); // invalid: the table is full
    void set(MaterialId id, const MaterialDesc& desc, const TexturePool& textures, const DefaultTextures& defaults);
    void remove(MaterialId id);
    // Materials that used the texture do without it from now on.
    void forget_texture(TextureId texture, const TexturePool& textures, const DefaultTextures& defaults);

    [[nodiscard]] std::uint32_t capacity() const noexcept { return materials_.capacity(); }
    [[nodiscard]] std::optional<std::uint32_t> gpu_index(MaterialId id) const noexcept;
    [[nodiscard]] const std::vector<GpuMaterial>& gpu_materials() const noexcept { return gpu_materials_; }
    [[nodiscard]] std::uint64_t version() const noexcept { return version_; }

private:
    void write(MaterialId id, const MaterialDesc& desc, const TexturePool& textures, const DefaultTextures& defaults);
};

} // namespace bytee::render::detail
