// The time of a frame with many objects:
//   fill     the caller puts its objects into the Frame
//   draw     Renderer::draw(): look up, cull, sort, write what the GPU reads
//   record   the render graph turns the passes into commands
//   gpu      the GPU draws them, 1920 x 1080 with 4 samples per pixel (0: it has no clock)
// Build with the release preset for meaningful numbers. The median of many frames is printed.
//
//   bytee_render_benchmarks [--quick | --threads N]
//
// --quick: few objects and frames, for automated runs (ctest). --threads: draw() uses N threads, the
// calling one included (1 unless given).

#include "scenes.hpp"
#include "threads/thread_pool.hpp"

#include <bytee/core/log.hpp>
#include <bytee/gpu/instance_factory.hpp>
#include <bytee/render/renderer.hpp>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace benchmarks = bytee::benchmarks;
namespace core = bytee::core;
namespace gpu = bytee::gpu;
namespace render = bytee::render;

namespace {

constexpr gpu::Format k_format = gpu::Format::RGBA8Srgb;

struct FrameTimes { // microseconds
    double fill = 0.0;
    double draw = 0.0;
    double record = 0.0;
    double gpu = 0.0;
};

template <std::invocable Function_>
double microseconds_of(Function_&& function) {
    const auto start = std::chrono::steady_clock::now();
    std::forward<Function_>(function)();
    return std::chrono::duration<double, std::micro>{std::chrono::steady_clock::now() - start}.count();
}

double median(std::vector<FrameTimes> times, double FrameTimes::* part) {
    std::ranges::nth_element(times, times.begin() + static_cast<std::ptrdiff_t>(times.size() / 2), {}, part);
    return times[times.size() / 2].*part;
}

core::Result<FrameTimes> time_frame(gpu::Device& device, render::Renderer& renderer, gpu::graph::RenderGraph& graph,
                                    render::Frame& frame, const benchmarks::Field& field, gpu::TextureHandle target,
                                    const render::ParallelFor& parallel_for) {
    FrameTimes times;
    times.fill = microseconds_of([&] {
        frame.clear();
        frame.sun = render::Sun{};
        if (field.group) {
            frame.add(*field.group);
        }
        for (const render::PointLight& light : field.lights) {
            frame.add_light(light);
        }
        for (const render::Object& object : field.objects) {
            frame.add(object);
        }
    });
    graph.reset();
    for (const gpu::graph::PassTime& pass : graph.pass_times()) { // of the frame before
        times.gpu += pass.milliseconds * 1000.0;
    }
    const gpu::graph::TextureRef target_ref = graph.import_texture(
        "target", target, {.before = gpu::ResourceState::Undefined, .after = gpu::ResourceState::ColorAttachment});
    core::Result<void> drawn;
    times.draw = microseconds_of(
        [&] { drawn = renderer.draw(graph, frame, {.camera = field.camera, .target = target_ref}, parallel_for); });
    BYTEE_TRY(std::move(drawn));
    core::Result<gpu::CommandList> commands = gpu::CommandList{};
    times.record = microseconds_of([&] { commands = graph.record(); });
    if (!commands) {
        return std::move(commands).error();
    }
    BYTEE_TRY(device.submit(std::move(*commands)));
    BYTEE_TRY(device.wait_idle()); // so it is not in the CPU's way
    return times;
}

core::Result<void> run(gpu::Device& device, const benchmarks::FieldDesc& desc, int frames,
                       const render::ParallelFor& parallel_for) {
    core::Result<render::Renderer> renderer = render::create_renderer(device, {.target_format = k_format});
    if (!renderer) {
        return std::move(renderer).error();
    }
    core::Result<benchmarks::Field> field = benchmarks::make_field(renderer->assets(), desc);
    if (!field) {
        return std::move(field).error();
    }
    core::Result<gpu::Texture> target = device.create_texture({.extent = {.width = 1920, .height = 1080},
                                                               .format = k_format,
                                                               .usage = gpu::TextureUsage::ColorAttachment,
                                                               .debug_name = "target"});
    if (!target) {
        return std::move(target).error();
    }
    gpu::graph::RenderGraph graph{device};
    graph.set_timing(true);
    render::Frame frame;
    std::vector<FrameTimes> times;
    for (int i = 0; i < frames; ++i) {
        core::Result<FrameTimes> time = time_frame(device, *renderer, graph, frame, *field, *target, parallel_for);
        if (!time) {
            return std::move(time).error();
        }
        times.push_back(*time);
    }
    std::printf("%8u %-7s objects, %4u meshes, %4u lights, %u lamps, occlusion %.0f: fill %6.1f us, draw %7.1f us, "
                "record %6.1f us, "
                "gpu %7.1f us\n",
                desc.objects, desc.is_static ? "static" : "moving", desc.meshes, desc.lights, desc.lamps,
                static_cast<double>(desc.ambient_occlusion), median(times, &FrameTimes::fill),
                median(times, &FrameTimes::draw), median(times, &FrameTimes::record), median(times, &FrameTimes::gpu));
    return {};
}

// How many threads draw() uses, the calling one included. None: not a number above 0.
std::optional<std::uint32_t> parse_thread_count(int argc, char** argv) {
    if (argc < 2 || std::string_view{argv[1]} != "--threads") {
        return 1;
    }
    const std::string_view text{argc > 2 ? argv[2] : ""};
    std::uint32_t count = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), count);
    if (error != std::errc{} || end != text.data() + text.size() || count == 0) {
        return std::nullopt;
    }
    return count;
}

} // namespace

int main(int argc, char** argv) {
    const bool quick = argc > 1 && std::string_view{argv[1]} == "--quick";
    core::ConsoleLogSink sink;
    core::Logger logger{sink, core::LogLevel::Warning};
    const std::optional<std::uint32_t> thread_count = parse_thread_count(argc, argv);
    if (!thread_count) {
        logger.error("--threads needs a number above 0");
        return 1;
    }
    render::tests::ThreadPool others{*thread_count - 1};
    const render::ParallelFor parallel_for = *thread_count > 1 ? render::ParallelFor{others} : render::ParallelFor{};
    const gpu::InstanceFactory factory{logger};
    core::Result<gpu::Instance> instance = factory.create_instance({.app_name = "bytee_render_benchmarks"});
    if (!instance) {
        logger.error("{}", instance.error().message());
        return 1;
    }
    core::Result<gpu::Device> device = instance->create_device({});
    if (!device) {
        logger.error("{}", device.error().message());
        return 1;
    }
    const std::vector<benchmarks::FieldDesc> fields =
        quick ? std::vector<benchmarks::FieldDesc>{{.objects = 1'000, .meshes = 10},
                                                   {.objects = 1'000, .meshes = 10, .is_static = true}}
              : std::vector<benchmarks::FieldDesc>{{.objects = 10'000, .meshes = 100},
                                                   {.objects = 100'000, .meshes = 100},
                                                   {.objects = 100'000, .meshes = 5'000},
                                                   {.objects = 100'000, .meshes = 100, .lights = 10'000},
                                                   {.objects = 100'000, .meshes = 100, .lamps = 4},
                                                   {.objects = 100'000, .meshes = 100, .ambient_occlusion = 1.0f},
                                                   {.objects = 100'000, .meshes = 100, .is_static = true},
                                                   {.objects = 1'000'000, .meshes = 100, .is_static = true}};
    for (const benchmarks::FieldDesc& desc : fields) {
        if (const core::Result<void> result = run(*device, desc, quick ? 3 : 100, parallel_for); !result) {
            logger.error("{}", result.error().message());
            return 1;
        }
    }
    return 0;
}
