#pragma once

#include "ambient_occlusion.hpp"
#include "bloom.hpp"
#include "cascades.hpp"
#include "culling.hpp"
#include "fixed_resources.hpp"
#include "frame_buffers.hpp"
#include "light_grid.hpp"
#include "line_pass.hpp"
#include "picture_context.hpp"
#include "resolve_pass.hpp"
#include "scene_pass.hpp"
#include "shadow_pass.hpp"
#include "tone_map_pass.hpp"
#include "visible_scene.hpp"
#include "volumes.hpp"

#include <bytee/render/renderer.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace bytee::render::detail {

// One view of the frame, and the passes that draw it. The graph refers to the passes until it has executed.
class Picture {
private:
    View view_;
    core::Extent3D extent_;
    float aspect_ = 1.0f;
    CullVolume camera_volume_;
    std::uint32_t volume_ = 0; // among all volumes, and the picture's place among the pictures
    std::optional<std::array<Cascade, k_cascade_count>> cascades_; // none: the sun casts no shadows
    std::uint32_t first_cascade_volume_ = 0;
    std::uint32_t first_cascade_ = 0; // among all cascades
    LightGrid lights_;
    std::optional<gpu::graph::TextureRef> shadow_map_; // of the sun, once its passes are in the graph

    std::array<ShadowPass, k_cascade_count> shadow_passes_;
    ScenePass scene_pass_;
    ResolvePass resolve_pass_; // only for effects
    AmbientOcclusion ambient_occlusion_;
    Bloom bloom_;
    ToneMapPass tone_map_pass_;
    LinePass line_pass_;

public:
    void begin(const View& view, core::Extent3D extent, Volumes& volumes);
    // After every picture has begun.
    void add_cascades(const Frame& frame, std::uint32_t resolution, Volumes& volumes,
                      std::vector<GpuCascade>& cascades);

    [[nodiscard]] core::Result<void> add_passes(const PictureContext& context);
    [[nodiscard]] ViewReport report(const VisibleScene& scene) const;

private:
    [[nodiscard]] core::Result<void> add_shadow_passes(const PictureContext& context);
    [[nodiscard]] core::Result<void> add_scene_pass(const PictureContext& context);
    [[nodiscard]] bool has_effects() const noexcept {
        return !view_.effects.empty() || view_.camera.bloom > 0.0f || view_.camera.ambient_occlusion > 0.0f;
    }
    // The light that is left after the view's effects and bloom.
    [[nodiscard]] core::Result<gpu::graph::TextureRef> add_effects(const PictureContext& context);
    void add_tone_map_pass(const PictureContext& context, gpu::graph::TextureRef light);
    void add_line_pass(const PictureContext& context);
};

} // namespace bytee::render::detail
