#pragma once

#include "cascades.hpp"
#include "draw_list.hpp"
#include "gpu_types.hpp"
#include "light_grid.hpp"
#include "light_shadows.hpp"
#include "material_table.hpp"
#include "upload_buffer.hpp"
#include "visible_scene.hpp"

#include <bytee/render/renderer.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace bytee::render::detail {

// Everything a camera, the sun or a light looks into: each view's picture and its shadow maps, and those of lights.
inline constexpr std::uint32_t k_max_volumes = k_max_views * (1 + k_cascade_count) + k_max_light_shadow_maps;

// Where the frame's data is, for the GPU.
struct FrameAddresses {
    std::uint64_t materials = 0;
    std::uint64_t instance_lists = 0;
    std::uint64_t cascades = 0;
    std::uint64_t light_shadows = 0;
    std::uint64_t lines = 0;
    std::uint64_t sky = 0;
    std::uint64_t sky_light = 0;
};

// What the CPU writes for the GPU, for one frame in flight. Functions return the device address of what they wrote.
class FrameBuffers {
private:
    struct VolumeBuffers {
        UploadBuffer visible;
        UploadBuffer view;
    };
    struct LightBuffers {
        UploadBuffer lights;
        UploadBuffer grid;
    };

    UploadBuffer instances_;
    UploadBuffer instance_lists_;
    UploadBuffer joints_;
    UploadBuffer lines_;
    UploadBuffer cascades_;
    UploadBuffer light_shadows_;
    std::vector<GpuLightShadow> gpu_light_shadows_; // what light_shadows_ is written from
    UploadBuffer sky_;
    UploadBuffer materials_;
    std::uint64_t materials_version_ = 0; // of what materials_ holds
    std::uint64_t materials_address_ = 0;
    std::array<VolumeBuffers, k_max_volumes> volumes_;
    std::array<LightBuffers, k_max_views> lights_;

public:
    // Materials rarely change: they are written again only then.
    [[nodiscard]] core::Result<std::uint64_t> write_materials(gpu::Device& device, const MaterialTable& materials);
    [[nodiscard]] core::Result<std::uint64_t> write_instances(gpu::Device& device, VisibleScene& scene);
    [[nodiscard]] core::Result<std::uint64_t> write_joints(gpu::Device& device, std::span<const GpuJoint> joints);
    [[nodiscard]] core::Result<std::uint64_t> write_lines(gpu::Device& device, std::span<const LineVertex> vertices);
    [[nodiscard]] core::Result<std::uint64_t> write_sky(gpu::Device& device, const GpuSky& sky);
    // Of all views of the frame.
    [[nodiscard]] core::Result<std::uint64_t> write_cascades(gpu::Device& device, std::span<const GpuCascade> cascades);
    [[nodiscard]] core::Result<std::uint64_t> write_light_shadows(gpu::Device& device,
                                                                  std::span<const LightShadowMap> maps);
    // Sets what `view` says about lights. Writes nothing if there are none.
    [[nodiscard]] core::Result<void> write_lights(gpu::Device& device, std::uint32_t picture, const LightGrid& lights,
                                                  GpuView& view);
    // `view`: complete but for what is visible, which is `objects`.
    [[nodiscard]] core::Result<std::uint64_t> write_view(gpu::Device& device, std::uint32_t volume, GpuView view,
                                                         const DrawList& objects);
};

} // namespace bytee::render::detail
