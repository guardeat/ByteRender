// Compressed textures on a wall that fills the picture. The blocks are written by hand: each is of one color.

#include "dds_file.hpp"
#include "render_fixture.hpp"

#include <bytee/render/capture.hpp>
#include <bytee/render/dds.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <random>
#include <span>
#include <vector>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;
using bytee::render::tests::center;
using bytee::render::tests::DdsFile;
using bytee::render::tests::is_near;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::Rgba8;
using bytee::render::tests::Rgba8Image;
using render::TextureContent;
using render::TextureFormat;

namespace {

using Bytes = std::vector<std::uint8_t>;

// Colors BC1 can store exactly enough: 5, 6 and 5 bits.
Bytes bc1(std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    const auto color = static_cast<std::uint16_t>((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
    return {static_cast<std::uint8_t>(color & 0xFF), static_cast<std::uint8_t>(color >> 8), 0, 0, 0, 0, 0, 0};
}
Bytes one_channel(std::uint8_t value) {
    return {value, 0, 0, 0, 0, 0, 0, 0};
}
Bytes together(std::initializer_list<Bytes> parts) {
    Bytes all;
    for (const Bytes& part : parts) {
        all.insert(all.end(), part.begin(), part.end());
    }
    return all;
}

struct CompressedFixture : RenderFixture {
    render::MeshId wall = must(assets.add_mesh(render::make_box({50.0f, 50.0f, 0.5f})));
    render::Camera camera{.position = {0.0f, 0.0f, 3.0f}};

    [[nodiscard]] render::TextureId add(TextureFormat format, const Bytes& bytes,
                                        TextureContent content = TextureContent::Color, std::uint32_t size = 4,
                                        std::uint32_t mip_count = 1) {
        return must(assets.add_texture({.width = size,
                                        .height = size,
                                        .pixels = std::as_bytes(std::span{bytes}),
                                        .content = content,
                                        .format = format,
                                        .mip_count = mip_count}));
    }
    [[nodiscard]] Rgba8 color_of(const render::MaterialDesc& desc, std::optional<render::Sun> sun = {}) {
        clear_frame();
        frame.sun = sun;
        frame.add({.mesh = wall, .material = must(assets.add_material(desc))});
        return center(draw(camera));
    }
    // As it is, without any light.
    [[nodiscard]] Rgba8 glow_of(render::TextureId texture) {
        return color_of({.base_color = {}, .emissive = {1.0f, 1.0f, 1.0f}, .emissive_texture = texture});
    }
};

} // namespace

TEST_CASE_FIXTURE(CompressedFixture, "Compressed colors look like uncompressed ones") {
    const Rgba8 plain = glow_of(add(TextureFormat::Rgba8, {132, 65, 198, 255}, TextureContent::Color, 1));
    CHECK(plain.b > plain.r);
    CHECK(is_near(glow_of(add(TextureFormat::Bc1, bc1(132, 65, 198))), plain, 2));
    CHECK(is_near(glow_of(add(TextureFormat::Bc3, together({one_channel(255), bc1(132, 65, 198)}))), plain, 2));
    const Bytes bc7_blue{0x40, 0, 0, 0, 0xF8, 0xFF, 0xFF, 0xFF, 1, 0, 0, 0, 0, 0, 0, 0};
    const Rgba8 blue = glow_of(add(TextureFormat::Rgba8, {1, 1, 255, 255}, TextureContent::Color, 1));
    CHECK(is_near(glow_of(add(TextureFormat::Bc7, bc7_blue)), blue, 2));
}

TEST_CASE_FIXTURE(CompressedFixture, "Alpha of compressed textures cuts holes") {
    const auto masked = [this](std::uint8_t alpha) {
        return color_of({.base_color = {},
                         .base_color_texture = add(TextureFormat::Bc3, together({one_channel(alpha), bc1(0, 0, 0)})),
                         .emissive = {0.5f, 0.5f, 0.5f},
                         .alpha_mode = render::AlphaMode::Masked});
    };
    CHECK(masked(200).g > 100);
    CHECK(masked(50).g == 0);
}

TEST_CASE_FIXTURE(CompressedFixture, "Normal maps of two channels work like those of three") {
    const render::TextureId three = add(TextureFormat::Rgba8, {218, 128, 218, 255}, TextureContent::Data, 1);
    const render::TextureId two =
        add(TextureFormat::Bc5, together({one_channel(218), one_channel(128)}), TextureContent::Data);
    for (const float side : {-1.0f, 0.0f, 1.0f}) {
        const render::Sun sun{.direction = {side, 0.0f, -1.0f}, .intensity = 0.7f};
        const Rgba8 expected = color_of({.roughness = 1.0f, .normal_texture = three}, sun);
        CHECK(is_near(color_of({.roughness = 1.0f, .normal_texture = two}, sun), expected, 2));
    }
}

TEST_CASE_FIXTURE(CompressedFixture, "From far away the smaller versions are seen") {
    // 8 x 8 green, all others red.
    const Bytes green = bc1(0, 200, 0);
    const Bytes red = bc1(200, 0, 0);
    const render::TextureId texture =
        add(TextureFormat::Bc1, together({green, green, green, green, red, red, red}), TextureContent::Color, 8, 4);
    CHECK(glow_of(texture).g > 180);
    camera.position.z = 2000.0f; // the wall is three pixels wide
    CHECK(glow_of(texture).r > 180);
    CHECK(glow_of(texture).g == 0);
}

TEST_CASE_FIXTURE(CompressedFixture, "Mips of one's own are used for uncompressed textures, too") {
    Bytes pixels;
    for (int i = 0; i < 64 + 16 + 4 + 1; ++i) {
        const bool first = i < 64;
        pixels.insert(pixels.end(),
                      {static_cast<std::uint8_t>(first ? 0 : 200), 0, static_cast<std::uint8_t>(first ? 200 : 0), 255});
    }
    const render::TextureId texture = add(TextureFormat::Rgba8, pixels, TextureContent::Color, 8, 4);
    CHECK(glow_of(texture).b > 180);
    camera.position.z = 2000.0f; // the wall is three pixels wide
    CHECK(glow_of(texture).b == 0);
}

TEST_CASE_FIXTURE(CompressedFixture, "From a DDS file to the picture") {
    DdsFile file{.four_letters = 0x31545844}; // "DXT1"
    const Bytes block = bc1(132, 65, 198);
    const auto pixels = std::as_bytes(std::span{block});
    file.pixels.assign(pixels.begin(), pixels.end());
    const std::vector<std::byte> bytes = file.bytes();
    const render::TextureId texture = must(assets.add_texture(must(render::read_dds(bytes, TextureContent::Color))));
    CHECK(is_near(glow_of(texture), {132, 65, 198, 255}, 4));
}

TEST_CASE_FIXTURE(CompressedFixture, "Captures keep compressed textures as they are") {
    const Bytes blocks = together({bc1(9, 200, 9), bc1(200, 9, 9), bc1(9, 9, 200), bc1(99, 99, 9), bc1(0, 99, 99),
                                   bc1(99, 0, 99), bc1(200, 200, 200)});
    clear_frame();
    frame.add({.mesh = wall,
               .material = must(assets.add_material(
                   {.base_color = {},
                    .emissive = {1.0f, 1.0f, 1.0f},
                    .emissive_texture = add(TextureFormat::Bc1, blocks, TextureContent::Color, 8, 4)}))});
    const Rgba8Image original = draw(camera);
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / std::format("bytee_render_{:08x}.capture", std::random_device{}());
    const std::array views{render::CaptureView{.camera = camera, .picture_size = {64, 64}}};
    REQUIRE(render::save_capture(path, assets, frame, views).has_value());
    renderer = make_renderer(device);
    const auto capture = render::load_capture(assets, path);
    std::filesystem::remove(path);
    frame = must(capture).frame;
    CHECK(std::ranges::equal(original.pixels, draw(camera).pixels));
}

TEST_CASE_FIXTURE(CompressedFixture, "Descriptions that do not fit the data are refused") {
    const Bytes block = bc1(1, 2, 3);
    const render::TextureDesc good{
        .width = 4, .height = 4, .pixels = std::as_bytes(std::span{block}), .format = TextureFormat::Bc1};
    CHECK(assets.add_texture(good).has_value());
    const auto refuses = [&](auto change) {
        render::TextureDesc desc = good;
        change(desc);
        const auto added = assets.add_texture(desc);
        return !added.has_value() && added.error().code() == core::ErrorCode::InvalidArgument;
    };
    CHECK(refuses([](render::TextureDesc& d) { d.width = 8; }));
    CHECK(refuses([](render::TextureDesc& d) { d.format = TextureFormat::Bc7; }));
    CHECK(refuses([](render::TextureDesc& d) { d.mip_count = 2; }));
    CHECK(refuses([](render::TextureDesc& d) { d.mip_count = 0; }));
    CHECK(refuses([](render::TextureDesc& d) { d.mip_count = 4; }));
    const Bytes two = together({one_channel(1), one_channel(2)});
    CHECK(refuses([&](render::TextureDesc& d) { // it has no colors
        d.format = TextureFormat::Bc5;
        d.pixels = std::as_bytes(std::span{two});
    }));
}
