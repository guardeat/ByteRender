#include "asset_store.hpp"

#include <bytee/render/assets.hpp>

namespace bytee::render {

Assets::Assets(gpu::Device& device, const AssetLimits& limits, std::uint32_t frames_in_flight)
    : store_(std::make_unique<detail::AssetStore>(device, limits, frames_in_flight)) {}

Assets::~Assets() = default;
Assets::Assets(Assets&&) noexcept = default;
Assets& Assets::operator=(Assets&&) noexcept = default;

core::Result<MeshId> Assets::add_mesh(const MeshDesc& desc) {
    return store_->add_mesh(desc);
}

void Assets::remove(MeshId mesh) {
    store_->remove(mesh);
}

std::optional<Sphere> Assets::bounds(MeshId mesh) const {
    return store_->bounds(mesh);
}

} // namespace bytee::render
