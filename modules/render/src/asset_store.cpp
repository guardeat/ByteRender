#include "asset_store.hpp"

#include "mesh_data.hpp"

#include <algorithm>
#include <span>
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

} // namespace

AssetStore::AssetStore(gpu::Device& device, const AssetLimits& limits, std::uint32_t frames_in_flight)
    : device_(device)
    , frames_in_flight_(frames_in_flight)
    , meshes_(limits.meshes) {}

core::Result<MeshId> AssetStore::add_mesh(const MeshDesc& desc) {
    BYTEE_TRY(validate(desc));
    const PackedVertices vertices = pack(desc.vertices);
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

void AssetStore::remove(MeshId mesh) {
    const std::scoped_lock lock{mutex_};
    if (const Mesh* found = meshes_.try_get(mesh)) {
        retired_geometry_.push_back({.range = found->geometry, .last_draw = draw_count_});
        meshes_.remove(mesh);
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
    std::erase_if(retired_geometry_, [this](const RetiredGeometry& retired) {
        const bool unused = retired.last_draw + frames_in_flight_ <= draw_count_;
        if (unused) {
            geometry_.free(retired.range);
        }
        return unused;
    });
}

core::Result<GeometryRange> AssetStore::allocate_geometry(std::uint32_t vertices, std::uint32_t indices) {
    const std::scoped_lock lock{mutex_};
    return geometry_.allocate(device_, vertices, indices);
}

void AssetStore::free_geometry(const GeometryRange& range) {
    const std::scoped_lock lock{mutex_};
    geometry_.free(range);
}

} // namespace bytee::render::detail
