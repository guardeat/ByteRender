#pragma once

#include "geometry_store.hpp"
#include "material_table.hpp"
#include "packed_mesh.hpp"
#include "retire_queue.hpp"
#include "skinning.hpp"
#include "sky_cube.hpp"
#include "static_group.hpp"

#include <bytee/core/pool.hpp>
#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/render/assets.hpp>

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace bytee::render::detail {

struct MeshSkin {
    gpu::Buffer vertices;
    std::uint64_t address = 0;
    JointBounds joint_bounds;
};

struct Mesh {
    GeometryRange geometry;
    Sphere bounds;                // as it was added
    std::optional<MeshSkin> skin; // none: it cannot be posed
};

// What is behind Assets. The mutex guards the tables; data is prepared and uploaded without it, so loading never keeps
// a drawing thread waiting for longer than a table entry takes.
class AssetStore {
private:
    gpu::Device& device_;
    std::uint32_t frames_in_flight_;
    DefaultTextures default_textures_;

    mutable std::mutex mutex_;
    core::Pool<std::optional<Mesh>, MeshTag> meshes_; // none: reserved
    GeometryStore geometry_;
    TexturePool textures_; // without a handle: reserved
    core::Pool<gpu::Texture, SkyTextureTag> sky_textures_;
    MaterialTable materials_;
    RetireQueue<GeometryRange> retired_geometry_;
    core::Pool<StaticGroup, StaticGroupTag> static_groups_;
    RetireQueue<gpu::Texture> retired_textures_;
    RetireQueue<gpu::Buffer> retired_buffers_;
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

        // nullptr: there is none, or not yet.
        [[nodiscard]] const Mesh* mesh(MeshId id) const noexcept { return store_.find_mesh(id); }
        [[nodiscard]] bool is_loading(MeshId id) const noexcept {
            return store_.meshes_.contains(id) && store_.find_mesh(id) == nullptr;
        }
        [[nodiscard]] const StaticGroup* static_group(StaticGroupId id) const noexcept {
            return store_.static_groups_.try_get(id);
        }
        [[nodiscard]] const gpu::Texture* texture(TextureId id) const noexcept { // nullptr: none, or not yet
            const gpu::Texture* texture = store_.textures_.try_get(id);
            return texture != nullptr && texture->handle().is_valid() ? texture : nullptr;
        }
        [[nodiscard]] const gpu::Texture* sky_texture(SkyTextureId id) const noexcept {
            return store_.sky_textures_.try_get(id);
        }
        [[nodiscard]] const GeometryStore& geometry() const noexcept { return store_.geometry_; }
        [[nodiscard]] const MaterialTable& materials() const noexcept { return store_.materials_; }
    };

    AssetStore(gpu::Device& device, DefaultTextures default_textures, const AssetLimits& limits,
               std::vector<KnownSurface> surfaces, std::uint32_t frames_in_flight);

    [[nodiscard]] gpu::Device& device() const noexcept { return device_; }

    [[nodiscard]] core::Result<MeshId> add_mesh(const MeshDesc& desc);
    [[nodiscard]] core::Result<MeshId> add_mesh(const PackedMesh& mesh, std::string_view name); // valid
    [[nodiscard]] core::Result<TextureId> add_texture(const TextureDesc& desc);
    [[nodiscard]] core::Result<MeshId> reserve_mesh();
    [[nodiscard]] core::Result<TextureId> reserve_texture();
    [[nodiscard]] core::Result<void> fill(MeshId id, const MeshDesc& desc);
    [[nodiscard]] core::Result<void> fill(TextureId id, const TextureDesc& desc);
    [[nodiscard]] core::Result<SkyTextureId> add_sky_texture(const SkyTextureDesc& desc);
    [[nodiscard]] core::Result<SkyTextureId> add_sky_texture(const SkyCube& cube, std::string_view name);
    [[nodiscard]] core::Result<MaterialId> add_material(const MaterialDesc& desc);
    [[nodiscard]] core::Result<void> set_material(MaterialId material, const MaterialDesc& desc);
    [[nodiscard]] core::Result<StaticGroupId> add_static_group(std::span<const Object> objects);
    void remove(MeshId mesh);
    void remove(TextureId texture);
    void remove(SkyTextureId texture);
    void remove(MaterialId material);
    void remove(StaticGroupId group);
    [[nodiscard]] std::optional<Sphere> bounds(MeshId mesh) const;

    // The GPU is done with the draw `frames_in_flight` before this one: frees what only that one used.
    void begin_draw();

private:
    [[nodiscard]] const Mesh* find_mesh(MeshId id) const noexcept; // the caller holds the lock
    // Puts a mesh on the GPU; nobody knows of it yet. Once it is not needed after all: free its geometry.
    [[nodiscard]] core::Result<Mesh> upload_mesh(const PackedMesh& mesh);
    [[nodiscard]] core::Result<GeometryRange> allocate_geometry(std::uint32_t vertices, std::uint32_t indices);
    void free_geometry(const GeometryRange& range);
    void release_materials(std::span<const StaticItem> items);
    // Regions and items; nothing on the GPU yet, and no materials either.
    [[nodiscard]] core::Result<StaticGroup> prepare_static_group(std::span<const Object> objects) const;
    // All that the material names exists (the caller holds the lock).
    [[nodiscard]] core::Result<void> check_references(const MaterialDesc& desc) const;
};

[[nodiscard]] core::Result<std::unique_ptr<AssetStore>> create_asset_store(gpu::Device& device,
                                                                           const AssetLimits& limits,
                                                                           std::vector<KnownSurface> surfaces,
                                                                           std::uint32_t frames_in_flight);

} // namespace bytee::render::detail
