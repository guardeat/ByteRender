#pragma once

#include "geometry_store.hpp"
#include "material_table.hpp"
#include "retire_queue.hpp"

#include <bytee/core/pool.hpp>
#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/render/assets.hpp>

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>

namespace bytee::render::detail {

struct Mesh {
    GeometryRange geometry;
    Sphere bounds;
};

// What is behind Assets. The mutex guards the tables; data is prepared and uploaded without it, so loading never keeps
// a drawing thread waiting for longer than a table entry takes.
class AssetStore {
private:
    gpu::Device& device_;
    std::uint32_t frames_in_flight_;
    DefaultTextures default_textures_;

    mutable std::mutex mutex_;
    core::Pool<Mesh, MeshTag> meshes_;
    GeometryStore geometry_;
    TexturePool textures_;
    MaterialTable materials_;
    RetireQueue<GeometryRange> retired_geometry_;
    RetireQueue<gpu::Texture> retired_textures_;
    std::uint64_t draw_count_ = 0;

public:
    // The tables while a frame is prepared; nothing is added or removed as long as one exists.
    class Reader {
    private:
        const AssetStore& store_;
        std::unique_lock<std::mutex> lock_;

    public:
        explicit Reader(const AssetStore& store)
            : store_(store)
            , lock_(store.mutex_) {}

        [[nodiscard]] const Mesh* mesh(MeshId id) const noexcept { return store_.meshes_.try_get(id); }
        [[nodiscard]] const GeometryStore& geometry() const noexcept { return store_.geometry_; }
        [[nodiscard]] const MaterialTable& materials() const noexcept { return store_.materials_; }
    };

    AssetStore(gpu::Device& device, DefaultTextures default_textures, const AssetLimits& limits,
               std::uint32_t frames_in_flight);

    [[nodiscard]] core::Result<MeshId> add_mesh(const MeshDesc& desc);
    [[nodiscard]] core::Result<TextureId> add_texture(const TextureDesc& desc);
    [[nodiscard]] core::Result<MaterialId> add_material(const MaterialDesc& desc);
    [[nodiscard]] core::Result<void> set_material(MaterialId material, const MaterialDesc& desc);
    void remove(MeshId mesh);
    void remove(TextureId texture);
    void remove(MaterialId material);
    [[nodiscard]] std::optional<Sphere> bounds(MeshId mesh) const;

    // The GPU is done with the draw `frames_in_flight` before this one: frees what only that one used.
    void begin_draw();

private:
    [[nodiscard]] core::Result<GeometryRange> allocate_geometry(std::uint32_t vertices, std::uint32_t indices);
    void free_geometry(const GeometryRange& range); // of a mesh nobody has seen
    // The material's textures all exist (the caller holds the lock).
    [[nodiscard]] core::Result<void> check_textures(const MaterialDesc& desc) const;
};

[[nodiscard]] core::Result<std::unique_ptr<AssetStore>>
create_asset_store(gpu::Device& device, const AssetLimits& limits, std::uint32_t frames_in_flight);

} // namespace bytee::render::detail
