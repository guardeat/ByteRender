#pragma once

#include <bytee/core/result.hpp>
#include <bytee/math/mat.hpp>
#include <bytee/render/bounds.hpp>
#include <bytee/render/mesh.hpp>

#include <cgltf.h>
#include <cstddef>
#include <span>
#include <string>
#include <vector>

namespace bytee::render::gltf::detail {

// Whether a skin can pose the primitive: its vertices have joints and weights.
[[nodiscard]] bool has_skin(const cgltf_primitive& primitive) noexcept;

// The triangles of a primitive; none if it has only points or lines, or no positions. `joint_count`: of the skin that
// poses it, 0 without one.
[[nodiscard]] core::Result<MeshData> read_mesh(const cgltf_primitive& primitive, std::size_t joint_count,
                                               std::vector<std::string>& left_out);

// The mesh as `matrix` takes it, for matrices that no Transform can express. `matrix` flattens nothing.
void transform_mesh(MeshData& mesh, const math::Mat4& matrix);

// Around the vertices, moved by `joints` if the mesh has a skin. The mesh is not empty; its joints are in range.
[[nodiscard]] Box box_around(const MeshData& mesh, std::span<const math::Mat4> joints);

} // namespace bytee::render::gltf::detail
