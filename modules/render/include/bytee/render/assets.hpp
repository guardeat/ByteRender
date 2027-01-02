#pragma once

#include <bytee/core/result.hpp>
#include <bytee/core/types.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/render/bounds.hpp>
#include <bytee/render/ids.hpp>
#include <bytee/render/material.hpp>
#include <bytee/render/mesh.hpp>
#include <bytee/render/object.hpp>
#include <bytee/render/sky.hpp>
#include <bytee/render/texture.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>

namespace bytee::render {

namespace detail {
class AssetStore;
} // namespace detail

class Renderer;
struct RendererDesc;
struct Camera;
struct Capture;
struct CaptureView;
class Frame;
enum class Visibility : std::uint8_t;

// How many there can be at once; adding more fails with LimitExceeded. Room is only taken for what there is.
struct AssetLimits {
    std::uint32_t meshes = 1u << 16; // at most 1 << 22
    std::uint32_t textures = 1u << 14;
    std::uint32_t sky_textures = 1u << 8;
    std::uint32_t materials = 1u << 16;
    std::uint32_t static_groups = 1u << 12;
};

inline constexpr std::uint32_t k_max_group_objects = 1u << 20; // of one static group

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
    Assets(const Assets&) = delete;
    Assets& operator=(const Assets&) = delete;

    [[nodiscard]] core::Result<MeshId> add_mesh(const MeshDesc& desc);
    [[nodiscard]] core::Result<TextureId> add_texture(const TextureDesc& desc);
    [[nodiscard]] core::Result<SkyTextureId> add_sky_texture(const SkyTextureDesc& desc);
    [[nodiscard]] core::Result<MaterialId> add_material(const MaterialDesc& desc);

    // Ids to use at once for what is loaded later, on any thread: fill() them, once each. Until then objects without
    // their mesh are not drawn, and materials do without the texture. Neither is a problem in the report. A static
    // group needs its meshes when it is added.
    [[nodiscard]] core::Result<MeshId> reserve_mesh();
    [[nodiscard]] core::Result<TextureId> reserve_texture();
    // Fails as add_...() does; the id then stays reserved. Of something removed in the meantime, nothing is kept.
    [[nodiscard]] core::Result<void> fill(MeshId mesh, const MeshDesc& desc);
    [[nodiscard]] core::Result<void> fill(TextureId texture, const TextureDesc& desc);

    // Changes a material wherever it is used, from the next draw on. Fails with InvalidArgument (a description that
    // makes no sense). Of a removed material, nothing is changed.
    [[nodiscard]] core::Result<void> set_material(MaterialId material, const MaterialDesc& desc);

    // Objects that never move, at most k_max_group_objects: kept on the GPU, and shown by naming the group in the
    // frame. What is out of view is skipped many at a time. Changing one means adding a new group. Meshes and materials
    // must exist. Removed later, a mesh is a problem in the report; a material is not.
    [[nodiscard]] core::Result<StaticGroupId> add_static_group(std::span<const Object> objects);

    void remove(MeshId mesh);
    void remove(TextureId texture);    // materials that use it do without
    void remove(SkyTextureId texture); // skies that use it are computed
    void remove(MaterialId material);  // objects that use it are plain grey
    void remove(StaticGroupId group);

    [[nodiscard]] std::optional<Sphere> bounds(MeshId mesh) const; // none: no such mesh, or not yet

private:
    friend class Renderer; // the only one that moves it
    friend core::Result<Renderer> create_renderer(gpu::Device& device, const RendererDesc& desc);
    friend Visibility explain(const Assets& assets, const Frame& frame, const Camera& camera,
                              core::Extent2D picture_size, std::uint64_t tag);

    friend core::Result<void> save_capture(const std::filesystem::path& file, const Assets& assets, const Frame& frame,
                                           std::span<const CaptureView> views);
    friend core::Result<Capture> load_capture(Assets& assets, const std::filesystem::path& file);

    Assets(Assets&&) noexcept;
    Assets& operator=(Assets&&) noexcept;
    explicit Assets(std::unique_ptr<detail::AssetStore> store) noexcept;
};

} // namespace bytee::render
