#include "skinning.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace bytee::render::detail {

namespace {

// How much a matrix can stretch a distance, at most: the root of the largest eigenvalue of transpose(M) * M, which is
// no larger than any row's sum. Exact if the columns are at right angles.
float max_scale(const math::Mat4& matrix) noexcept {
    const auto column = [&matrix](std::size_t i) {
        const math::Vec4 value = matrix.columns[i];
        return math::Vec3{value.x, value.y, value.z};
    };
    const math::Vec3 x = column(0);
    const math::Vec3 y = column(1);
    const math::Vec3 z = column(2);
    const float xy = math::abs(math::dot(x, y));
    const float yz = math::abs(math::dot(y, z));
    const float zx = math::abs(math::dot(z, x));
    return std::sqrt(math::max(math::length_squared(x) + xy + zx,
                               math::max(math::length_squared(y) + xy + yz, math::length_squared(z) + yz + zx)));
}

Sphere enclosing(const Sphere& a, const Sphere& b) noexcept {
    const float distance = math::distance(a.center, b.center);
    if (distance + b.radius <= a.radius) {
        return a;
    }
    if (distance + a.radius <= b.radius) {
        return b;
    }
    const float radius = (distance + a.radius + b.radius) * 0.5f;
    return {.center = math::lerp(a.center, b.center, (radius - a.radius) / distance), .radius = radius};
}

// Calls function(joint, vertex) for every joint that moves a vertex.
template <class Function_>
void for_each_influence(const MeshDesc& desc, Function_ function) {
    for (std::size_t i = 0; i < desc.vertices.size(); ++i) {
        for (std::size_t influence = 0; influence < desc.skin[i].joints.size(); ++influence) {
            if (desc.skin[i].weights[influence] > 0.0f) {
                function(desc.skin[i].joints[influence], desc.vertices[i]);
            }
        }
    }
}

} // namespace

JointBounds compute_joint_bounds(const MeshDesc& desc) {
    std::vector<std::optional<Box>> boxes;
    for_each_influence(desc, [&boxes](std::uint16_t joint, const Vertex& vertex) {
        boxes.resize(std::max(boxes.size(), std::size_t{joint} + 1));
        std::optional<Box>& box = boxes[joint];
        box = including(box.value_or(Box{.low = vertex.position, .high = vertex.position}), vertex.position);
    });
    JointBounds bounds(boxes.size());
    for (std::size_t joint = 0; joint < boxes.size(); ++joint) {
        if (boxes[joint]) {
            bounds[joint] = Sphere{.center = (boxes[joint]->low + boxes[joint]->high) * 0.5f};
        }
    }
    for_each_influence(desc, [&bounds](std::uint16_t joint, const Vertex& vertex) {
        Sphere& sphere = *bounds[joint];
        sphere.radius = math::max(sphere.radius, math::distance(sphere.center, vertex.position));
    });
    return bounds;
}

std::vector<GpuSkinVertex> pack_skin(std::span<const SkinVertex> skin) {
    std::vector<GpuSkinVertex> packed;
    packed.reserve(skin.size());
    for (const SkinVertex& vertex : skin) {
        float sum = 0.0f;
        for (const float weight : vertex.weights) {
            sum += weight;
        }
        GpuSkinVertex& out = packed.emplace_back();
        for (std::size_t i = 0; i < vertex.joints.size(); ++i) {
            out.joints[i] = vertex.weights[i] > 0.0f ? vertex.joints[i] : std::uint16_t{0};
            out.weights[i] = static_cast<std::uint16_t>(std::lround(vertex.weights[i] / sum * 65535.0f));
        }
    }
    return packed;
}

Sphere posed_bounds(const JointBounds& bounds, std::span<const math::Mat4> joints) noexcept {
    std::optional<Sphere> all;
    for (std::size_t joint = 0; joint < bounds.size(); ++joint) {
        if (!bounds[joint]) {
            continue;
        }
        const Sphere posed{.center = math::transform_point(joints[joint], bounds[joint]->center),
                           .radius = bounds[joint]->radius * max_scale(joints[joint])};
        all = all ? enclosing(*all, posed) : posed;
    }
    return all.value_or(Sphere{});
}

} // namespace bytee::render::detail
