#include "asset_store.hpp"

#include <bytee/render/assets.hpp>

#include <utility>

namespace bytee::render {

Assets::Assets(std::unique_ptr<detail::AssetStore> store) noexcept
    : store_(std::move(store)) {}

Assets::~Assets() = default;
Assets::Assets(Assets&&) noexcept = default;
Assets& Assets::operator=(Assets&&) noexcept = default;

core::Result<MeshId> Assets::add_mesh(const MeshDesc& desc) {
    return store_->add_mesh(desc);
}

core::Result<TextureId> Assets::add_texture(const TextureDesc& desc) {
    return store_->add_texture(desc);
}

core::Result<MeshId> Assets::reserve_mesh() {
    return store_->reserve_mesh();
}

core::Result<TextureId> Assets::reserve_texture() {
    return store_->reserve_texture();
}

core::Result<void> Assets::fill(MeshId mesh, const MeshDesc& desc) {
    return store_->fill(mesh, desc);
}

core::Result<void> Assets::fill(TextureId texture, const TextureDesc& desc) {
    return store_->fill(texture, desc);
}

core::Result<SkyTextureId> Assets::add_sky_texture(const SkyTextureDesc& desc) {
    return store_->add_sky_texture(desc);
}

core::Result<MaterialId> Assets::add_material(const MaterialDesc& desc) {
    return store_->add_material(desc);
}

core::Result<void> Assets::set_material(MaterialId material, const MaterialDesc& desc) {
    return store_->set_material(material, desc);
}

core::Result<StaticGroupId> Assets::add_static_group(std::span<const Object> objects) {
    return store_->add_static_group(objects);
}

void Assets::remove(MeshId mesh) {
    store_->remove(mesh);
}

void Assets::remove(TextureId texture) {
    store_->remove(texture);
}

void Assets::remove(SkyTextureId texture) {
    store_->remove(texture);
}

void Assets::remove(MaterialId material) {
    store_->remove(material);
}

void Assets::remove(StaticGroupId group) {
    store_->remove(group);
}

std::optional<Sphere> Assets::bounds(MeshId mesh) const {
    return store_->bounds(mesh);
}

} // namespace bytee::render
