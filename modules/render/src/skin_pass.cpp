#include "skin_pass.hpp"

#include <bytee/gpu/pipeline.hpp>

namespace bytee::render::detail {

namespace {

constexpr std::uint32_t k_group_size = 64; // shaders/skin.comp

struct PushConstants { // shaders/skin.comp
    std::uint64_t positions = 0;
    std::uint64_t attributes = 0;
    std::uint64_t skin = 0;
    std::uint64_t joints = 0;
    std::uint64_t output_positions = 0;
    std::uint64_t output_attributes = 0;
    std::uint32_t vertex_count = 0;
    std::uint32_t first_joint = 0;
    std::uint32_t first_output = 0;
    std::uint32_t padding = 0;
};

} // namespace

void SkinPass::setup(gpu::graph::PassBuilder& builder) {
    builder.write(output, gpu::ResourceState::ShaderWrite);
}

void SkinPass::execute(gpu::graph::PassContext& context) {
    gpu::CommandList& commands = context.commands();
    commands.bind_pipeline(pipeline);
    for (const SkinJob& job : jobs) { // they write to different places: no barriers in between
        commands.push_constants(PushConstants{.positions = job.positions,
                                              .attributes = job.attributes,
                                              .skin = job.skin,
                                              .joints = joints,
                                              .output_positions = output_positions,
                                              .output_attributes = output_attributes,
                                              .vertex_count = job.vertex_count,
                                              .first_joint = job.first_joint,
                                              .first_output = job.first_output});
        commands.dispatch(gpu::dispatch_group_count(job.vertex_count, k_group_size));
    }
}

} // namespace bytee::render::detail
