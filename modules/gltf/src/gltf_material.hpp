#pragma once

#include "gltf_file.hpp"

#include <bytee/render/assets.hpp>
#include <bytee/render/gltf/model.hpp>

#include <cgltf.h>
#include <map>
#include <utility>

namespace bytee::render::gltf::detail {

// Adds materials and the textures they use, each image once for every way it is read.
class MaterialLoader {
private:
    const GltfFile& file_;
    Assets& assets_;
    Model& model_; // gets what is added, at once
    std::map<std::pair<const cgltf_image*, TextureContent>, TextureId> textures_;
    std::map<const cgltf_material*, MaterialId> materials_;

public:
    MaterialLoader(const GltfFile& file, Assets& assets, Model& model) noexcept
        : file_(file)
        , assets_(assets)
        , model_(model) {}

    [[nodiscard]] core::Result<MaterialId> load(const cgltf_material* material); // nullptr: glTF's default

private:
    [[nodiscard]] core::Result<MaterialDesc> describe(const cgltf_material& material);
    [[nodiscard]] core::Result<TextureId> texture(const cgltf_texture_view& view, TextureContent content);
    void note_what_is_left_out(const cgltf_material& material);
};

} // namespace bytee::render::gltf::detail
