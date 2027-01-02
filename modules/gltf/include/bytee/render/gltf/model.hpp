#pragma once

#include <bytee/core/result.hpp>
#include <bytee/math/mat.hpp>
#include <bytee/math/transform.hpp>
#include <bytee/render/assets.hpp>
#include <bytee/render/bounds.hpp>
#include <bytee/render/frame.hpp>
#include <bytee/render/ids.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace bytee::render::gltf {

// What poses the parts that use it. Frame::add() wants a matrix for each joint, in this order: where the joint is in
// the model * its inverse_bind.
struct Skin {
    struct Joint {
        std::string name;
        math::Mat4 inverse_bind;
    };
    std::vector<Joint> joints;
    std::vector<math::Mat4> rest_pose; // such matrices for the pose of the file
};

// One mesh at its place in the model.
struct Part {
    MeshId mesh;
    MaterialId material;
    math::Transform transform;
    std::optional<std::uint32_t> skin; // among Model::skins; such a part can be posed
};

// What a glTF file became. The ids belong to whoever has the model: remove_model() gives them back.
struct Model {
    std::vector<Part> parts;
    std::vector<Skin> skins;
    Box bounds; // around all parts in their rest pose; no size if there are none
    std::vector<MeshId> meshes;
    std::vector<TextureId> textures;
    std::vector<MaterialId> materials;
    // What the file has and the renderer does not, each once ("a second set of texture coordinates", ...).
    std::vector<std::string> left_out;
};

// Loads the default scene of a .gltf or .glb file: meshes, skins, materials, and textures (PNG and JPEG). Either
// everything is added or, on failure, nothing. Thread-safe, as Assets is. Fails with IoError (a file cannot be read),
// InvalidArgument (it is broken), NotSupported (it demands an extension we do not have, or stores a mesh in a way we do
// not read), or like Assets.
[[nodiscard]] core::Result<Model> load_model(Assets& assets, const std::filesystem::path& file);
// A .glb file in memory. It cannot refer to other files.
[[nodiscard]] core::Result<Model> load_model(Assets& assets, std::span<const std::byte> glb);

void remove_model(Assets& assets, const Model& model);

// Every part, placed as a whole; skinned parts in their rest pose. The scale is best the same along all
// axes (see math::Transform).
void add_model(Frame& frame, const Model& model, const math::Transform& placement = {}, std::uint64_t tag = 0);

} // namespace bytee::render::gltf
