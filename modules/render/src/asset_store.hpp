#pragma once

#include "geometry_store.hpp"

#include <bytee/core/pool.hpp>
#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/render/assets.hpp>

#include <cstdint>
#include <mutex>
#include <optional>
#include <vector>

namespace bytee::render::detail {

struct Mesh {
    GeometryRange geometry;
    Sphere bounds;
};

// What is behind Assets. The mutex guards the tables; data is prepared and uploaded without it, so loading never keeps
// a drawing thread waiting for longer than a table entry takes.
class AssetStore {
private:
    struct RetiredGeometry {
        GeometryRange range;
        std::uint64_t last_draw = 0; // that may use it
    };

    gpu::Device& device_;
    std::uint32_t frames_in_flight_;

    mutable std::mutex mutex_;
    core::Pool<Mesh, MeshTag> meshes_;
    GeometryStore geometry_;
    std::vector<RetiredGeometry> retired_geometry_;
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
    };

    AssetStore(gpu::Device& device, const AssetLimits& limits, std::uint32_t frames_in_flight);

    [[nodiscard]] core::Result<MeshId> add_mesh(const MeshDesc& desc);
    void remove(MeshId mesh);
    [[nodiscard]] std::optional<Sphere> bounds(MeshId mesh) const;

    // The GPU is done with the draw `frames_in_flight` before this one: frees what only that one used.
    void begin_draw();

private:
    [[nodiscard]] core::Result<GeometryRange> allocate_geometry(std::uint32_t vertices, std::uint32_t indices);
    void free_geometry(const GeometryRange& range); // of a mesh nobody has seen
};

} // namespace bytee::render::detail
