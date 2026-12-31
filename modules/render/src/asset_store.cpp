#include "asset_store.hpp"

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
                       std::uint32_t frames_in_flight)
    : device_(device)
    , frames_in_flight_(frames_in_flight)
    , default_textures_(std::move(default_textures))
    , meshes_(limits.meshes)
    , textures_(limits.textures)
    , sky_textures_(limits.sky_textures)
    , materials_(limits.materials, default_textures_)
    , static_groups_(limits.static_groups) {}

core::Result<MeshId> AssetStore::add_mesh(const MeshDesc& desc) {
    BYTEE_TRY(validate(desc));
    return add_mesh(pack_mesh(desc), desc.debug_name);
}

core::Result<MeshId> AssetStore::add_mesh(const PackedMesh& mesh, std::string_view name) {
    std::optional<MeshSkin> skin;
    if (mesh.skin) {
        core::Result<MeshSkin> created = create_skin(device_, *mesh.skin);
        if (!created) {
            return std::move(created).error();
        }
        skin = std::move(*created);
    }
    core::Result<GeometryRange> range = allocate_geometry(static_cast<std::uint32_t>(mesh.vertices.positions.size()),
                                                          static_cast<std::uint32_t>(mesh.indices.size()));
    if (!range) {
        return std::move(range).error();
    }
    // The buffers of a page stay what they are; only the table of pages needs the lock.
    const GeometryStore::Page* page = nullptr;
    {
        const std::scoped_lock lock{mutex_};
        page = &geometry_.page(range->page);
    }
    if (core::Result<void> uploaded = upload(device_, *page, *range, mesh); !uploaded) {
        free_geometry(*range);
        return std::move(uploaded).error();
    }
    const std::scoped_lock lock{mutex_};
    const MeshId id = meshes_.insert(Mesh{.geometry = *range, .bounds = mesh.bounds, .skin = std::move(skin)});
    if (!id.is_valid()) {
        geometry_.free(*range);
        return core::make_error(core::ErrorCode::LimitExceeded, "mesh '{}': there are already {} meshes", name,
                                meshes_.capacity());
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

core::Result<StaticGroupId> AssetStore::add_static_group(std::span<const Object> objects) {
    core::Result<StaticGroup> group = prepare_static_group(objects);
    if (!group) {
        return std::move(group).error();
    }
    core::Result<gpu::Buffer> buffer =
        device_.create_buffer({.size = objects.size() * sizeof(GpuInstance),
                               .usage = gpu::BufferUsage::Storage | gpu::BufferUsage::CopyDst,
                               .debug_name = "static instances"});
    if (!buffer) {
        return std::move(buffer).error();
    }
    group->instances = std::move(*buffer);
    group->instances_address = device_.info(group->instances).device_address;

    // From here on the materials' slots are spoken for: they are written into the instances.
    std::vector<GpuInstance> instances;
    instances.reserve(objects.size());
    {
        const std::scoped_lock lock{mutex_};
        for (std::size_t i = 0; i < group->items.size(); ++i) {
            const std::uint32_t slot = materials_.slot(group->objects[i].material);
            materials_.add_static_user(slot);
            group->items[i].material_slot = slot;
            instances.push_back(to_instance(group->objects[i], slot));
        }
    }
    const core::Result<gpu::SyncPoint> uploaded =
        device_.upload(group->instances, 0, std::as_bytes(std::span{instances}));
    const std::scoped_lock lock{mutex_};
    const StaticGroupId id = uploaded ? static_groups_.insert(std::move(*group)) : StaticGroupId{};
    if (id.is_valid()) {
        return id;
    }
    release_materials(group->items);
    if (!uploaded) {
        return uploaded.error();
    }
    return core::make_error(core::ErrorCode::LimitExceeded, "add_static_group: there are already {} static groups",
                            static_groups_.capacity());
}

core::Result<StaticGroup> AssetStore::prepare_static_group(std::span<const Object> objects) const {
    if (objects.empty() || objects.size() > k_max_instances) {
        return core::make_error(core::ErrorCode::InvalidArgument, "add_static_group: {} objects, not 1 to {}",
                                objects.size(), k_max_instances);
    }
    const std::scoped_lock lock{mutex_};
    for (std::size_t i = 0; i < objects.size(); ++i) {
        if (!meshes_.contains(objects[i].mesh) || !is_finite(objects[i].transform)) {
            return core::make_error(core::ErrorCode::InvalidArgument,
                                    "add_static_group: object {} (tag {}) has no mesh or no finite transform", i,
                                    objects[i].tag);
        }
    }
    const auto bounds_of = [this](const Object& object) {
        return transform_sphere(object.transform, meshes_.get(object.mesh).bounds);
    };
    StaticGroup group;
    group.objects.assign(objects.begin(), objects.end());
    group.regions = divide_into_regions(group.objects, bounds_of);
    group.items.reserve(objects.size());
    for (const Object& object : group.objects) {
        group.items.push_back(
            {.bounds = bounds_of(object), .mesh = object.mesh, .mirrored = is_mirrored(object.transform)});
    }
    return group;
}

void AssetStore::release_materials(std::span<const StaticItem> items) {
    for (const StaticItem& item : items) {
        materials_.remove_static_user(item.material_slot);
    }
}

void AssetStore::remove(MeshId mesh) {
    const std::scoped_lock lock{mutex_};
    if (Mesh* found = meshes_.try_get(mesh)) {
        retired_geometry_.push(found->geometry, draw_count_);
        if (found->skin) {
            retired_buffers_.push(std::move(found->skin->vertices), draw_count_);
        }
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

void AssetStore::remove(StaticGroupId group) {
    const std::scoped_lock lock{mutex_};
    if (StaticGroup* found = static_groups_.try_get(group)) {
        release_materials(found->items);
        retired_buffers_.push(std::move(found->instances), draw_count_);
        static_groups_.remove(group);
    }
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
    retired_buffers_.release(finished_draw, [](gpu::Buffer& buffer) { buffer.reset(); });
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
