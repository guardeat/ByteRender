#include "packed_mesh.hpp"

#include <algorithm>

namespace bytee::render::detail {

PackedMesh pack_mesh(const MeshDesc& desc) {
    PackedMesh mesh{.vertices = pack(desc), .indices = {desc.indices.begin(), desc.indices.end()}};
    mesh.bounds = bounding_sphere(mesh.vertices.positions);
    if (!desc.skin.empty()) {
        mesh.skin = PackedSkin{.vertices = pack_skin(desc.skin), .joint_bounds = compute_joint_bounds(desc)};
    }
    return mesh;
}

bool is_valid(const PackedMesh& mesh) noexcept {
    const std::size_t count = mesh.vertices.positions.size();
    const auto has_known_joints = [&](const GpuSkinVertex& vertex) {
        return std::ranges::all_of(vertex.joints,
                                   [&](std::uint16_t joint) { return joint < mesh.skin->joint_bounds.size(); });
    };
    return count > 0 && mesh.vertices.attributes.size() == count && !mesh.indices.empty() &&
           mesh.indices.size() % 3 == 0 && std::ranges::max(mesh.indices) < count && is_finite(mesh.bounds) &&
           (!mesh.skin ||
            (mesh.skin->vertices.size() == count && std::ranges::all_of(mesh.skin->vertices, has_known_joints)));
}

} // namespace bytee::render::detail
