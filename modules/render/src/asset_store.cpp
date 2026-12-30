#include "asset_store.hpp"

#include "mesh_data.hpp"
#include "texture_upload.hpp"

#include <array>
#include <span>
#include <string_view>
#include <utility>

namespace bytee::render::detail {

namespace {

core::Result<void> upload(gpu::Device& device, const GeometryStore::Page& page, const GeometryRange& range,
                          const PackedVertices& vertices, std::span<const std::uint32_t> indices) {
    BYTEE_TRY(device.upload(page.positions, std::uint64_t{range.vertices.first} * sizeof(math::Vec3),
                            std::as_bytes(std::span{vertices.positions})));
    BYTEE_TRY(device.upload(page.attributes, std::uint64_t{range.vertices.first} * sizeof(GpuVertexAttributes),
                            std::as_bytes(std::span{vertices.attributes})));
    BYTEE_TRY(device.upload(page.indices, std::uint64_t{range.indices.first} * sizeof(std::uint32_t),
                            std::as_bytes(indices)));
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

} // namespace

AssetStore::AssetStore(gpu::Device& device, DefaultTextures default_textures, const AssetLimits& limits,
                       std::uint32_t frames_in_flight)
    : device_(device)
    , frames_in_flight_(frames_in_flight)
    , default_textures_(std::move(default_textures))
    , meshes_(limits.meshes)
    , textures_(limits.textures)
    , materials_(limits.materials, default_textures_) {}

core::Result<MeshId> AssetStore::add_mesh(const MeshDesc& desc) {
    BYTEE_TRY(validate(desc));
    const PackedVertices vertices = pack(desc);
    const Sphere bounds = bounding_sphere(vertices.positions);
    core::Result<GeometryRange> range = allocate_geometry(static_cast<std::uint32_t>(desc.vertices.size()),
                                                          static_cast<std::uint32_t>(desc.indices.size()));
    if (!range) {
        return std::move(range).error();
    }
    // The buffers of a page stay what they are; only the table of pages needs the lock.
    const GeometryStore::Page* page = nullptr;
    {
        const std::scoped_lock lock{mutex_};
        page = &geometry_.page(range->page);
    }
    if (core::Result<void> uploaded = upload(device_, *page, *range, vertices, desc.indices); !uploaded) {
        free_geometry(*range);
        return std::move(uploaded).error();
    }
    const std::scoped_lock lock{mutex_};
    const MeshId id = meshes_.insert(Mesh{.geometry = *range, .bounds = bounds});
    if (!id.is_valid()) {
        geometry_.free(*range);
        return core::make_error(core::ErrorCode::LimitExceeded, "mesh '{}': there are already {} meshes",
                                desc.debug_name, meshes_.capacity());
    }
    return id;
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

core::Result<MaterialId> AssetStore::add_material(const MaterialDesc& desc) {
    BYTEE_TRY(validate(desc));
    const std::scoped_lock lock{mutex_};
    BYTEE_TRY(check_textures(desc));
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
    BYTEE_TRY(check_textures(desc));
    materials_.set(material, desc, textures_, default_textures_);
    return {};
}

void AssetStore::remove(MeshId mesh) {
    const std::scoped_lock lock{mutex_};
    if (const Mesh* found = meshes_.try_get(mesh)) {
        retired_geometry_.push(found->geometry, draw_count_);
        meshes_.remove(mesh);
    }
}

void AssetStore::remove(TextureId texture) {
    const std::scoped_lock lock{mutex_};
    if (gpu::Texture* found = textures_.try_get(texture)) {
        retired_textures_.push(std::move(*found), draw_count_);
        textures_.remove(texture);
        materials_.forget_texture(texture, textures_, default_textures_);
    }
}

void AssetStore::remove(MaterialId material) {
    const std::scoped_lock lock{mutex_};
    materials_.remove(material);
}

std::optional<Sphere> AssetStore::bounds(MeshId mesh) const {
    const std::scoped_lock lock{mutex_};
    const Mesh* found = meshes_.try_get(mesh);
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
    retired_textures_.release(finished_draw, [](gpu::Texture& texture) { texture.reset(); });
}

core::Result<GeometryRange> AssetStore::allocate_geometry(std::uint32_t vertices, std::uint32_t indices) {
    const std::scoped_lock lock{mutex_};
    return geometry_.allocate(device_, vertices, indices);
}

void AssetStore::free_geometry(const GeometryRange& range) {
    const std::scoped_lock lock{mutex_};
    geometry_.free(range);
}

core::Result<void> AssetStore::check_textures(const MaterialDesc& desc) const {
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
        frames_in_flight);
}

} // namespace bytee::render::detail
