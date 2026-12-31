#include "gltf_mesh.hpp"

#include "left_out.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <utility>

namespace bytee::render::gltf::detail {

namespace {

// All numbers of an attribute, `components` for each vertex; none if the primitive does not have it.
core::Result<std::vector<float>> read_floats(const cgltf_primitive& primitive, cgltf_attribute_type type,
                                             std::size_t components) {
    const cgltf_accessor* accessor = cgltf_find_accessor(&primitive, type, 0);
    if (accessor == nullptr) {
        return std::vector<float>{};
    }
    std::vector<float> values(accessor->count * components);
    if (cgltf_num_components(accessor->type) != components ||
        cgltf_accessor_unpack_floats(accessor, values.data(), values.size()) != values.size()) {
        return core::make_error(core::ErrorCode::InvalidArgument, "glTF: a mesh with an unreadable attribute");
    }
    return values;
}

core::Result<void> read_vertices(const cgltf_primitive& primitive, MeshData& mesh) {
    const core::Result<std::vector<float>> positions = read_floats(primitive, cgltf_attribute_type_position, 3);
    const core::Result<std::vector<float>> normals = read_floats(primitive, cgltf_attribute_type_normal, 3);
    const core::Result<std::vector<float>> uvs = read_floats(primitive, cgltf_attribute_type_texcoord, 2);
    const core::Result<std::vector<float>> tangents = read_floats(primitive, cgltf_attribute_type_tangent, 4);
    for (const auto* attribute : {&positions, &normals, &uvs, &tangents}) {
        if (!*attribute) {
            return attribute->error();
        }
    }
    mesh.vertices.resize(positions->size() / 3); // cgltf_validate: all attributes are equally long
    for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
        Vertex& vertex = mesh.vertices[i];
        vertex.position = {(*positions)[i * 3], (*positions)[i * 3 + 1], (*positions)[i * 3 + 2]};
        if (!normals->empty()) {
            const math::Vec3 normal{(*normals)[i * 3], (*normals)[i * 3 + 1], (*normals)[i * 3 + 2]};
            vertex.normal = math::normalize_or(normal, vertex.normal);
        }
        if (!uvs->empty()) {
            vertex.uv = {(*uvs)[i * 2], (*uvs)[i * 2 + 1]};
        }
    }
    if (!normals->empty()) { // without normals, tangents mean nothing
        for (std::size_t i = 0; i < tangents->size(); i += 4) {
            mesh.tangents.push_back({(*tangents)[i], (*tangents)[i + 1], (*tangents)[i + 2], (*tangents)[i + 3]});
        }
    }
    return {};
}

core::Result<void> read_skin(const cgltf_primitive& primitive, std::size_t joint_count, MeshData& mesh) {
    const cgltf_accessor* joints = cgltf_find_accessor(&primitive, cgltf_attribute_type_joints, 0);
    const core::Result<std::vector<float>> weights = read_floats(primitive, cgltf_attribute_type_weights, 4);
    if (!weights) {
        return weights.error();
    }
    if (joints == nullptr || weights->empty()) {
        return {};
    }
    mesh.skin.resize(mesh.vertices.size());
    for (std::size_t i = 0; i < mesh.skin.size(); ++i) {
        std::array<cgltf_uint, 4> indices{};
        if (!cgltf_accessor_read_uint(joints, i, indices.data(), indices.size()) ||
            std::ranges::max(indices) >= joint_count) {
            return core::make_error(core::ErrorCode::InvalidArgument, "glTF: a skin with unreadable joints");
        }
        for (std::size_t j = 0; j < indices.size(); ++j) {
            mesh.skin[i].joints[j] = static_cast<std::uint16_t>(indices[j]);
            mesh.skin[i].weights[j] = (*weights)[i * 4 + j];
        }
    }
    return {};
}

std::vector<std::uint32_t> read_corners(const cgltf_primitive& primitive, std::size_t vertex_count) {
    std::vector<std::uint32_t> corners(primitive.indices != nullptr ? primitive.indices->count : vertex_count);
    for (std::size_t i = 0; i < corners.size(); ++i) {
        corners[i] = primitive.indices != nullptr
                         ? static_cast<std::uint32_t>(cgltf_accessor_read_index(primitive.indices, i))
                         : static_cast<std::uint32_t>(i);
    }
    return corners;
}

// Strips and fans become separate triangles, in the order the specification gives.
std::vector<std::uint32_t> to_triangles(cgltf_primitive_type type, std::vector<std::uint32_t> corners) {
    if (type == cgltf_primitive_type_triangles) {
        corners.resize(corners.size() / 3 * 3);
        return corners;
    }
    std::vector<std::uint32_t> triangles;
    for (std::size_t i = 0; i + 2 < corners.size(); ++i) {
        const std::size_t odd = i % 2;
        if (type == cgltf_primitive_type_triangle_strip) {
            triangles.insert(triangles.end(), {corners[i], corners[i + 1 + odd], corners[i + 2 - odd]});
        } else {
            triangles.insert(triangles.end(), {corners[i + 1], corners[i + 2], corners[0]});
        }
    }
    return triangles;
}

// What the specification demands of meshes without normals: every triangle has its own corners and is flat.
void make_flat(MeshData& mesh) {
    MeshData flat;
    for (std::size_t i = 0; i < mesh.indices.size(); ++i) {
        const std::uint32_t corner = mesh.indices[i];
        flat.vertices.push_back(mesh.vertices[corner]);
        if (!mesh.skin.empty()) {
            flat.skin.push_back(mesh.skin[corner]);
        }
        flat.indices.push_back(static_cast<std::uint32_t>(i));
    }
    for (std::size_t i = 0; i < flat.vertices.size(); i += 3) {
        const std::span<Vertex, 3> triangle{&flat.vertices[i], 3};
        const math::Vec3 normal =
            math::cross(triangle[1].position - triangle[0].position, triangle[2].position - triangle[0].position);
        for (Vertex& vertex : triangle) {
            vertex.normal = math::normalize_or(normal, vertex.normal);
        }
    }
    mesh = std::move(flat);
}

} // namespace

core::Result<MeshData> read_mesh(const cgltf_primitive& primitive, std::size_t joint_count,
                                 std::vector<std::string>& left_out) {
    MeshData mesh;
    if (primitive.type != cgltf_primitive_type_triangles && primitive.type != cgltf_primitive_type_triangle_strip &&
        primitive.type != cgltf_primitive_type_triangle_fan) {
        leave_out(left_out, "points and lines");
        return mesh;
    }
    if (primitive.targets_count > 0) {
        leave_out(left_out, "morph targets");
    }
    if (cgltf_find_accessor(&primitive, cgltf_attribute_type_color, 0) != nullptr) {
        leave_out(left_out, "vertex colors");
    }
    if (cgltf_find_accessor(&primitive, cgltf_attribute_type_joints, 1) != nullptr) {
        leave_out(left_out, "more than four joints per vertex");
    }
    BYTEE_TRY(read_vertices(primitive, mesh));
    if (joint_count > 0) {
        BYTEE_TRY(read_skin(primitive, joint_count, mesh));
    }
    mesh.indices = to_triangles(primitive.type, read_corners(primitive, mesh.vertices.size()));
    if (cgltf_find_accessor(&primitive, cgltf_attribute_type_normal, 0) == nullptr) {
        make_flat(mesh);
    }
    return mesh;
}

void transform_mesh(MeshData& mesh, const math::Mat4& matrix) {
    const math::Mat3 block = math::to_mat3(matrix);
    const float side = math::determinant(block) < 0.0f ? -1.0f : 1.0f; // mirrored: inside out
    // Normals stay at right angles to the surface: they take the cofactors.
    const math::Mat3 cofactors{{math::cross(block.columns[1], block.columns[2]),
                                math::cross(block.columns[2], block.columns[0]),
                                math::cross(block.columns[0], block.columns[1])}};
    for (Vertex& vertex : mesh.vertices) {
        vertex.position = math::transform_point(matrix, vertex.position);
        vertex.normal = math::normalize_or(cofactors * vertex.normal * side, vertex.normal);
    }
    for (math::Vec4& tangent : mesh.tangents) {
        const math::Vec3 direction = math::normalize_or(block * tangent.xyz(), tangent.xyz());
        tangent = math::extend(direction, tangent.w * side);
    }
    if (side < 0.0f) {
        for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
            std::swap(mesh.indices[i + 1], mesh.indices[i + 2]);
        }
    }
}

Box box_around(const MeshData& mesh, std::span<const math::Mat4> joints) {
    const auto position_of = [&](std::size_t vertex) {
        const math::Vec3 position = mesh.vertices[vertex].position;
        if (mesh.skin.empty()) {
            return position;
        }
        const SkinVertex& skin = mesh.skin[vertex];
        math::Vec3 sum;
        float weight = 0.0f;
        for (std::size_t i = 0; i < skin.joints.size(); ++i) {
            if (skin.weights[i] > 0.0f) {
                sum += math::transform_point(joints[skin.joints[i]], position) * skin.weights[i];
                weight += skin.weights[i];
            }
        }
        return weight > 0.0f ? sum / weight : position;
    };
    Box box{.low = position_of(0), .high = position_of(0)};
    for (std::size_t i = 1; i < mesh.vertices.size(); ++i) {
        box.low = math::min(box.low, position_of(i));
        box.high = math::max(box.high, position_of(i));
    }
    return box;
}

} // namespace bytee::render::gltf::detail
