#pragma once

#include "cascades.hpp"
#include "draw_list.hpp"
#include "gpu_types.hpp"
#include "material_table.hpp"
#include "upload_buffer.hpp"
#include "visible_scene.hpp"

#include <bytee/render/renderer.hpp>

#include <array>
#include <cstdint>
#include <span>

namespace bytee::render::detail {

// Everything a camera or the sun looks into: each view's picture and its shadow maps.
inline constexpr std::uint32_t k_max_volumes = k_max_views * (1 + k_cascade_count);

// What the CPU writes for the GPU, for one frame in flight. Functions return the device address of what they wrote.
class FrameBuffers {
private:
    struct VolumeBuffers {
        UploadBuffer visible;
        UploadBuffer view;
    };

    UploadBuffer instances_;
    UploadBuffer instance_lists_;
    UploadBuffer joints_;
    UploadBuffer lines_;
    UploadBuffer cascades_;
    UploadBuffer materials_;
    std::uint64_t materials_version_ = 0; // of what materials_ holds
    std::uint64_t materials_address_ = 0;
    std::array<VolumeBuffers, k_max_volumes> volumes_;

public:
    // Materials rarely change: they are written again only then.
    [[nodiscard]] core::Result<std::uint64_t> write_materials(gpu::Device& device, const MaterialTable& materials);
    [[nodiscard]] core::Result<std::uint64_t> write_instances(gpu::Device& device, VisibleScene& scene);
    [[nodiscard]] core::Result<std::uint64_t> write_joints(gpu::Device& device, std::span<const GpuJoint> joints);
    [[nodiscard]] core::Result<std::uint64_t> write_lines(gpu::Device& device, std::span<const LineVertex> vertices);
    // Of all views of the frame.
    [[nodiscard]] core::Result<std::uint64_t> write_cascades(gpu::Device& device, std::span<const GpuCascade> cascades);
    // `view`: complete but for what is visible, which is `objects`.
    [[nodiscard]] core::Result<std::uint64_t> write_view(gpu::Device& device, std::uint32_t volume, GpuView view,
                                                         const DrawList& objects);
};

} // namespace bytee::render::detail
