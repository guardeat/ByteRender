#include "sample.hpp"

#include "sample_device.hpp"
#include "screenshot.hpp"
#include "to_native_window.hpp"

#include <bytee/platform/bytee_platform.hpp>

#include <charconv>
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
    std::optional<std::string> screenshot;
    float time = 0.0f;
};

template <class Number_>
Number_ parse_number(std::string_view text, Number_ fallback) noexcept {
    Number_ value = fallback;
    std::from_chars(text.data(), text.data() + text.size(), value);
    return value;
}

Options parse_options(int argc, char** argv) {
    Options options;
    for (int i = 1; i + 1 < argc; i += 2) {
        const std::string_view name{argv[i]};
        const std::string_view value{argv[i + 1]};
        if (name == "--frames") {
            options.frames = parse_number<std::uint64_t>(value, 1);
        } else if (name == "--screenshot") {
            options.screenshot = value;
        } else if (name == "--time") {
            options.time = static_cast<float>(parse_number<int>(value, 0));
        }
    }
    return options;
}

core::Extent2D to_extent(platform::Size size) noexcept {
    return {.width = size.width, .height = size.height};
}

core::Error to_core(const platform::Error& error) {
    return core::make_error(core::ErrorCode::Unknown, "{}", error.message);
}

core::Result<render::Renderer> create_loaded_renderer(gpu::Device& device, gpu::Format format, Scene& scene) {
    core::Result<render::Renderer> renderer = render::create_renderer(
        device, {.target_format = format, .frames_in_flight = k_frames_in_flight, .surfaces = scene.surfaces()});
    if (!renderer) {
        return renderer;
    }
    BYTEE_TRY(scene.create(device));
    BYTEE_TRY(scene.load(renderer->assets()));
    return renderer;
}

core::Result<void> take_screenshot(gpu::Device& device, Scene& scene, const Options& options) {
    core::Result<render::Renderer> renderer = create_loaded_renderer(device, k_screenshot_format, scene);
    if (!renderer) {
        return std::move(renderer).error();
    }
    render::Frame frame;
    const render::Camera camera = scene.update(options.time, {}, frame);
    return write_screenshot(device, *renderer, frame, camera, scene.effects(), *options.screenshot);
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

core::Result<void> run_in_window(gpu::Device& device, std::string_view title, Scene& scene, const Options& options,
                                 core::Logger& logger) {
    platform::Result<platform::Platform> platform = platform::Platform::create();
    if (!platform) {
        return to_core(platform.error());
    }
    platform::Result<platform::Window> window = platform->create_window({.title = title});
    if (!window) {
        return to_core(window.error());
    }
    core::Result<gpu::Swapchain> swapchain =
        device.create_swapchain({.window = to_native_window(window->native_handle()),
                                 .extent = to_extent(window->framebuffer_size()),
                                 .frames_in_flight = k_frames_in_flight});
    if (!swapchain) {
        return std::move(swapchain).error();
    }
    core::Result<render::Renderer> renderer = create_loaded_renderer(device, swapchain->format(), scene);
    if (!renderer) {
        return std::move(renderer).error();
    }

    gpu::graph::RenderGraph graph{device};
    platform::Input input;
    platform::FrameClock clock;
    render::Frame frame;
    std::uint64_t pictures = 0;
    bool minimized = false;
    while (!window->should_close() && pictures != options.frames) {
        if (minimized) {
            platform->wait();
        } else {
            platform->poll();
        }
        input.begin_frame();
        for (const platform::Event& event : platform->events()) {
            input.apply(event);
        }
        if (input.keyboard.pressed(platform::Key::Escape)) {
            window->request_close();
        }
        frame.clear();
        const render::Camera camera = scene.update(clock.tick(), input, frame);

        swapchain->resize(to_extent(window->framebuffer_size())); // does nothing unless the size changed
        core::Result<gpu::SwapchainFrame> image = swapchain->acquire();
        if (!image) {
            return std::move(image).error();
        }
        minimized = !image->is_valid();
        if (!minimized) {
            BYTEE_TRY(present(device, *swapchain, graph, *renderer, frame, camera, scene.effects(), image->texture));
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
    const Options options = parse_options(argc, argv);
    core::Result<SampleDevice> device = create_sample_device(logger, title);
    if (!device) {
        logger.error("{}", device.error().message());
        return 1;
    }
    const core::Result<void> result = options.screenshot
                                          ? take_screenshot(*device->device, scene, options)
                                          : run_in_window(*device->device, title, scene, options, logger);
    scene.release();
    if (!result) {
        logger.error("{}", result.error().message());
        return 1;
    }
    return 0;
}

} // namespace bytee::samples
