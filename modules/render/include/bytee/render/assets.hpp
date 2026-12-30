#pragma once

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/render/bounds.hpp>
#include <bytee/render/ids.hpp>
#include <bytee/render/mesh.hpp>

#include <cstdint>
#include <memory>
#include <optional>

namespace bytee::render {

namespace detail {
class AssetStore;
} // namespace detail

class Renderer;
struct RendererDesc;

struct AssetLimits {
    std::uint32_t meshes = 1u << 16;
};

// What lives longer than a frame, named by ids. Owned by a Renderer. Thread-safe: load on any thread while another
// draws.
//
// Adding fails with InvalidArgument (a description that makes no sense), LimitExceeded, OutOfMemory or DeviceLost.
// Removing is safe at any time: what frames on their way to the GPU still use is kept until they are done. Removing
// something twice does nothing.
class Assets {
private:
    std::unique_ptr<detail::AssetStore> store_;

public:
    ~Assets();
    Assets(Assets&&) noexcept;
    Assets& operator=(Assets&&) noexcept;
    Assets(const Assets&) = delete;
    Assets& operator=(const Assets&) = delete;

    [[nodiscard]] core::Result<MeshId> add_mesh(const MeshDesc& desc);
    void remove(MeshId mesh);
    [[nodiscard]] std::optional<Sphere> bounds(MeshId mesh) const; // none: there is no such mesh

private:
    friend core::Result<Renderer> create_renderer(gpu::Device& device, const RendererDesc& desc);

    Assets(gpu::Device& device, const AssetLimits& limits, std::uint32_t frames_in_flight);
    [[nodiscard]] detail::AssetStore& store() noexcept { return *store_; }
};

} // namespace bytee::render
