#include "sample.hpp"

#include "options.hpp"
#include "sample_device.hpp"
#include "sample_window.hpp"
#include "screenshot.hpp"

#include <bytee/platform/bytee_platform.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace bytee::samples {

namespace {

constexpr std::uint32_t k_frames_in_flight = 2;

struct Options {
    std::optional<std::uint64_t> frames;
    std::optional<std::string_view> screenshot;
    float time = 0.0f;
};

core::Result<Options> parse_options(int argc, char** argv) {
    const core::Result<std::optional<std::uint64_t>> frames = find_number<std::uint64_t>(argc, argv, "--frames");
    if (!frames) {
        return frames.error();
    }
    const core::Result<std::optional<float>> time = find_number<float>(argc, argv, "--time");
    if (!time) {
        return time.error();
    }
    return Options{
        .frames = *frames, .screenshot = find_option(argc, argv, "--screenshot"), .time = time->value_or(0.0f)};
}

core::Result<render::Renderer> create_renderer(gpu::Device& device, gpu::Format format, const Scene& scene) {
    return render::create_renderer(
        device, {.target_format = format, .frames_in_flight = k_frames_in_flight, .surfaces = scene.surfaces()});
}

// `renderer` stays where it is from now on: scenes may remember its assets.
core::Result<void> load(Scene& scene, gpu::Device& device, render::Renderer& renderer) {
    BYTEE_TRY(scene.create(device));
    return scene.load(renderer.assets());
}

core::Result<void> take_screenshot(gpu::Device& device, Scene& scene, const Options& options) {
    core::Result<render::Renderer> renderer = create_renderer(device, k_screenshot_format, scene);
    if (!renderer) {
        return std::move(renderer).error();
    }
    BYTEE_TRY(load(scene, device, *renderer));
    render::Frame frame;
    const render::Camera camera = scene.update(options.time, {}, frame);
    return write_screenshot(device, *renderer, frame, camera, scene.effects(), std::string{*options.screenshot});
}

// Draws into an acquired image of the swapchain and shows it.
core::Result<void> present(gpu::Device& device, gpu::Swapchain& swapchain, gpu::graph::RenderGraph& graph,
                           render::Renderer& renderer, const render::Frame& frame, const render::Camera& camera,
                           std::span<const render::Effect> effects, gpu::TextureHandle image) {
    graph.reset();
    const gpu::graph::TextureRef target = graph.import_texture(
        "window", image, {.before = gpu::ResourceState::Undefined, .after = gpu::ResourceState::Present});
    BYTEE_TRY(renderer.draw(graph, frame, {.camera = camera, .target = target, .effects = effects}));
    core::Result<gpu::CommandList> commands = graph.record();
    if (!commands) {
        return std::move(commands).error();
    }
    BYTEE_TRY(device.present(swapchain, std::move(*commands)));
    return {};
}

// Brings `input` up to date. A minimized window shows nothing: it sleeps until something happens.
void handle_events(SampleWindow& shown, bool minimized, platform::Input& input) {
    if (minimized) {
        shown.system.wait();
    } else {
        shown.system.poll();
    }
    input.begin_frame();
    for (const platform::Event& event : shown.system.events()) {
        input.apply(event);
    }
    if (input.keyboard.pressed(platform::Key::Escape)) {
        shown.window.request_close();
    }
}

core::Result<void> run_in_window(gpu::Device& device, std::string_view title, Scene& scene, const Options& options,
                                 core::Logger& logger) {
    core::Result<SampleWindow> shown = create_sample_window(device, title, k_frames_in_flight);
    if (!shown) {
        return std::move(shown).error();
    }
    gpu::Swapchain& swapchain = shown->swapchain;
    core::Result<render::Renderer> renderer = create_renderer(device, swapchain.format(), scene);
    if (!renderer) {
        return std::move(renderer).error();
    }
    BYTEE_TRY(load(scene, device, *renderer));

    // Automated runs leave the mouse to whoever is working meanwhile.
    shown->window.set_cursor_captured(scene.captures_mouse() && !options.frames);

    gpu::graph::RenderGraph graph{device};
    platform::Input input;
    platform::FrameClock clock;
    render::Frame frame;
    std::uint64_t pictures = 0;
    bool minimized = false;
    while (!shown->window.should_close() && pictures != options.frames) {
        handle_events(*shown, minimized, input);
        frame.clear();
        const render::Camera camera = scene.update(clock.tick(), input, frame);

        swapchain.resize(shown->extent()); // does nothing unless the size changed
        core::Result<gpu::SwapchainFrame> image = swapchain.acquire();
        if (!image) {
            return std::move(image).error();
        }
        minimized = !image->is_valid();
        if (!minimized) {
            BYTEE_TRY(present(device, swapchain, graph, *renderer, frame, camera, scene.effects(), image->texture));
            ++pictures;
        }
    }
    logger.info("presented {} pictures", pictures);
    return device.wait_idle();
}

} // namespace

int run_sample(std::string_view title, Scene& scene, int argc, char** argv) {
    core::ConsoleLogSink sink;
    core::Logger logger{sink, core::LogLevel::Info};
    const core::Result<Options> options = parse_options(argc, argv);
    if (!options) {
        logger.error("{}", options.error().message());
        return 1;
    }
    core::Result<SampleDevice> device = create_sample_device(logger, title);
    if (!device) {
        logger.error("{}", device.error().message());
        return 1;
    }
    const core::Result<void> result = options->screenshot
                                          ? take_screenshot(*device->device, scene, *options)
                                          : run_in_window(*device->device, title, scene, *options, logger);
    scene.release();
    if (!result) {
        logger.error("{}", result.error().message());
        return 1;
    }
    return 0;
}

} // namespace bytee::samples
