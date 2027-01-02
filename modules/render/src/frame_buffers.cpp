#include "frame_buffers.hpp"

#include <bytee/render/detail/keep.hpp>

namespace bytee::render::detail {

core::Result<std::uint64_t> FrameBuffers::write_materials(gpu::Device& device, const MaterialTable& materials) {
    if (materials_version_ != materials.version()) {
        BYTEE_TRY(
            keep(materials_address_, materials_.write(device, "materials", std::span{materials.gpu_materials()})));
        materials_version_ = materials.version();
    }
    return materials_address_;
}

core::Result<std::uint64_t> FrameBuffers::write_instances(gpu::Device& device, VisibleScene& scene) {
    BYTEE_TRY(
        keep(scene.instance_lists()[k_frame_instances], instances_.write(device, "instances", scene.instances())));
    return instance_lists_.write(device, "instance lists", std::span<const std::uint64_t>{scene.instance_lists()});
}

core::Result<std::uint64_t> FrameBuffers::write_joints(gpu::Device& device, std::span<const GpuJoint> joints) {
    return joints_.write(device, "joints", joints);
}

core::Result<std::uint64_t> FrameBuffers::write_lines(gpu::Device& device, std::span<const LineVertex> vertices) {
    return lines_.write(device, "lines", vertices);
}

core::Result<std::uint64_t> FrameBuffers::write_sky(gpu::Device& device, const GpuSky& sky) {
    return sky_.write(device, "sky", std::span{&sky, 1});
}

core::Result<std::uint64_t> FrameBuffers::write_cascades(gpu::Device& device, std::span<const GpuCascade> cascades) {
    return cascades_.write(device, "cascades", cascades);
}

core::Result<std::uint64_t> FrameBuffers::write_light_shadows(gpu::Device& device,
                                                              std::span<const LightShadowMap> maps) {
    gpu_light_shadows_.clear();
    for (const LightShadowMap& map : maps) {
        gpu_light_shadows_.push_back({.world_to_shadow = map.world_to_shadow, .texel_size = map.texel_size});
    }
    return light_shadows_.write(device, "light shadows", std::span<const GpuLightShadow>{gpu_light_shadows_});
}

core::Result<void> FrameBuffers::write_lights(gpu::Device& device, std::uint32_t picture, const LightGrid& lights,
                                              GpuView& view) {
    view.light_count = static_cast<std::uint32_t>(lights.lights().size());
    if (view.light_count > 0) {
        BYTEE_TRY(keep(view.lights, lights_[picture].lights.write(device, "lights", lights.lights())));
        BYTEE_TRY(
            keep(view.light_grid, lights_[picture].grid.write(device, "light grid", std::span{&lights.grid(), 1})));
    }
    return {};
}

core::Result<std::uint64_t> FrameBuffers::write_view(gpu::Device& device, std::uint32_t volume, GpuView view,
                                                     const DrawList& objects) {
    VolumeBuffers& buffers = volumes_[volume];
    BYTEE_TRY(keep(view.visible, buffers.visible.write(device, "visible instances", objects.visible_instances())));
    return buffers.view.write(device, "view", std::span<const GpuView>{&view, 1});
}

} // namespace bytee::render::detail
