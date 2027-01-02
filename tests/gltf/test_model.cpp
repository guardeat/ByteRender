// Whole files, drawn.

#include "glb.hpp"
#include "render_fixture.hpp"

#include <bytee/render/gltf/model.hpp>

#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;
namespace gltf = bytee::render::gltf;
using bytee::render::tests::center;
using bytee::render::tests::is_near;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::triangle_glb;

namespace {

// One texel, sRGB (255, 0, 0).
constexpr std::string_view k_red_png =
    "data:image/png;base64,"
    "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8DwHwAFBQIAX8jx0gAAAABJRU5ErkJggg==";

struct ModelFixture : RenderFixture {
    render::Camera camera{.position = {0.0f, 0.0f, 3.0f}};
    ModelFixture() { frame.background = {}; }
};

constexpr std::string_view k_glowing = R"("materials":[{"emissiveFactor":[0,0.5,0],
    "pbrMetallicRoughness":{"baseColorFactor":[0,0,0,1]}}])";

} // namespace

TEST_CASE_FIXTURE(ModelFixture, "A textured model: its colors are those of the file") {
    const std::string rest = std::format(
        R"("nodes":[{{"mesh":0}}],"extensionsRequired":["KHR_materials_unlit"],"extensionsUsed":["KHR_materials_unlit"],
           "materials":[{{"extensions":{{"KHR_materials_unlit":{{}}}},"doubleSided":true,
                          "pbrMetallicRoughness":{{"baseColorTexture":{{"index":0}},"baseColorFactor":[0.5,1,1,1]}}}}],
           "textures":[{{"source":0}}],"images":[{{"uri":"{}"}}])",
        k_red_png);
    const gltf::Model model = must(gltf::load_model(assets, triangle_glb(rest)));
    CHECK(model.parts.size() == 1);
    CHECK(model.textures.size() == 1);
    CHECK(model.left_out.empty());
    CHECK(model.bounds.low == math::Vec3{-1.0f, -1.0f, 0.0f});
    CHECK(model.bounds.high == math::Vec3{1.0f, 1.0f, 0.0f});
    gltf::add_model(frame, model, {}, 7);
    CHECK(is_near(center(draw(camera)), {.r = 188, .g = 0, .b = 0}, 3)); // 0.5 as sRGB
    CHECK(frame.objects()[0].tag == 7);

    gltf::remove_model(assets, model);
    CHECK(center(draw(camera)).r == 0);
}

TEST_CASE_FIXTURE(ModelFixture, "Nodes place meshes, also where that shears them") {
    // A turned node in a stretched one.
    const std::string rest = std::format(
        R"("nodes":[{{"children":[1,2],"scale":[4,1,1]}},{{"mesh":0,"rotation":[0,0,0.3826834,0.9238795]}},
                    {{"mesh":0,"translation":[10,0,0]}}],{})",
        k_glowing);
    const gltf::Model model = must(gltf::load_model(assets, triangle_glb(rest)));
    REQUIRE(model.parts.size() == 2);
    CHECK(model.meshes.size() == 2); // the sheared one is its own
    CHECK(model.materials.size() == 1);
    CHECK(std::abs(model.bounds.high.x - 44.0f) < 0.01f);
    CHECK(std::abs(model.bounds.low.x + 2.8284f) < 0.01f); // the corner (-1, 1) / sqrt(2) * 4 ends there
    gltf::add_model(frame, model);
    CHECK(center(draw(camera)).g > 150);
}

TEST_CASE_FIXTURE(ModelFixture, "Skinned parts are shown in the rest pose of their joints, wherever their node is") {
    const std::string rest = std::format(
        R"("nodes":[{{"children":[1,2]}},{{"mesh":0,"skin":0,"translation":[100,0,0]}},
                    {{"name":"hip","translation":[0,5,0]}}],"skins":[{{"joints":[2]}}],{})",
        k_glowing);
    const gltf::Model model = must(gltf::load_model(assets, triangle_glb(rest)));
    REQUIRE(model.skins.size() == 1);
    CHECK(model.skins[0].joints[0].name == "hip");
    CHECK(model.bounds.low == math::Vec3{-1.0f, 4.0f, 0.0f});
    gltf::add_model(frame, model);
    CHECK(center(draw(camera)).g == 0);
    camera.position.y = 5.0f;
    CHECK(center(draw(camera)).g > 150);
}

TEST_CASE_FIXTURE(ModelFixture, "A skin poses a mesh whose node has no size") {
    const std::string rest = std::format(R"("nodes":[{{"children":[1,2]}},{{"mesh":0,"skin":0,"scale":[0,0,0]}},{{}}],
                       "skins":[{{"joints":[2],"inverseBindMatrices":4}}],{})",
                                         k_glowing);
    gltf::add_model(frame, must(gltf::load_model(assets, triangle_glb(rest))));
    CHECK(center(draw(camera)).g > 150);

    const std::string still = std::format(R"("nodes":[{{"mesh":0,"scale":[0,0,0]}}],{})", k_glowing);
    CHECK(must(gltf::load_model(assets, triangle_glb(still))).parts.empty()); // without a skin, it has none either
}

TEST_CASE_FIXTURE(ModelFixture, "Joints without weights are no skin: the mesh is where its node is") {
    const std::string rest = std::format(
        R"("nodes":[{{"children":[1,2]}},{{"mesh":0,"skin":0}},{{"translation":[0,5,0]}}],"skins":[{{"joints":[2]}}],{})",
        k_glowing);
    const gltf::Model model = must(gltf::load_model(assets, triangle_glb(rest, R"("POSITION":0,"JOINTS_0":2)")));
    REQUIRE(model.parts.size() == 1);
    CHECK_FALSE(model.parts[0].skin.has_value());
    gltf::add_model(frame, model);
    CHECK(center(draw(camera)).g > 150);
    CHECK(renderer.report().problems.empty());
}

TEST_CASE_FIXTURE(ModelFixture, "An alphaCutoff above 1 hides everything of a mask, and nothing of other materials") {
    const auto green_with = [&](std::string_view alpha) {
        const std::string rest =
            std::format(R"("nodes":[{{"mesh":0}}],"materials":[{{"emissiveFactor":[0,0.5,0],{}}}])", alpha);
        const gltf::Model model = must(gltf::load_model(assets, triangle_glb(rest)));
        frame.clear();
        frame.background = {};
        gltf::add_model(frame, model);
        return center(draw(camera)).g;
    };
    CHECK(green_with(R"("alphaMode":"MASK","alphaCutoff":0.5)") > 150);
    CHECK(green_with(R"("alphaMode":"MASK","alphaCutoff":1.5)") == 0);
    CHECK(green_with(R"("alphaMode":"OPAQUE","alphaCutoff":1.5)") > 150);
    CHECK(green_with(R"("alphaMode":"BLEND","alphaCutoff":1.5)") > 150);
}

TEST_CASE_FIXTURE(ModelFixture, "Another mirroring and textures that do not repeat are said, their defaults are not") {
    const auto left_out_with = [&](std::string_view ior, std::string_view wrap) {
        const std::string rest = std::format(
            R"("nodes":[{{"mesh":0}}],"extensionsUsed":["KHR_materials_ior"],
               "materials":[{{"extensions":{{"KHR_materials_ior":{{"ior":{}}}}},
                              "pbrMetallicRoughness":{{"baseColorTexture":{{"index":0}}}}}}],
               "samplers":[{{"wrapS":{}}}],"textures":[{{"source":0,"sampler":0}}],"images":[{{"uri":"{}"}}])",
            ior, wrap, k_red_png);
        return must(gltf::load_model(assets, triangle_glb(rest))).left_out.size();
    };
    CHECK(left_out_with("1.5", "10497") == 0);
    CHECK(left_out_with("1.3", "10497") == 1);
    CHECK(left_out_with("1.5", "33071") == 1);
}

TEST_CASE_FIXTURE(ModelFixture, "What the renderer does not have is said") {
    const gltf::Model model =
        must(gltf::load_model(assets, triangle_glb(R"("nodes":[{"mesh":0,"extensions":{"EXT_mesh_gpu_instancing":{
                                            "attributes":{"TRANSLATION":0}}}}],
                                "extensionsUsed":["EXT_mesh_gpu_instancing"],
                                "materials":[{"occlusionTexture":{"index":0}}],"textures":[{}])")));
    CHECK(model.parts.size() == 1);
    CHECK(model.left_out == std::vector<std::string>{"many copies of a mesh in one node (EXT_mesh_gpu_instancing)",
                                                     "ambient occlusion textures"});
}

TEST_CASE_FIXTURE(ModelFixture, "Skins need a matrix for each joint, if they bring any") {
    const auto load = [&](std::string_view joints, int matrices) {
        return gltf::load_model(assets, triangle_glb(std::format(
                                            R"("nodes":[{{"children":[1,2]}},{{"mesh":0,"skin":0}},{{}}],
                           "skins":[{{"joints":{},"inverseBindMatrices":{}}}],{})",
                                            joints, matrices, k_glowing)));
    };
    CHECK(load("[2]", 4).has_value());
    const auto too_few = load("[2,0]", 4);
    REQUIRE_FALSE(too_few.has_value());
    CHECK(too_few.error().code() == core::ErrorCode::InvalidArgument);
    const auto no_matrices = load("[2]", 0); // three numbers each
    REQUIRE_FALSE(no_matrices.has_value());
    CHECK(no_matrices.error().code() == core::ErrorCode::InvalidArgument);
}

TEST_CASE_FIXTURE(ModelFixture, "Broken files are refused, and nothing of them stays") {
    const auto code_of = [&](std::span<const std::byte> bytes) {
        const auto model = gltf::load_model(assets, bytes);
        REQUIRE(!model.has_value());
        return model.error().code();
    };
    const std::string text = "not a model";
    CHECK(code_of(std::as_bytes(std::span{text})) == core::ErrorCode::InvalidArgument);
    std::vector<std::byte> cut = triangle_glb(std::format(R"("nodes":[{{"mesh":0}}],{})", k_glowing));
    cut.resize(cut.size() - 50);
    CHECK(code_of(cut) == core::ErrorCode::InvalidArgument);
    CHECK(code_of(triangle_glb(std::format(
              R"("nodes":[{{"mesh":0}}],"extensionsRequired":["KHR_draco_mesh_compression"],{})", k_glowing))) ==
          core::ErrorCode::NotSupported);
    CHECK(code_of(triangle_glb(R"("nodes":[{"mesh":0}],"materials":[{"normalTexture":{"index":0}}],
                                  "textures":[{"source":0}],"images":[{"uri":"other.png"}])")) ==
          core::ErrorCode::IoError);
    CHECK(code_of(triangle_glb(R"("nodes":[{"mesh":0}],"materials":[{"normalTexture":{"index":0}}],
                                  "textures":[{"source":0}],"images":[{"uri":"data:image/png;base64,AAAA"}])")) ==
          core::ErrorCode::InvalidArgument);
    const auto missing = gltf::load_model(assets, std::filesystem::path{"no such file.glb"});
    REQUIRE(!missing.has_value());
    CHECK(missing.error().code() == core::ErrorCode::IoError);
}
