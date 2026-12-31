#include "frame_buffers.hpp"

#include "keep.hpp"

namespace bytee::render::detail {

core::Result<std::uint64_t> FrameBuffers::write_materials(gpu::Device& device, const MaterialTable& materials) {
    if (materials_version_ != materials.version()) {
        core::Result<std::uint64_t> address =
            materials_.write(device, "materials", std::span{materials.gpu_materials()});
        if (!address) {
            return address;
        }
        materials_address_ = *address;
        materials_version_ = materials.version();
    }
    return materials_address_;
}

core::Result<std::uint64_t> FrameBuffers::write_instances(gpu::Device& device, VisibleScene& scene) {
    core::Result<std::uint64_t> instances = instances_.write(device, "instances", scene.instances());
    if (!instances) {
        return instances;
    }
    scene.instance_lists()[k_frame_instances] = *instances;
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
    core::Result<std::uint64_t> visible =
        buffers.visible.write(device, "visible instances", objects.visible_instances());
    if (!visible) {
        return visible;
    }
    view.visible = *visible;
    return buffers.view.write(device, "view", std::span<const GpuView>{&view, 1});
}

} // namespace bytee::render::detail
