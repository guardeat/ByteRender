#include "gltf_material.hpp"

#include "gltf_image.hpp"
#include "left_out.hpp"

#include <bytee/render/detail/keep.hpp>

#include <string_view>

namespace bytee::render::gltf::detail {

using render::detail::keep;

namespace {

constexpr float k_ior = 1.5f; // of every material here, and the default of glTF

math::Vec3 to_vec3(const cgltf_float (&values)[4]) noexcept {
    return {values[0], values[1], values[2]};
}

AlphaMode to_alpha_mode(cgltf_alpha_mode mode) noexcept {
    switch (mode) {
    case cgltf_alpha_mode_mask: return AlphaMode::Masked;
    case cgltf_alpha_mode_blend: return AlphaMode::Transparent;
    default: return AlphaMode::Opaque;
    }
}

// Only masks have a cutoff; files may give one to any material. Above 1, it hides even what is opaque: nothing of the
// material is ever seen, which MaterialDesc says with an opacity of 0.
void set_alpha(MaterialDesc& desc, const cgltf_material& material) noexcept {
    desc.alpha_mode = to_alpha_mode(material.alpha_mode);
    desc.opacity = material.pbr_metallic_roughness.base_color_factor[3];
    if (desc.alpha_mode != AlphaMode::Masked) {
        return;
    }
    if (material.alpha_cutoff > 1.0f) {
        desc.alpha_mode = AlphaMode::Transparent;
        desc.opacity = 0.0f;
    } else {
        desc.alpha_cutoff = material.alpha_cutoff;
    }
}

// Without a sampler, a texture repeats.
bool repeats(const cgltf_sampler* sampler) noexcept {
    return sampler == nullptr ||
           (sampler->wrap_s == cgltf_wrap_mode_repeat && sampler->wrap_t == cgltf_wrap_mode_repeat);
}

std::string_view name_of(const char* name) noexcept {
    return name != nullptr ? name : "glTF";
}

} // namespace

core::Result<MaterialId> MaterialLoader::load(const cgltf_material* material) {
    if (const auto known = materials_.find(material); known != materials_.end()) {
        return known->second;
    }
    MaterialDesc desc{.metallic = 1.0f, .roughness = 1.0f}; // glTF's default
    if (material != nullptr) {
        BYTEE_TRY(keep(desc, describe(*material)));
        note_what_is_left_out(*material);
    }
    core::Result<MaterialId> id = assets_.add_material(desc);
    if (id) {
        model_.materials.push_back(*id);
        materials_.emplace(material, *id);
    }
    return id;
}

core::Result<MaterialDesc> MaterialLoader::describe(const cgltf_material& material) {
    const cgltf_pbr_metallic_roughness& surface = material.pbr_metallic_roughness;
    const float strength = material.has_emissive_strength ? material.emissive_strength.emissive_strength : 1.0f;
    MaterialDesc desc{
        .base_color = to_vec3(surface.base_color_factor),
        .metallic = surface.metallic_factor,
        .roughness = surface.roughness_factor,
        .emissive = math::Vec3{material.emissive_factor[0], material.emissive_factor[1], material.emissive_factor[2]} *
                    strength,
        .two_sided = material.double_sided != 0,
        .debug_name = name_of(material.name)};
    set_alpha(desc, material);
    BYTEE_TRY(keep(desc.base_color_texture, texture(surface.base_color_texture, TextureContent::Color)));
    if (material.unlit) { // its color as it is: light it gives off
        desc.emissive = desc.base_color;
        desc.emissive_texture = desc.base_color_texture;
        desc.base_color = {};
        desc.metallic = 1.0f; // black metal reflects nothing
        desc.roughness = 1.0f;
        return desc;
    }
    BYTEE_TRY(keep(desc.metallic_roughness_texture, texture(surface.metallic_roughness_texture, TextureContent::Data)));
    BYTEE_TRY(keep(desc.normal_texture, texture(material.normal_texture, TextureContent::Data)));
    BYTEE_TRY(keep(desc.emissive_texture, texture(material.emissive_texture, TextureContent::Color)));
    if (desc.normal_texture.is_valid()) {
        desc.normal_strength = material.normal_texture.scale;
    }
    return desc;
}

core::Result<TextureId> MaterialLoader::texture(const cgltf_texture_view& view, TextureContent content) {
    if (view.texture == nullptr) {
        return TextureId{};
    }
    if (view.texcoord != 0) {
        leave_out(model_.left_out, "textures that use a second set of texture coordinates");
        return TextureId{};
    }
    if (view.has_transform) {
        leave_out(model_.left_out, "moved or scaled textures (KHR_texture_transform)");
    }
    if (!repeats(view.texture->sampler)) {
        leave_out(model_.left_out, "textures that do not repeat");
    }
    const cgltf_image* image = view.texture->image;
    if (image == nullptr) {
        leave_out(model_.left_out, "textures that are neither PNG nor JPEG");
        return TextureId{};
    }
    if (const auto known = textures_.find({image, content}); known != textures_.end()) {
        return known->second;
    }
    std::vector<std::byte> bytes;
    BYTEE_TRY(keep(bytes, file_.image_bytes(*image)));
    Image pixels;
    BYTEE_TRY(keep(pixels, decode_image(bytes)));
    core::Result<TextureId> id = assets_.add_texture({.width = pixels.width,
                                                      .height = pixels.height,
                                                      .pixels = pixels.pixels,
                                                      .content = content,
                                                      .debug_name = name_of(image->name)});
    if (id) {
        model_.textures.push_back(*id);
        textures_.emplace(std::pair{image, content}, *id);
    }
    return id;
}

void MaterialLoader::note_what_is_left_out(const cgltf_material& material) {
    if (material.has_pbr_specular_glossiness && !material.has_pbr_metallic_roughness) {
        leave_out(model_.left_out, "specular-glossiness materials");
    }
    if (material.occlusion_texture.texture != nullptr && !material.unlit) {
        leave_out(model_.left_out, "ambient occlusion textures");
    }
    if (material.has_transmission || material.has_volume) {
        leave_out(model_.left_out, "light through glass (KHR_materials_transmission)");
    }
    if (!material.unlit && (material.has_specular || (material.has_ior && material.ior.ior != k_ior))) {
        leave_out(model_.left_out, "how much is mirrored (KHR_materials_specular, KHR_materials_ior)");
    }
    if (material.has_clearcoat || material.has_sheen || material.has_iridescence || material.has_anisotropy) {
        leave_out(model_.left_out, "clear coat, sheen, iridescence or anisotropy");
    }
}

} // namespace bytee::render::gltf::detail
