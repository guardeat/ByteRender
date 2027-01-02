#include "asset_store.hpp"

#include "mesh_data.hpp"
#include "table_is_full.hpp"
#include "texture_upload.hpp"

#include <bytee/render/detail/keep.hpp>

#include <string_view>
#include <utility>
#include <vector>

namespace bytee::render::detail {

AssetStore::AssetStore(gpu::Device& device, DefaultTextures default_textures, const AssetLimits& limits,
                       std::vector<KnownSurface> surfaces, std::uint32_t frames_in_flight)
    : device_(device)
    , frames_in_flight_(frames_in_flight)
    , meshes_(limits.meshes)
    , textures_(limits.textures)
    , sky_textures_(limits.sky_textures)
    , materials_(limits.materials, std::move(surfaces), std::move(default_textures))
    , static_groups_(limits.static_groups) {}

core::Result<MeshId> AssetStore::add_mesh(const MeshDesc& desc) {
    BYTEE_TRY(validate(desc));
    return add_mesh(pack_mesh(desc), desc.debug_name);
}

core::Result<MeshId> AssetStore::add_mesh(const PackedMesh& mesh, std::string_view name) {
    core::Result<Mesh> uploaded = upload_mesh(mesh);
    if (!uploaded) {
        return std::move(uploaded).error();
    }
    const GeometryRange range = uploaded->geometry;
    const std::scoped_lock lock{mutex_};
    const MeshId id = meshes_.insert(std::move(*uploaded));
    if (!id.is_valid()) {
        geometry_.free(range);
        return table_is_full("mesh", name, meshes_.capacity());
    }
    return id;
}

core::Result<MeshId> AssetStore::reserve_mesh() {
    const std::scoped_lock lock{mutex_};
    const MeshId id = meshes_.insert(std::nullopt);
    if (!id.is_valid()) {
        return table_is_full("reserved mesh", "", meshes_.capacity());
    }
    return id;
}

core::Result<void> AssetStore::fill(MeshId id, const MeshDesc& desc) {
    BYTEE_TRY(validate(desc));
    core::Result<Mesh> uploaded = upload_mesh(pack_mesh(desc));
    if (!uploaded) {
        return std::move(uploaded).error();
    }
    const std::scoped_lock lock{mutex_};
    std::optional<Mesh>* place = meshes_.try_get(id);
    if (place == nullptr || *place) {
        geometry_.free(uploaded->geometry);
        return place == nullptr ? core::Result<void>{} // removed in the meantime
                                : core::make_error(core::ErrorCode::InvalidArgument, "fill: mesh '{}' is there already",
                                                   desc.debug_name);
    }
    *place = std::move(*uploaded);
    return {};
}

core::Result<Mesh> AssetStore::upload_mesh(const PackedMesh& mesh) {
    Mesh uploaded{.bounds = mesh.bounds};
    if (mesh.skin) {
        BYTEE_TRY(keep(uploaded.skin.emplace(), upload_skin(device_, *mesh.skin)));
    }
    BYTEE_TRY(keep(uploaded.geometry, allocate_geometry(static_cast<std::uint32_t>(mesh.vertices.positions.size()),
                                                        static_cast<std::uint32_t>(mesh.indices.size()))));
    // The buffers of a page stay what they are; only the table of pages needs the lock.
    const GeometryStore::Page* page = nullptr;
    {
        const std::scoped_lock lock{mutex_};
        page = &geometry_.page(uploaded.geometry.page);
    }
    if (core::Result<void> done = upload_geometry(device_, *page, uploaded.geometry, mesh); !done) {
        free_geometry(uploaded.geometry);
        return std::move(done).error();
    }
    return uploaded;
}

core::Result<TextureId> AssetStore::add_texture(const TextureDesc& desc) {
    core::Result<gpu::Texture> texture = upload_texture(device_, desc);
    if (!texture) {
        return std::move(texture).error();
    }
    const std::scoped_lock lock{mutex_};
    const TextureId id = textures_.insert(std::move(*texture));
    if (!id.is_valid()) {
        return table_is_full("texture", desc.debug_name, textures_.capacity());
    }
    return id;
}

core::Result<TextureId> AssetStore::reserve_texture() {
    const std::scoped_lock lock{mutex_};
    const TextureId id = textures_.insert(std::nullopt);
    if (!id.is_valid()) {
        return table_is_full("reserved texture", "", textures_.capacity());
    }
    return id;
}

core::Result<void> AssetStore::fill(TextureId id, const TextureDesc& desc) {
    core::Result<gpu::Texture> texture = upload_texture(device_, desc);
    if (!texture) {
        return std::move(texture).error();
    }
    const std::scoped_lock lock{mutex_};
    std::optional<gpu::Texture>* place = textures_.try_get(id);
    if (place == nullptr) {
        return {}; // removed in the meantime
    }
    if (*place) {
        return core::make_error(core::ErrorCode::InvalidArgument, "fill: texture '{}' is there already",
                                desc.debug_name);
    }
    *place = std::move(*texture);
    materials_.update_texture(id, textures_);
    return {};
}

core::Result<SkyTextureId> AssetStore::add_sky_texture(const SkyTextureDesc& desc) {
    BYTEE_TRY(validate(desc));
    return add_sky_texture(to_cube(desc), desc.debug_name);
}

core::Result<SkyTextureId> AssetStore::add_sky_texture(const SkyCube& cube, std::string_view name) {
    core::Result<gpu::Texture> texture = upload_texture(device_, cube, name);
    if (!texture) {
        return std::move(texture).error();
    }
    const std::scoped_lock lock{mutex_};
    const SkyTextureId id = sky_textures_.insert(std::move(*texture));
    if (!id.is_valid()) {
        return table_is_full("sky texture", name, sky_textures_.capacity());
    }
    return id;
}

core::Result<MaterialId> AssetStore::add_material(const MaterialDesc& desc) {
    BYTEE_TRY(validate(desc));
    const std::scoped_lock lock{mutex_};
    BYTEE_TRY(check_references(desc));
    const MaterialId id = materials_.add(desc, textures_);
    if (!id.is_valid()) {
        return table_is_full("material", desc.debug_name, materials_.capacity());
    }
    return id;
}

core::Result<void> AssetStore::set_material(MaterialId material, const MaterialDesc& desc) {
    BYTEE_TRY(validate(desc));
    const std::scoped_lock lock{mutex_};
    BYTEE_TRY(check_references(desc));
    materials_.set(material, desc, textures_);
    return {};
}

void AssetStore::remove(MeshId mesh) {
    const std::scoped_lock lock{mutex_};
    std::optional<Mesh>* found = meshes_.try_get(mesh);
    if (found == nullptr) {
        return;
    }
    if (*found) {
        retired_geometry_.push((*found)->geometry, draw_count_);
        if ((*found)->skin) {
            retired_buffers_.push(std::move((*found)->skin->vertices), draw_count_);
        }
    }
    meshes_.remove(mesh);
}

void AssetStore::remove(TextureId texture) {
    const std::scoped_lock lock{mutex_};
    if (std::optional<gpu::Texture>* found = textures_.try_get(texture)) {
        if (*found) {
            retired_textures_.push(std::move(**found), draw_count_);
        }
        textures_.remove(texture);
        materials_.forget_texture(texture, textures_);
    }
}

void AssetStore::remove(SkyTextureId texture) {
    const std::scoped_lock lock{mutex_};
    if (gpu::Texture* found = sky_textures_.try_get(texture)) {
        retired_textures_.push(std::move(*found), draw_count_);
        sky_textures_.remove(texture);
    }
}

void AssetStore::remove(MaterialId material) {
    const std::scoped_lock lock{mutex_};
    materials_.remove(material);
}

std::optional<Sphere> AssetStore::bounds(MeshId mesh) const {
    const std::scoped_lock lock{mutex_};
    const Mesh* found = find_mesh(mesh);
    return found != nullptr ? std::optional{found->bounds} : std::nullopt;
}

void AssetStore::begin_draw() {
    const std::scoped_lock lock{mutex_};
    ++draw_count_;
    if (draw_count_ < frames_in_flight_) {
        return;
    }
    const std::uint64_t finished_draw = draw_count_ - frames_in_flight_;
    retired_geometry_.release(finished_draw, [this](const GeometryRange& range) { geometry_.free(range); });
    retired_buffers_.release(finished_draw, [](gpu::Buffer& buffer) { buffer.reset(); });
    retired_textures_.release(finished_draw, [](gpu::Texture& texture) { texture.reset(); });
}

void AssetStore::cancel_draw() {
    const std::scoped_lock lock{mutex_};
    --draw_count_;
}

const Mesh* AssetStore::find_mesh(MeshId id) const noexcept {
    const std::optional<Mesh>* found = meshes_.try_get(id);
    return found != nullptr && *found ? &**found : nullptr;
}

core::Result<GeometryRange> AssetStore::allocate_geometry(std::uint32_t vertices, std::uint32_t indices) {
    {
        const std::scoped_lock lock{mutex_};
        if (const std::optional<GeometryRange> range = geometry_.allocate(vertices, indices)) {
            return *range;
        }
    }
    core::Result<GeometryStore::Page> page =
        create_page(device_, vertices, indices); // takes its time: without the lock
    if (!page) {
        return std::move(page).error();
    }
    const std::scoped_lock lock{mutex_};
    return geometry_.allocate_in_new(std::move(*page), vertices, indices);
}

void AssetStore::free_geometry(const GeometryRange& range) {
    const std::scoped_lock lock{mutex_};
    geometry_.free(range);
}

core::Result<void> AssetStore::check_references(const MaterialDesc& desc) const {
    BYTEE_TRY(materials_.check_surface(desc));
    for (const auto member : k_material_textures) {
        const TextureId texture = desc.*member;
        if (texture.is_valid() && !textures_.contains(texture)) {
            return core::make_error(core::ErrorCode::InvalidArgument, "material '{}': one of its textures was removed",
                                    desc.debug_name);
        }
    }
    return {};
}

core::Result<std::unique_ptr<AssetStore>> create_asset_store(gpu::Device& device, const AssetLimits& limits,
                                                             std::vector<KnownSurface> surfaces,
                                                             std::uint32_t frames_in_flight) {
    core::Result<DefaultTextures> default_textures = create_default_textures(device);
    if (!default_textures) {
        return std::move(default_textures).error();
    }
    return std::make_unique<AssetStore>(device, std::move(*default_textures), limits, std::move(surfaces),
                                        frames_in_flight);
}

} // namespace bytee::render::detail
