// How surfaces answer to light, and the textures on them. Everything is seen on a wall that fills the picture.

#include "render_fixture.hpp"

#include <bytee/render/color.hpp>

#include <array>
#include <cstdint>
#include <vector>

namespace math = bytee::math;
namespace render = bytee::render;
using bytee::render::tests::center;
using bytee::render::tests::is_near;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::Rgba8;
using bytee::render::tests::Rgba8Image;

namespace {

constexpr math::Vec3 k_black;
constexpr math::Vec3 k_white{1.0f, 1.0f, 1.0f};

struct MaterialsFixture : RenderFixture {
    render::MeshId wall = must(assets.add_mesh(render::make_box({4.0f, 4.0f, 0.5f})));
    render::Camera camera{.position = {0.0f, 0.0f, 3.0f}};

    MaterialsFixture() { frame.background = k_black; }

    [[nodiscard]] Rgba8Image draw_wall(const render::MaterialDesc& desc) {
        const render::MaterialId material = must(assets.add_material(desc));
        return draw_wall_of(material);
    }
    [[nodiscard]] Rgba8Image draw_wall_of(render::MaterialId material) {
        const std::optional<render::Sun> sun = frame.sun;
        const math::Vec3 background = frame.background;
        frame.clear();
        frame.sun = sun;
        frame.background = background;
        frame.add({.mesh = wall, .material = material});
        return draw(camera);
    }
    [[nodiscard]] render::TextureId add_texture(std::uint32_t width, std::uint32_t height,
                                                const std::vector<Rgba8>& pixels,
                                                render::TextureContent content = render::TextureContent::Color) {
        return must(assets.add_texture(
            {.width = width, .height = height, .pixels = std::as_bytes(std::span{pixels}), .content = content}));
    }
};

} // namespace

TEST_CASE_FIXTURE(MaterialsFixture, "Without light everything is black, except what glows") {
    CHECK(is_near(center(draw_wall({})), {0, 0, 0, 255}));
    CHECK(is_near(center(draw_wall({.emissive = render::srgb(0x4080C0)})), {0x40, 0x80, 0xC0, 255}));
}

TEST_CASE_FIXTURE(MaterialsFixture, "A surface under a uniform sky gives back its own color") {
    frame.background = k_white * 0.5f;
    // Nothing is lost or made: a white wall is as bright as what is around it, whatever its roughness.
    for (const float roughness : {0.1f, 0.5f, 1.0f}) {
        CHECK(is_near(center(draw_wall({.roughness = roughness})), {188, 188, 188, 255}, 3));
    }
    CHECK(is_near(center(draw_wall({.metallic = 1.0f, .roughness = 0.1f})), {188, 188, 188, 255}, 6));
}

TEST_CASE_FIXTURE(MaterialsFixture, "Sunlight of intensity 1 makes a white wall that faces it white") {
    frame.sun = render::Sun{.direction = {0.0f, 0.0f, -1.0f}};
    const Rgba8 facing = center(draw_wall({.roughness = 1.0f}));
    CHECK(facing.r >= 240);

    frame.sun->direction = {0.0f, -math::k_pi, -0.0001f}; // along the wall
    CHECK(center(draw_wall({.roughness = 1.0f})).r < 20);
    frame.sun->direction = {0.0f, 0.0f, 1.0f}; // from behind
    CHECK(center(draw_wall({.roughness = 1.0f})).r == 0);
}

TEST_CASE_FIXTURE(MaterialsFixture, "Smooth surfaces have a small bright highlight, rough ones a wide one") {
    frame.sun = render::Sun{.direction = {0.0f, 0.0f, -1.0f}};
    const auto draw_metal = [this](float roughness) {
        return draw_wall({.base_color = k_white * 0.5f, .metallic = 1.0f, .roughness = roughness});
    };
    const Rgba8Image smooth = draw_metal(0.2f);
    const Rgba8Image rough = draw_metal(0.6f);
    CHECK(center(smooth).r > center(rough).r);
    CHECK(smooth.at(4, 32).r < rough.at(4, 32).r);
}

TEST_CASE_FIXTURE(MaterialsFixture, "A texture lies on a surface upright") {
    frame.background = k_white * 0.5f;
    const render::TextureId texture = add_texture(2, 2,
                                                  {Rgba8{255, 0, 0, 255}, Rgba8{0, 255, 0, 255}, // top row
                                                   Rgba8{0, 0, 255, 255}, Rgba8{255, 255, 255, 255}});
    camera.position.z = 8.0f; // the whole wall, 55 pixels wide
    const Rgba8Image image = draw_wall({.base_color_texture = texture, .roughness = 1.0f});
    const auto strongest = [&image](std::uint32_t x, std::uint32_t y) {
        const Rgba8 pixel = image.at(x, y);
        return std::array{pixel.r > 150, pixel.g > 150, pixel.b > 150};
    };
    CHECK(strongest(18, 18) == std::array{true, false, false});
    CHECK(strongest(46, 18) == std::array{false, true, false});
    CHECK(strongest(18, 46) == std::array{false, false, true});
    CHECK(strongest(46, 46) == std::array{true, true, true});
}

TEST_CASE_FIXTURE(MaterialsFixture, "Far away, fine patterns blend instead of flickering") {
    frame.background = k_white * 0.5f;
    constexpr std::uint32_t k_texels = 256;
    std::vector<Rgba8> checker;
    for (std::uint32_t i = 0; i < k_texels * k_texels; ++i) {
        const bool white = ((i % k_texels) + (i / k_texels)) % 2 == 0;
        checker.push_back(white ? Rgba8{255, 255, 255, 255} : Rgba8{0, 0, 0, 255});
    }
    camera.position.z = 10.0f;
    const Rgba8Image image =
        draw_wall({.base_color_texture = add_texture(k_texels, k_texels, checker), .roughness = 1.0f});
    const Rgba8 middle = center(image);
    CHECK(middle.r > 120); // half the light of a white wall, averaged as light: not half its sRGB number
    CHECK(middle.r < 155);
    for (std::uint32_t x = 20; x < 44; ++x) {
        CHECK(is_near(image.at(x, 30), middle, 3));
    }
}

TEST_CASE_FIXTURE(MaterialsFixture, "Metallic and roughness come from blue and green") {
    frame.background = k_white * 0.5f;
    frame.sun = render::Sun{.direction = {0.0f, -1.0f, -1.0f}};
    const render::MaterialDesc numbers{.base_color = {0.8f, 0.2f, 0.2f}, .metallic = 0.0f, .roughness = 0.4f};
    const render::TextureId texture = add_texture(1, 1, {Rgba8{255, 102, 0, 255}}, render::TextureContent::Data);
    render::MaterialDesc textured = numbers;
    textured.metallic = 1.0f;
    textured.roughness = 1.0f;
    textured.metallic_roughness_texture = texture;
    CHECK(is_near(center(draw_wall(numbers)), center(draw_wall(textured)), 1));
}

TEST_CASE_FIXTURE(MaterialsFixture, "A normal map turns the surface towards the light") {
    const auto lean = [this](Rgba8 normal) { return add_texture(1, 1, {normal}, render::TextureContent::Data); };
    const render::TextureId right = lean({218, 128, 218, 255}); // 45 degrees
    const render::TextureId up = lean({128, 218, 218, 255});
    const auto brightness = [this](render::TextureId normals, math::Vec3 light_direction) {
        frame.sun = render::Sun{.direction = light_direction};
        return center(draw_wall({.roughness = 1.0f, .normal_texture = normals})).r;
    };
    const math::Vec3 from_right{-1.0f, 0.0f, -1.0f};
    const math::Vec3 from_left{1.0f, 0.0f, -1.0f};
    const math::Vec3 from_above{0.0f, -1.0f, -1.0f};
    const math::Vec3 from_below{0.0f, 1.0f, -1.0f};
    CHECK(brightness(right, from_right) > 230);
    CHECK(brightness(right, from_left) < 40);
    CHECK(brightness(up, from_above) > 230);
    CHECK(brightness(up, from_below) < 40);
}

TEST_CASE_FIXTURE(MaterialsFixture, "A mirrored normal map leans the other way") {
    const auto brightness = [this](float mirror, Rgba8 normal, math::Vec3 light_direction) {
        const render::TextureId normals = add_texture(1, 1, {normal}, render::TextureContent::Data);
        frame.clear();
        frame.background = k_black;
        frame.sun = render::Sun{.direction = light_direction};
        frame.add({.mesh = wall,
                   .material = must(assets.add_material({.roughness = 1.0f, .normal_texture = normals})),
                   .transform = {.scale = {mirror, 1.0f, 1.0f}}});
        return center(draw(camera)).r;
    };
    constexpr Rgba8 k_right{218, 128, 218, 255};
    constexpr Rgba8 k_up{128, 218, 218, 255};
    CHECK(brightness(1.0f, k_right, {-1.0f, 0.0f, -1.0f}) > 230);
    CHECK(brightness(-1.0f, k_right, {1.0f, 0.0f, -1.0f}) > 230);
    CHECK(brightness(-1.0f, k_right, {-1.0f, 0.0f, -1.0f}) < 40);
    CHECK(brightness(-1.0f, k_up, {0.0f, -1.0f, -1.0f}) > 230);
    CHECK(brightness(-1.0f, k_up, {0.0f, 1.0f, -1.0f}) < 40);
}

TEST_CASE_FIXTURE(MaterialsFixture, "Tangents along the normal do no harm without a normal map") {
    frame.sun = render::Sun{.direction = {0.0f, 0.0f, -1.0f}};
    const Rgba8 expected = center(draw_wall({}));
    render::MeshData odd = render::make_box({4.0f, 4.0f, 0.5f});
    for (const render::Vertex& vertex : odd.vertices) {
        odd.tangents.push_back(math::extend(vertex.normal, 1.0f));
    }
    wall = must(assets.add_mesh(odd));
    CHECK(expected.g > 150);
    CHECK(is_near(center(draw_wall({})), expected, 1));
}

TEST_CASE_FIXTURE(MaterialsFixture, "Materials can be changed, and lose a removed texture") {
    frame.background = k_white * 0.5f;
    const render::TextureId green = add_texture(1, 1, {Rgba8{0, 255, 0, 255}});
    const render::MaterialId material = must(assets.add_material({.base_color_texture = green, .roughness = 1.0f}));
    CHECK(center(draw_wall_of(material)).r < 60);

    const auto changed = assets.set_material(material, {.base_color = {0.0f, 0.0f, 1.0f}, .roughness = 1.0f});
    CHECK(changed.has_value());
    CHECK(center(draw_wall_of(material)).g < 60);
    CHECK(center(draw_wall_of(material)).b > 150);

    CHECK(assets.set_material(material, {.base_color_texture = green}).has_value());
    assets.remove(green);
    CHECK(is_near(center(draw_wall_of(material)), {188, 188, 188, 255}, 3)); // white again
    CHECK_FALSE(assets.add_material({.base_color_texture = green}).has_value());

    assets.remove(material);
    CHECK(center(draw_wall_of(material)) == center(draw_wall_of({}))); // as without a material: grey
}

TEST_CASE_FIXTURE(MaterialsFixture, "What makes no sense is refused") {
    const std::vector<Rgba8> pixels(6);
    const std::span<const std::byte> bytes = std::as_bytes(std::span{pixels});
    CHECK_FALSE(assets.add_texture({.width = 2, .height = 2, .pixels = bytes}).has_value());
    CHECK_FALSE(assets.add_texture({}).has_value());
    CHECK_FALSE(assets.add_material({.roughness = 1.5f}).has_value());
    CHECK_FALSE(assets.add_material({.base_color = {-1.0f, 0.0f, 0.0f}}).has_value());
}

TEST_CASE_FIXTURE(MaterialsFixture, "Exposure is the camera's") {
    const render::MaterialDesc glowing{.emissive = k_white * 0.2f};
    camera.exposure = 2.0f;
    const Rgba8 brighter = center(draw_wall(glowing));
    camera.exposure = 1.0f;
    CHECK(is_near(brighter, center(draw_wall({.emissive = k_white * 0.4f})), 1));
}
