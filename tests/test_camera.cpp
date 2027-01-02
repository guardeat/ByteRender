#include <bytee/render/camera.hpp>

#include <doctest/doctest.h>

namespace math = bytee::math;
namespace render = bytee::render;

TEST_CASE("A camera sees its target in the middle, near things at depth 1") {
    const render::Camera camera = render::camera_looking_at({3.0f, 4.0f, 5.0f}, {0.0f, 1.0f, 0.0f});
    const math::Mat4 matrix = render::view_projection(camera, 1.5f);
    const math::Vec3 target = math::project_point(matrix, {0.0f, 1.0f, 0.0f});
    CHECK(target.x == doctest::Approx(0.0f).epsilon(1e-4));
    CHECK(target.y == doctest::Approx(0.0f).epsilon(1e-4));
    CHECK(target.z > 0.0f);

    const math::Vec3 forward = camera.rotation * -math::axis::z;
    CHECK(math::project_point(matrix, camera.position + forward * camera.z_near).z == doctest::Approx(1.0f));
    const math::Vec3 above = math::project_point(matrix, {0.0f, 2.0f, 0.0f});
    CHECK(above.y > 0.0f);
}

TEST_CASE("Rays lead to where the picture shows something") {
    const render::Camera camera = render::camera_looking_at({3.0f, 4.0f, 5.0f}, {0.0f, 1.0f, 0.0f});
    const render::CameraRays rays = render::camera_rays(camera, 1.5f);
    const math::Vec3 place = camera.position + (rays.forward + rays.right * 0.5f - rays.up * 0.25f) * 7.0f;
    const math::Vec3 seen = math::project_point(render::view_projection(camera, 1.5f), place);
    CHECK(seen.x == doctest::Approx(0.5f));
    CHECK(seen.y == doctest::Approx(-0.25f));
    CHECK(camera.z_near / seen.z == doctest::Approx(7.0f));
}

TEST_CASE("The field of view is vertical") {
    const render::Camera camera{.vertical_fov = math::radians(90.0f)};
    const math::Vec3 corner = math::project_point(render::view_projection(camera, 2.0f), {2.0f, 1.0f, -1.0f});
    CHECK(corner.x == doctest::Approx(1.0f));
    CHECK(corner.y == doctest::Approx(1.0f));
}
