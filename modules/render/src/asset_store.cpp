#include "asset_store.hpp"

#include "keep.hpp"
#include "mesh_data.hpp"
#include "texture_upload.hpp"

#include <array>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace bytee::render::detail {

namespace {

core::Result<void> upload(gpu::Device& device, const GeometryStore::Page& page, const GeometryRange& range,
                          const PackedMesh& mesh) {
    BYTEE_TRY(device.upload(page.positions, std::uint64_t{range.vertices.first} * sizeof(math::Vec3),
                            std::as_bytes(std::span{mesh.vertices.positions})));
    BYTEE_TRY(device.upload(page.attributes, std::uint64_t{range.vertices.first} * sizeof(GpuVertexAttributes),
                            std::as_bytes(std::span{mesh.vertices.attributes})));
    BYTEE_TRY(device.upload(page.indices, std::uint64_t{range.indices.first} * sizeof(std::uint32_t),
                            std::as_bytes(std::span{mesh.indices})));
    return {};
}

core::Result<gpu::Texture> create_pixel(gpu::Device& device, const std::array<std::uint8_t, 4>& rgba,
                                        std::string_view name) {
    return upload_texture(device, {.width = 1,
                                   .height = 1,
                                   .pixels = std::as_bytes(std::span{rgba}),
                                   .content = TextureContent::Data,
                                   .debug_name = name});
}

core::Result<MeshSkin> create_skin(gpu::Device& device, const PackedSkin& skin) {
    core::Result<gpu::Buffer> buffer = device.create_buffer(
        {.size = skin.vertices.size() * sizeof(GpuSkinVertex),
         .usage = gpu::BufferUsage::Storage | gpu::BufferUsage::CopyDst | gpu::BufferUsage::CopySrc,
         .debug_name = "mesh skin"});
    if (!buffer) {
        return std::move(buffer).error();
    }
    BYTEE_TRY(device.upload(*buffer, 0, std::as_bytes(std::span{skin.vertices})));
    const std::uint64_t address = device.info(*buffer).device_address;
    return MeshSkin{.vertices = std::move(*buffer), .address = address, .joint_bounds = skin.joint_bounds};
}

} // namespace

AssetStore::AssetStore(gpu::Device& device, DefaultTextures default_textures, const AssetLimits& limits,
                       std::vector<SurfaceId> surfaces, std::uint32_t frames_in_flight)
    : device_(device)
    , frames_in_flight_(frames_in_flight)
    , default_textures_(std::move(default_textures))
    , meshes_(limits.meshes)
    , textures_(limits.textures)
    , sky_textures_(limits.sky_textures)
    , materials_(limits.materials, std::move(surfaces), default_textures_)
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
        return core::make_error(core::ErrorCode::LimitExceeded, "mesh '{}': there are already {} meshes", name,
                                meshes_.capacity());
    }
    return id;
}

core::Result<MeshId> AssetStore::reserve_mesh() {
    const std::scoped_lock lock{mutex_};
    const MeshId id = meshes_.insert(std::nullopt);
    if (!id.is_valid()) {
        return core::make_error(core::ErrorCode::LimitExceeded, "reserve_mesh: there are already {} meshes",
                                meshes_.capacity());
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
        BYTEE_TRY(keep(uploaded.skin.emplace(), create_skin(device_, *mesh.skin)));
    }
    BYTEE_TRY(keep(uploaded.geometry, allocate_geometry(static_cast<std::uint32_t>(mesh.vertices.positions.size()),
                                                        static_cast<std::uint32_t>(mesh.indices.size()))));
    // The buffers of a page stay what they are; only the table of pages needs the lock.
    const GeometryStore::Page* page = nullptr;
    {
        const std::scoped_lock lock{mutex_};
        page = &geometry_.page(uploaded.geometry.page);
    }
    if (core::Result<void> done = upload(device_, *page, uploaded.geometry, mesh); !done) {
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
        return core::make_error(core::ErrorCode::LimitExceeded, "texture '{}': there are already {} textures",
                                desc.debug_name, textures_.capacity());
    }
    return id;
}

core::Result<TextureId> AssetStore::reserve_texture() {
    const std::scoped_lock lock{mutex_};
    const TextureId id = textures_.insert();
    if (!id.is_valid()) {
        return core::make_error(core::ErrorCode::LimitExceeded, "reserve_texture: there are already {} textures",
                                textures_.capacity());
    }
    return id;
}

core::Result<void> AssetStore::fill(TextureId id, const TextureDesc& desc) {
    core::Result<gpu::Texture> texture = upload_texture(device_, desc);
    if (!texture) {
        return std::move(texture).error();
    }
    const std::scoped_lock lock{mutex_};
    gpu::Texture* place = textures_.try_get(id);
    if (place == nullptr) {
        return {}; // removed in the meantime
    }
    if (place->handle().is_valid()) {
        return core::make_error(core::ErrorCode::InvalidArgument, "fill: texture '{}' is there already",
                                desc.debug_name);
    }
    *place = std::move(*texture);
    materials_.update_texture(id, textures_, default_textures_);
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
        return core::make_error(core::ErrorCode::LimitExceeded, "sky texture '{}': there are already {} sky textures",
                                name, sky_textures_.capacity());
    }
    return id;
}

core::Result<MaterialId> AssetStore::add_material(const MaterialDesc& desc) {
    BYTEE_TRY(validate(desc));
    const std::scoped_lock lock{mutex_};
    BYTEE_TRY(check_references(desc));
    const MaterialId id = materials_.add(desc, textures_, default_textures_);
    if (!id.is_valid()) {
        return core::make_error(core::ErrorCode::LimitExceeded, "material '{}': there are already {} materials",
                                desc.debug_name, materials_.capacity());
    }
    return id;
}

core::Result<void> AssetStore::set_material(MaterialId material, const MaterialDesc& desc) {
    BYTEE_TRY(validate(desc));
    const std::scoped_lock lock{mutex_};
    BYTEE_TRY(check_references(desc));
    materials_.set(material, desc, textures_, default_textures_);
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
    if (gpu::Texture* found = textures_.try_get(texture)) {
        retired_textures_.push(std::move(*found), draw_count_);
        textures_.remove(texture);
        materials_.forget_texture(texture, textures_, default_textures_);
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

const Mesh* AssetStore::find_mesh(MeshId id) const noexcept {
    const std::optional<Mesh>* found = meshes_.try_get(id);
    return found != nullptr && *found ? &**found : nullptr;
}

core::Result<GeometryRange> AssetStore::allocate_geometry(std::uint32_t vertices, std::uint32_t indices) {
    const std::scoped_lock lock{mutex_};
    return geometry_.allocate(device_, vertices, indices);
}

void AssetStore::free_geometry(const GeometryRange& range) {
    const std::scoped_lock lock{mutex_};
    geometry_.free(range);
}

core::Result<void> AssetStore::check_references(const MaterialDesc& desc) const {
    if (!materials_.has_surface(desc.surface)) {
        return core::make_error(core::ErrorCode::InvalidArgument,
                                "material '{}': its surface is not one of RendererDesc::surfaces", desc.debug_name);
    }
    for (const TextureId texture :
         {desc.base_color_texture, desc.metallic_roughness_texture, desc.normal_texture, desc.emissive_texture}) {
        if (texture.is_valid() && !textures_.contains(texture)) {
            return core::make_error(core::ErrorCode::InvalidArgument, "material '{}': one of its textures was removed",
                                    desc.debug_name);
        }
    }
    return {};
}

core::Result<std::unique_ptr<AssetStore>> create_asset_store(gpu::Device& device, const AssetLimits& limits,
                                                             std::vector<SurfaceId> surfaces,
                                                             std::uint32_t frames_in_flight) {
    core::Result<gpu::Texture> white = create_pixel(device, {0xFF, 0xFF, 0xFF, 0xFF}, "white");
    if (!white) {
        return std::move(white).error();
    }
    core::Result<gpu::Texture> flat_normal = create_pixel(device, {0x80, 0x80, 0xFF, 0xFF}, "flat normal");
    if (!flat_normal) {
        return std::move(flat_normal).error();
    }
    return std::make_unique<AssetStore>(
        device, DefaultTextures{.white = std::move(*white), .flat_normal = std::move(*flat_normal)}, limits,
        std::move(surfaces), frames_in_flight);
}

} // namespace bytee::render::detail
