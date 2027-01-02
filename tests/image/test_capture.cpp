// Frames written to a file and drawn again.

#include "paint.surface.hpp"
#include "render_fixture.hpp"

#include <bytee/render/capture.hpp>
#include <bytee/render/detail/file.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <random>
#include <span>
#include <string>
#include <system_error>
#include <vector>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;
namespace surfaces = bytee::render::tests::surfaces;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::Rgba8;
using bytee::tests::Rgba8Image;

namespace {

// Gone when the test ends. Tests of several builds may run at the same time: a random number keeps them apart.
class TemporaryFile {
private:
    std::filesystem::path path_;

public:
    explicit TemporaryFile(const std::string& name)
        : path_(std::filesystem::temp_directory_path() /
                std::format("bytee_render_{:08x}_{}", std::random_device{}(), name)) {}
    ~TemporaryFile() {
        std::error_code ignored;
        std::filesystem::remove(path_, ignored);
    }
    TemporaryFile(const TemporaryFile&) = delete;
    TemporaryFile& operator=(const TemporaryFile&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const noexcept { return path_; }
};

struct CaptureFixture : RenderFixture {
    render::Camera camera = render::camera_looking_at({1.0f, 2.0f, 5.0f}, {});
    std::array<render::CaptureView, 1> views{render::CaptureView{.camera = camera, .picture_size = {64, 64}}};

    // Something of everything.
    void fill_frame() {
        std::array<Rgba8, 16> texels{};
        for (std::size_t i = 0; i < texels.size(); ++i) {
            texels[i] = {.r = static_cast<std::uint8_t>(i * 16),
                         .g = 200,
                         .b = 90,
                         .a = i % 3 == 0 ? std::uint8_t{0} : std::uint8_t{255}};
        }
        const auto pixels = std::as_bytes(std::span{texels});
        const render::TextureId color = must(assets.add_texture({.width = 4, .height = 4, .pixels = pixels}));
        const render::TextureId data = must(
            assets.add_texture({.width = 4, .height = 4, .pixels = pixels, .content = render::TextureContent::Data}));
        const std::vector<math::Vec3> panorama(32, math::Vec3{0.2f, 0.3f, 0.5f});
        const render::SkyTextureId sky = must(assets.add_sky_texture({.width = 8, .height = 4, .pixels = panorama}));
        const render::MaterialId leaf = must(assets.add_material({.base_color_texture = color,
                                                                  .metallic_roughness_texture = data,
                                                                  .alpha_mode = render::AlphaMode::Masked,
                                                                  .two_sided = true}));
        const render::MaterialId glass = must(assets.add_material(
            {.base_color = {1.0f, 0.2f, 0.1f}, .alpha_mode = render::AlphaMode::Transparent, .opacity = 0.5f}));
        const render::MeshId box = must(assets.add_mesh(render::make_box({0.5f, 0.5f, 0.5f})));
        const render::MeshId floor = must(assets.add_mesh(render::make_plane({4.0f, 4.0f})));
        render::MeshData bent = render::make_box({0.3f, 0.3f, 0.3f});
        bent.skin.assign(bent.vertices.size(), {.joints = {0, 1, 0, 0}, .weights = {0.5f, 0.5f, 0.0f, 0.0f}});
        const render::MeshId posed = must(assets.add_mesh(bent));

        const std::array still{render::Object{.mesh = floor, .transform = {.translation = {0.0f, -0.6f, 0.0f}}},
                               render::Object{.mesh = box, .material = leaf, .tag = 3}};
        frame.add(must(assets.add_static_group(still)));
        frame.add({.mesh = box, .material = glass, .transform = {.translation = {0.8f, 0.0f, 1.0f}}, .tag = 4});
        const std::array joints{math::to_mat4(math::Transform{.translation = {-1.5f, 0.0f, 0.0f}}),
                                math::to_mat4(math::Transform{.translation = {-1.1f, 0.4f, 0.0f}})};
        frame.add({.mesh = posed, .tint = {0.3f, 0.5f, 1.0f, 1.0f}}, joints);
        frame.sun = render::Sun{.shadow_distance = 20.0f};
        frame.sky = render::Sky{.texture = sky};
        frame.add_light(
            render::PointLight{.position = {0.0f, 0.5f, 1.0f}, .color = {1.0f, 0.4f, 0.1f}, .casts_shadows = true});
        frame.add_light(render::SpotLight{.position = {-1.0f, 2.0f, 1.0f}});
        frame.add_line({-1.0f, 0.0f, 1.0f}, {1.0f, 1.0f, 1.0f}, {1.0f, 1.0f, 0.0f, 1.0f});
    }
};

} // namespace

TEST_CASE_FIXTURE(CaptureFixture, "Captures know surfaces, which the renderer must have") {
    constexpr std::array k_surfaces{surfaces::paint};
    renderer = make_renderer(device, 4, k_surfaces);
    frame.time = 2.0f;
    frame.add({.mesh = must(assets.add_mesh(render::make_box({0.5f, 0.5f, 0.5f}))),
               .material = must(
                   assets.add_material({.surface = surfaces::paint, .parameters = {{{}, {0.1f, 0.2f, 0.1f, 0.5f}}}}))});
    const Rgba8Image original = draw(camera);
    const TemporaryFile file{"surfaces.capture"};
    REQUIRE(render::save_capture(file.path(), assets, frame, views).has_value());

    renderer = make_renderer(device, 4, k_surfaces);
    frame = must(render::load_capture(assets, file.path())).frame;
    CHECK(std::ranges::equal(original.pixels, draw(camera).pixels));

    renderer = make_renderer(device);
    CHECK_FALSE(render::load_capture(assets, file.path()).has_value());
}

TEST_CASE_FIXTURE(CaptureFixture, "A captured frame looks exactly the same in another renderer") {
    fill_frame();
    const Rgba8Image original = draw(camera);
    const TemporaryFile file{"same.capture"};
    const auto saved = render::save_capture(file.path(), assets, frame, views);
    REQUIRE_MESSAGE(saved.has_value(), bytee::render::tests::error_text(saved));

    renderer = make_renderer(device); // knows nothing of the first one's assets
    const render::Capture capture = must(render::load_capture(assets, file.path()));
    REQUIRE(capture.views.size() == 1);
    CHECK(capture.views[0].picture_size.width == 64);
    frame = capture.frame;
    const Rgba8Image again = draw(capture.views[0].camera);
    CHECK(std::ranges::equal(original.pixels, again.pixels));
    CHECK(renderer.report().problems.empty());
    CHECK(frame.objects()[0].tag == 4);

    render::remove_capture(assets, capture);
    static_cast<void>(draw(camera));
    CHECK_FALSE(renderer.report().problems.empty()); // nothing it needs is left
}

TEST_CASE_FIXTURE(CaptureFixture, "What was missing in the frame is missing in the capture") {
    const render::MeshId removed = must(assets.add_mesh(render::make_box({1.0f, 1.0f, 1.0f})));
    const render::MeshId box = must(assets.add_mesh(render::make_box({1.0f, 1.0f, 1.0f})));
    const std::array still{render::Object{.mesh = removed}, render::Object{.mesh = box}};
    const std::array gone{render::Object{.mesh = removed}};
    frame.add(must(assets.add_static_group(still)));
    frame.add(must(assets.add_static_group(gone)));
    frame.add({.mesh = removed, .tag = 9});
    assets.remove(removed);
    const TemporaryFile file{"missing.capture"};
    REQUIRE(render::save_capture(file.path(), assets, frame, views).has_value());
    const render::Capture capture = must(render::load_capture(assets, file.path()));
    CHECK(capture.meshes.size() == 1);
    CHECK(capture.static_groups.size() == 1);
    CHECK(capture.frame.static_groups().size() == 2);
    CHECK_FALSE(capture.frame.objects()[0].mesh.is_valid());
}

TEST_CASE_FIXTURE(CaptureFixture, "Broken captures are refused") {
    fill_frame();
    const TemporaryFile file{"broken.capture"};
    REQUIRE(render::save_capture(file.path(), assets, frame, views).has_value());
    const std::vector<std::byte> good = must(render::detail::read_file(file.path()));
    const auto load = [&](std::span<const std::byte> bytes) {
        REQUIRE(render::detail::write_file(file.path(), bytes).has_value());
        return render::load_capture(assets, file.path());
    };
    for (std::size_t size = 0; size < good.size(); size += 1 + good.size() / 40) {
        const auto cut = load(std::span{good}.first(size));
        REQUIRE(!cut.has_value());
        CHECK(cut.error().code() == core::ErrorCode::InvalidArgument);
    }
    std::mt19937 random{11};        // NOLINT: the same numbers every time
    for (int i = 0; i < 200; ++i) { // whatever comes out, nothing may be read beyond the file or a mesh
        std::vector<std::byte> changed = good;
        for (int j = 0; j < 3; ++j) {
            changed[random() % changed.size()] = static_cast<std::byte>(random() & 0xFF);
        }
        if (const auto loaded = load(changed)) {
            render::remove_capture(assets, *loaded);
        }
    }
    CHECK(load(good).has_value());
    CHECK(render::load_capture(assets, "no such file").error().code() == core::ErrorCode::IoError);
}
