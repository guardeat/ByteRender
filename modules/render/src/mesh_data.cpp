#include "mesh_data.hpp"

#include <bytee/core/assert.hpp>

#include <cmath>

namespace bytee::render::detail {

namespace {

bool is_finite(math::Vec3 v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

} // namespace

core::Result<void> validate(const MeshDesc& desc) {
    if (desc.vertices.empty() || desc.indices.empty() || desc.indices.size() % 3 != 0) {
        return core::make_error(core::ErrorCode::InvalidArgument,
                                "mesh '{}': {} vertices and {} indices are not a list of triangles", desc.debug_name,
                                desc.vertices.size(), desc.indices.size());
    }
    for (std::size_t i = 0; i < desc.indices.size(); ++i) {
        if (desc.indices[i] >= desc.vertices.size()) {
            return core::make_error(core::ErrorCode::InvalidArgument, "mesh '{}': index {} is {}, of {} vertices",
                                    desc.debug_name, i, desc.indices[i], desc.vertices.size());
        }
    }
    for (std::size_t i = 0; i < desc.vertices.size(); ++i) {
        const Vertex& vertex = desc.vertices[i];
        if (!is_finite(vertex.position) || !is_finite(vertex.normal) || math::length_squared(vertex.normal) == 0.0f) {
            return core::make_error(core::ErrorCode::InvalidArgument,
                                    "mesh '{}': vertex {} has no finite position or no normal", desc.debug_name, i);
        }
    }
    return {};
}

PackedVertices pack(std::span<const Vertex> vertices) {
    PackedVertices packed;
    packed.positions.reserve(vertices.size());
    packed.attributes.reserve(vertices.size());
    for (const Vertex& vertex : vertices) {
        packed.positions.push_back(vertex.position);
        packed.attributes.push_back({.normal = pack_normal(vertex.normal), .uv = vertex.uv});
    }
    return packed;
}

Sphere bounding_sphere(std::span<const math::Vec3> points) noexcept {
    BYTEE_ASSERT(!points.empty(), "bounding_sphere: no points");
    math::Vec3 low = points.front();
    math::Vec3 high = points.front();
    for (const math::Vec3 point : points) {
        low = math::min(low, point);
        high = math::max(high, point);
    }
    const math::Vec3 center = (low + high) * 0.5f;
    float radius_squared = 0.0f;
    for (const math::Vec3 point : points) {
        radius_squared = math::max(radius_squared, math::distance_squared(center, point));
    }
    return {.center = center, .radius = std::sqrt(radius_squared)};
}

} // namespace bytee::render::detail
