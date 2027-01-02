#include "gltf_file.hpp"
#include "gltf_material.hpp"
#include "gltf_mesh.hpp"
#include "left_out.hpp"

#include <bytee/render/gltf/model.hpp>

#include <map>
#include <span>
#include <utility>

namespace bytee::render::gltf {

namespace {

math::Mat4 to_mat4(const cgltf_float (&values)[16]) noexcept {
    math::Mat4 matrix;
    for (std::size_t column = 0; column < 4; ++column) {
        const cgltf_float* v = &values[column * 4];
        matrix.columns[column] = {v[0], v[1], v[2], v[3]};
    }
    return matrix;
}

math::Mat4 place_of(const cgltf_node& node) noexcept {
    cgltf_float values[16];
    cgltf_node_transform_world(&node, values);
    return to_mat4(values);
}

// None: the matrix shears, which happens where a turned node is in one that is stretched along one axis.
std::optional<math::Transform> to_exact_transform(const math::Mat4& matrix) noexcept {
    const math::Transform transform = math::to_transform(matrix);
    const float size = math::length(transform.scale);
    const math::Mat3 difference = math::to_mat3(math::to_mat4(transform));
    for (std::size_t i = 0; i < 3; ++i) {
        if (math::distance(difference.columns[i], matrix.columns[i].xyz()) > size * 1.0e-3f) {
            return std::nullopt;
        }
    }
    return transform;
}

class ModelLoader {
private:
    struct MeshKey {
        const cgltf_primitive* primitive = nullptr;
        std::optional<std::uint32_t> skin;

        auto operator<=>(const MeshKey&) const = default;
    };
    struct LoadedMesh {
        MeshId id;
        Box bounds; // before the part's transform
    };

    const detail::GltfFile& file_;
    Assets& assets_;
    Model model_;
    detail::MaterialLoader materials_{file_, assets_, model_};
    std::map<MeshKey, LoadedMesh> meshes_;

public:
    ModelLoader(const detail::GltfFile& file, Assets& assets) noexcept
        : file_(file)
        , assets_(assets) {}

    [[nodiscard]] core::Result<Model> load() {
        if (core::Result<void> loaded = load_scene(); !loaded) {
            remove_model(assets_, model_);
            return std::move(loaded).error();
        }
        return std::move(model_);
    }

private:
    [[nodiscard]] core::Result<void> load_scene() {
        BYTEE_TRY(load_skins());
        std::vector<const cgltf_node*> nodes;
        if (const cgltf_scene* scene = file_.scene()) {
            nodes.assign(scene->nodes, scene->nodes + scene->nodes_count);
        }
        while (!nodes.empty()) {
            const cgltf_node& node = *nodes.back();
            nodes.pop_back();
            nodes.insert(nodes.end(), node.children, node.children + node.children_count);
            BYTEE_TRY(load_node(node));
        }
        return {};
    }

    [[nodiscard]] core::Result<void> load_skins() {
        const cgltf_data& data = file_.data();
        for (const cgltf_skin& skin : std::span{data.skins, data.skins_count}) {
            const cgltf_accessor* inverse_binds = skin.inverse_bind_matrices;
            if (inverse_binds != nullptr &&
                (inverse_binds->type != cgltf_type_mat4 || inverse_binds->count < skin.joints_count)) {
                return core::make_error(core::ErrorCode::InvalidArgument, "glTF: a skin without its matrices");
            }
            Skin& loaded = model_.skins.emplace_back();
            for (std::size_t i = 0; i < skin.joints_count; ++i) {
                const cgltf_node& node = *skin.joints[i];
                Skin::Joint& joint = loaded.joints.emplace_back();
                joint.name = node.name != nullptr ? node.name : "";
                if (inverse_binds != nullptr) {
                    cgltf_float values[16];
                    if (!cgltf_accessor_read_float(inverse_binds, i, values, 16)) {
                        return core::make_error(core::ErrorCode::NotSupported, "glTF: a skin with sparse matrices");
                    }
                    joint.inverse_bind = to_mat4(values);
                }
                loaded.rest_pose.push_back(place_of(node) * joint.inverse_bind);
            }
        }
        return {};
    }

    [[nodiscard]] core::Result<void> load_node(const cgltf_node& node) {
        if (node.light != nullptr) {
            detail::leave_out(model_.left_out, "lights");
        }
        if (node.mesh == nullptr) {
            return {};
        }
        if (node.has_mesh_gpu_instancing) {
            detail::leave_out(model_.left_out, "many copies of a mesh in one node (EXT_mesh_gpu_instancing)");
        }
        const math::Mat4 place = place_of(node);
        for (const cgltf_primitive& primitive : std::span{node.mesh->primitives, node.mesh->primitives_count}) {
            BYTEE_TRY(load_part(node, primitive, place));
        }
        return {};
    }

    [[nodiscard]] core::Result<void> load_part(const cgltf_node& node, const cgltf_primitive& primitive,
                                               const math::Mat4& place) {
        Part part;
        // A skin alone says where its vertices go: the place of the node means nothing then.
        const bool posed = node.skin != nullptr && detail::has_skin(primitive);
        if (!posed && math::determinant(math::to_mat3(place)) == 0.0f) {
            return {}; // of no size: it cannot be seen
        }
        if (posed) {
            part.skin = static_cast<std::uint32_t>(node.skin - file_.data().skins);
        }
        const std::optional<math::Transform> transform = posed ? math::Transform{} : to_exact_transform(place);
        part.transform = transform.value_or(math::Transform{});
        const core::Result<LoadedMesh> mesh = transform ? shared_mesh({.primitive = &primitive, .skin = part.skin})
                                                        : add_mesh({.primitive = &primitive}, &place);
        if (!mesh) {
            return mesh.error();
        }
        if (!mesh->id.is_valid()) {
            return {}; // no triangles
        }
        part.mesh = mesh->id;
        const core::Result<MaterialId> material = materials_.load(primitive.material);
        if (!material) {
            return material.error();
        }
        part.material = *material;
        grow_bounds(mesh->bounds, part.transform);
        model_.parts.push_back(part);
        return {};
    }

    [[nodiscard]] core::Result<LoadedMesh> shared_mesh(const MeshKey& key) {
        if (const auto known = meshes_.find(key); known != meshes_.end()) {
            return known->second;
        }
        const core::Result<LoadedMesh> mesh = add_mesh(key, nullptr);
        if (mesh) {
            meshes_.emplace(key, *mesh);
        }
        return mesh;
    }

    // An invalid id: there are no triangles. `place`: where the vertices are moved to, or nullptr.
    [[nodiscard]] core::Result<LoadedMesh> add_mesh(const MeshKey& key, const math::Mat4* place) {
        const std::span<const math::Mat4> joints =
            key.skin ? model_.skins[*key.skin].rest_pose : std::span<const math::Mat4>{};
        core::Result<MeshData> mesh = detail::read_mesh(*key.primitive, joints.size(), model_.left_out);
        if (!mesh) {
            return std::move(mesh).error();
        }
        if (mesh->indices.empty()) {
            return LoadedMesh{};
        }
        if (place != nullptr) {
            detail::transform_mesh(*mesh, *place);
        }
        const core::Result<MeshId> id = assets_.add_mesh(*mesh);
        if (!id) {
            return id.error();
        }
        model_.meshes.push_back(*id);
        return LoadedMesh{.id = *id, .bounds = detail::box_around(*mesh, joints)};
    }

    // By the corners of the part's box: exact unless it is turned.
    void grow_bounds(const Box& box, const math::Transform& transform) {
        for (std::uint32_t i = 0; i < 8; ++i) {
            const math::Vec3 corner{(i & 1) != 0 ? box.high.x : box.low.x, (i & 2) != 0 ? box.high.y : box.low.y,
                                    (i & 4) != 0 ? box.high.z : box.low.z};
            const math::Vec3 place = math::transform_point(transform, corner);
            const bool is_first = model_.parts.empty() && i == 0;
            model_.bounds = including(is_first ? Box{.low = place, .high = place} : model_.bounds, place);
        }
    }
};

core::Result<Model> load(Assets& assets, core::Result<detail::GltfFile> file) {
    if (!file) {
        return std::move(file).error();
    }
    return ModelLoader{*file, assets}.load();
}

} // namespace

core::Result<Model> load_model(Assets& assets, const std::filesystem::path& file) {
    return load(assets, detail::GltfFile::open(file));
}

core::Result<Model> load_model(Assets& assets, std::span<const std::byte> glb) {
    return load(assets, detail::GltfFile::parse(glb));
}

void remove_model(Assets& assets, const Model& model) {
    for (const MeshId mesh : model.meshes) {
        assets.remove(mesh);
    }
    for (const MaterialId material : model.materials) {
        assets.remove(material);
    }
    for (const TextureId texture : model.textures) {
        assets.remove(texture);
    }
}

void add_model(Frame& frame, const Model& model, const math::Transform& placement, std::uint64_t tag) {
    for (const Part& part : model.parts) {
        const Object object{
            .mesh = part.mesh, .material = part.material, .transform = placement * part.transform, .tag = tag};
        if (part.skin) {
            frame.add(object, model.skins[*part.skin].rest_pose);
        } else {
            frame.add(object);
        }
    }
}

} // namespace bytee::render::gltf
