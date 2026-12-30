#include "sky_light_pass.hpp"

#include "gpu_types.hpp"

namespace bytee::render::detail {

namespace {

struct PushConstants { // shaders/sky_light.comp
    std::uint64_t sky = 0;
    std::uint64_t result = 0;
};

} // namespace

core::Result<gpu::Buffer> create_sky_light_buffer(gpu::Device& device) {
    return device.create_buffer(
        {.size = k_sky_light_size, .usage = gpu::BufferUsage::Storage, .debug_name = "sky light"});
}

void SkyLightPass::setup(gpu::graph::PassBuilder& builder) {
    builder.write(output, gpu::ResourceState::ShaderWrite);
}

void SkyLightPass::execute(gpu::graph::PassContext& context) {
    context.commands().bind_pipeline(pipeline);
    context.commands().push_constants(PushConstants{.sky = sky, .result = sky_light});
    context.commands().dispatch(1);
}

} // namespace bytee::render::detail
