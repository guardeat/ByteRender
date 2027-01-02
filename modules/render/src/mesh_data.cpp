#include "mesh_data.hpp"

#include <bytee/core/assert.hpp>

#include <cmath>
#include <cstdint>

namespace bytee::render::detail {

namespace {

bool is_finite(math::Vec3 v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool has_valid_weights(const SkinVertex& vertex) noexcept {
    float sum = 0.0f;
    for (const float weight : vertex.weights) {
        if (!(weight >= 0.0f)) { // also what is not a number
            return false;
        }
        sum += weight;
    }
    return sum > 0.0f && std::isfinite(sum);
}

} // namespace

bool is_finite(const math::Transform& transform) noexcept {
    const math::Quat& rotation = transform.rotation;
    return is_finite(transform.translation) && is_finite(transform.scale) &&
           std::isfinite(rotation.x + rotation.y + rotation.z + rotation.w);
}

bool is_finite(const Sphere& sphere) noexcept {
    return std::isfinite(sphere.center.x + sphere.center.y + sphere.center.z + sphere.radius);
}

core::Result<void> validate(const MeshDesc& desc) {
    if (desc.vertices.empty() || desc.indices.empty() || desc.indices.size() % 3 != 0) {
        return core::make_error(core::ErrorCode::InvalidArgument,
                                "mesh '{}': {} vertices and {} indices are not a list of triangles", desc.debug_name,
                                desc.vertices.size(), desc.indices.size());
    }
    if (!desc.tangents.empty() && desc.tangents.size() != desc.vertices.size()) {
        return core::make_error(core::ErrorCode::InvalidArgument, "mesh '{}': {} tangents for {} vertices",
                                desc.debug_name, desc.tangents.size(), desc.vertices.size());
    }
    for (std::size_t i = 0; i < desc.tangents.size(); ++i) {
        const math::Vec4& tangent = desc.tangents[i];
        const float length_squared = math::length_squared(math::Vec3{tangent.x, tangent.y, tangent.z});
        if (!std::isfinite(length_squared + tangent.w) || length_squared == 0.0f) {
            return core::make_error(core::ErrorCode::InvalidArgument, "mesh '{}': tangent {} has no direction",
                                    desc.debug_name, i);
        }
    }
    if (!desc.skin.empty() && desc.skin.size() != desc.vertices.size()) {
        return core::make_error(core::ErrorCode::InvalidArgument, "mesh '{}': {} skin vertices for {} vertices",
                                desc.debug_name, desc.skin.size(), desc.vertices.size());
    }
    for (std::size_t i = 0; i < desc.skin.size(); ++i) {
        if (!has_valid_weights(desc.skin[i])) {
            return core::make_error(core::ErrorCode::InvalidArgument,
                                    "mesh '{}': the joint weights of vertex {} are negative or all 0", desc.debug_name,
                                    i);
        }
    }
    for (std::size_t i = 0; i < desc.indices.size(); ++i) {
        if (desc.indices[i] >= desc.vertices.size()) {
            return core::make_error(core::ErrorCode::InvalidArgument, "mesh '{}': index {} is {}, of {} vertices",
                                    desc.debug_name, i, desc.indices[i], desc.vertices.size());
        }
    }
    for (std::size_t i = 0; i < desc.vertices.size(); ++i) {
        const Vertex& vertex = desc.vertices[i];
        if (!is_finite(vertex.position) || !is_finite(vertex.normal) || math::length_squared(vertex.normal) == 0.0f ||
            !std::isfinite(vertex.uv.x + vertex.uv.y)) {
            return core::make_error(core::ErrorCode::InvalidArgument,
                                    "mesh '{}': vertex {} has no normal, or a number that is not finite",
                                    desc.debug_name, i);
        }
    }
    return {};
}

PackedVertices pack(const MeshDesc& desc) {
    std::vector<math::Vec4> computed;
    std::span<const math::Vec4> tangents = desc.tangents;
    if (tangents.empty()) {
        computed = compute_tangents(desc);
        tangents = computed;
    }
    PackedVertices packed;
    packed.positions.reserve(desc.vertices.size());
    packed.attributes.reserve(desc.vertices.size());
    for (std::size_t i = 0; i < desc.vertices.size(); ++i) {
        const Vertex& vertex = desc.vertices[i];
        packed.positions.push_back(vertex.position);
        packed.attributes.push_back({.normal = pack_direction(math::normalize(vertex.normal)),
                                     .tangent = pack_tangent(tangents[i]),
                                     .uv = vertex.uv});
    }
    return packed;
}

std::vector<math::Vec4> compute_tangents(const MeshDesc& desc) {
    struct UvAxes {
        math::Vec3 right; // where U grows
        math::Vec3 up;    // where V shrinks: V points down in a texture
    };
    std::vector<UvAxes> axes(desc.vertices.size());
    for (std::size_t i = 0; i < desc.indices.size(); i += 3) {
        const std::span<const std::uint32_t> corners = desc.indices.subspan(i, 3);
        const Vertex& a = desc.vertices[corners[0]];
        const Vertex& b = desc.vertices[corners[1]];
        const Vertex& c = desc.vertices[corners[2]];
        const math::Vec3 ab = b.position - a.position;
        const math::Vec3 ac = c.position - a.position;
        const math::Vec2 uv_ab = b.uv - a.uv;
        const math::Vec2 uv_ac = c.uv - a.uv;
        const float area = uv_ab.x * uv_ac.y - uv_ac.x * uv_ab.y;
        if (area == 0.0f) {
            continue;
        }
        const float sign = area > 0.0f ? 1.0f : -1.0f; // large triangles count more: no division by the area
        const math::Vec3 right = (ab * uv_ac.y - ac * uv_ab.y) * sign;
        const math::Vec3 up = (ab * uv_ac.x - ac * uv_ab.x) * sign;
        for (const std::uint32_t corner : corners) {
            axes[corner].right += right;
            axes[corner].up += up;
        }
    }
    std::vector<math::Vec4> tangents;
    tangents.reserve(axes.size());
    for (std::size_t i = 0; i < axes.size(); ++i) {
        const math::Vec3 normal = math::normalize(desc.vertices[i].normal);
        const math::Vec3 along = axes[i].right - normal * math::dot(normal, axes[i].right);
        const math::Vec3 tangent = math::normalize_or(along, math::perpendicular(normal), 1e-12f);
        const bool turned = math::dot(math::cross(normal, tangent), axes[i].up) < 0.0f;
        tangents.push_back(math::extend(tangent, turned ? -1.0f : 1.0f));
    }
    return tangents;
}

Sphere bounding_sphere(std::span<const math::Vec3> points) noexcept {
    BYTEE_ASSERT(!points.empty(), "bounding_sphere: no points");
    Box box{.low = points.front(), .high = points.front()};
    for (const math::Vec3 point : points) {
        box = including(box, point);
    }
    const math::Vec3 center = (box.low + box.high) * 0.5f;
    float radius_squared = 0.0f;
    for (const math::Vec3 point : points) {
        radius_squared = math::max(radius_squared, math::distance_squared(center, point));
    }
    return {.center = center, .radius = std::sqrt(radius_squared)};
}

} // namespace bytee::render::detail
