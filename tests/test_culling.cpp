#include "culling.hpp"

#include <doctest/doctest.h>

#include <limits>
#include <random>

namespace math = bytee::math;
namespace render = bytee::render;
namespace detail = bytee::render::detail;

namespace {

constexpr float k_aspect = 1.6f;
constexpr std::uint32_t k_height = 1080;

class Random {
private:
    std::mt19937 engine_{11}; // NOLINT: the same numbers every time

public:
    float between(float low, float high) { return std::uniform_real_distribution<float>{low, high}(engine_); }
    math::Vec3 direction() {
        return math::normalize(math::Vec3{between(-1.0f, 1.0f), between(-1.0f, 1.0f), between(-1.0f, 1.0f)});
    }
};

// The naive model: does this one point end up in the picture?
bool is_in_picture(const math::Mat4& view_projection, math::Vec3 point) {
    const math::Vec4 clip = view_projection * math::extend(point, 1.0f);
    return clip.w > 0.0f && math::abs(clip.x) <= clip.w && math::abs(clip.y) <= clip.w && clip.z <= clip.w;
}

} // namespace

TEST_CASE("No sphere with a point in the picture is ever culled, and most others are") {
    Random random;
    int culled = 0;
    int in_picture = 0;
    for (int i = 0; i < 4000; ++i) {
        const render::Camera camera{.position = random.direction() * 5.0f,
                                    .rotation = math::from_axis_angle(random.direction(), random.between(0.0f, 6.0f)),
                                    .vertical_fov = random.between(0.3f, 2.0f),
                                    .z_near = 0.5f};
        const render::Sphere sphere{.center = camera.position + random.direction() * random.between(0.0f, 40.0f),
                                    .radius = random.between(0.05f, 6.0f)};
        const math::Mat4 matrix = render::view_projection(camera, k_aspect);
        bool any_point = is_in_picture(matrix, sphere.center);
        for (int point = 0; point < 40; ++point) {
            any_point = any_point || is_in_picture(matrix, sphere.center + random.direction() * sphere.radius);
        }
        const bool visible = test_sphere(detail::camera_volume(camera, k_aspect, k_height), sphere).visible();
        if (any_point) {
            REQUIRE(visible);
            ++in_picture;
        }
        culled += visible ? 0 : 1;
    }
    CHECK(in_picture > 500);
    CHECK(culled > 1500);
}

TEST_CASE("Spheres go out of view exactly when they stop touching an edge") {
    const render::Camera camera{.vertical_fov = math::radians(90.0f)};
    const detail::CullVolume volume = detail::camera_volume(camera, 1.0f, k_height);
    // The right edge leaves the eye at 45 degrees: a unit sphere at depth 10 touches it from outside at 10 + sqrt(2).
    CHECK(test_sphere(volume, {.center = {11.4f, 0.0f, -10.0f}, .radius = 1.0f}).in_view);
    CHECK_FALSE(test_sphere(volume, {.center = {11.42f, 0.0f, -10.0f}, .radius = 1.0f}).in_view);
    CHECK(test_sphere(volume, {.center = {0.0f, -11.4f, -10.0f}, .radius = 1.0f}).in_view);
    CHECK_FALSE(test_sphere(volume, {.center = {0.0f, 11.42f, -10.0f}, .radius = 1.0f}).in_view);

    CHECK(test_sphere(volume, {.center = {0.0f, 0.0f, 0.8f}, .radius = 1.0f}).in_front);
    CHECK_FALSE(test_sphere(volume, {.center = {0.0f, 0.0f, 1.0f}, .radius = 1.0f}).in_front);
}

TEST_CASE("Spheres are too small when they cover less than a pixel") {
    const render::Camera camera{.vertical_fov = math::radians(90.0f)};
    const detail::CullVolume volume = detail::camera_volume(camera, 1.0f, 1000); // depth 500: a pixel is 1 wide
    CHECK(test_sphere(volume, {.center = {0.0f, 0.0f, -500.0f}, .radius = 0.51f}).large_enough);
    CHECK_FALSE(test_sphere(volume, {.center = {0.0f, 0.0f, -500.0f}, .radius = 0.49f}).large_enough);
}

TEST_CASE("Numbers that are not finite are never visible") {
    constexpr float k_nan = std::numeric_limits<float>::quiet_NaN();
    constexpr float k_infinity = std::numeric_limits<float>::infinity();
    const detail::CullVolume volume = detail::camera_volume({}, k_aspect, k_height);
    CHECK_FALSE(test_sphere(volume, {.center = {k_nan, 0.0f, -5.0f}, .radius = 1.0f}).visible());
    CHECK_FALSE(test_sphere(volume, {.center = {0.0f, 0.0f, -5.0f}, .radius = k_nan}).visible());
    CHECK_FALSE(test_sphere(volume, {.center = {0.0f, 0.0f, -k_infinity}, .radius = 1.0f}).visible());
}
