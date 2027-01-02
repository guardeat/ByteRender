#pragma once

#include <bytee/core/result.hpp>
#include <bytee/core/types.hpp>
#include <bytee/gpu/format.hpp>
#include <bytee/gpu/graph/render_graph.hpp>
#include <bytee/render/camera.hpp>

#include <concepts>
#include <memory>
#include <type_traits>

namespace bytee::render {

// Of SceneImage::light: what an effect's pipeline draws into, unless it has reasons for another.
inline constexpr gpu::Format k_light_format = gpu::Format::RGBA16Float;
inline constexpr gpu::Format k_distance_format = gpu::Format::R32Float; // of SceneImage::distance
inline constexpr float k_nothing_distance = 1e10f;                      // what it is where nothing is

// The scene as it was drawn, before exposure and tone mapping. Both textures have one sample per pixel.
struct SceneImage {
    gpu::graph::TextureRef light; // linear colors without an upper end; alpha means nothing
    // How far what is seen is along the line of sight, in world units. Transparent objects do not count. camera_rays()
    // leads from it to places in the world.
    gpu::graph::TextureRef distance;
    core::Extent2D extent;
    Camera camera;
};

// `effect.add_passes(graph, scene)` adds passes that read the scene and returns the texture with the light it has
// become: as large, with one sample per pixel. The passes live in the effect until the graph has executed, so each
// view needs effects of its own.
template <class Effect_>
concept SceneEffect = requires(Effect_& effect, gpu::graph::RenderGraph& graph, const SceneImage& scene) {
    { effect.add_passes(graph, scene) } -> std::convertible_to<core::Result<gpu::graph::TextureRef>>;
};

// Refers to an effect of the caller's: anything that is a SceneEffect and outlives the graph's execution.
class Effect {
private:
    using AddPasses = core::Result<gpu::graph::TextureRef> (*)(void* effect, gpu::graph::RenderGraph& graph,
                                                               const SceneImage& scene);

    void* effect_;
    AddPasses add_passes_;

public:
    template <SceneEffect Effect_>
        requires(!std::same_as<std::remove_const_t<Effect_>, Effect> && !std::is_const_v<Effect_>)
    Effect(Effect_& effect) noexcept // NOLINT: on purpose, to be passed as they are
        : effect_(std::addressof(effect))
        , add_passes_([](void* target, gpu::graph::RenderGraph& graph, const SceneImage& scene) {
            return core::Result<gpu::graph::TextureRef>{static_cast<Effect_*>(target)->add_passes(graph, scene)};
        }) {}

    [[nodiscard]] core::Result<gpu::graph::TextureRef> add_passes(gpu::graph::RenderGraph& graph,
                                                                  const SceneImage& scene) const {
        return add_passes_(effect_, graph, scene);
    }
};

} // namespace bytee::render
