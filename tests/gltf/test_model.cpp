// Whole files, drawn.

#include "render_fixture.hpp"

#include <bytee/render/gltf/model.hpp>

#include <cstdint>
#include <cstring>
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

namespace {

// One texel, sRGB (255, 0, 0).
constexpr std::string_view k_red_png =
    "data:image/png;base64,"
    "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8DwHwAFBQIAX8jx0gAAAABJRU5ErkJggg==";

// A .glb: a triangle in the XY plane that covers the middle, joints and weights for one joint, and `json` around it.
std::vector<std::byte> make_glb(std::string json) {
    struct Vertex {
        math::Vec3 position;
        math::Vec2 uv;
        std::uint8_t joints[4]{};
        math::Vec4 weights{1.0f, 0.0f, 0.0f, 0.0f};
    };
    static_assert(sizeof(Vertex) == 40);
    const std::vector<Vertex> vertices{
        {.position = {-1, -1, 0}, .uv = {}}, {.position = {1, -1, 0}, .uv = {}}, {.position = {0, 1, 0}, .uv = {}}};
    json.resize((json.size() + 3) / 4 * 4, ' ');
    std::vector<std::byte> glb;
    const auto append = [&glb](std::span<const std::byte> bytes) { glb.insert(glb.end(), bytes.begin(), bytes.end()); };
    const auto append_words = [&](std::initializer_list<std::uint32_t> words) {
        append(std::as_bytes(std::span{words.begin(), words.size()}));
    };
    constexpr std::uint32_t k_size = 3 * sizeof(Vertex);
    append_words({0x46546C67, 2, static_cast<std::uint32_t>(28 + json.size()) + k_size});
    append_words({static_cast<std::uint32_t>(json.size()), 0x4E4F534A});
    append(std::as_bytes(std::span{json}));
    append_words({k_size, 0x004E4942});
    append(std::as_bytes(std::span{vertices}));
    return glb;
}

// `rest`: nodes, materials and so on. Mesh 0 is the triangle with material 0.
std::vector<std::byte> triangle_glb(std::string_view rest) {
    return make_glb(std::format(
        R"({{"asset":{{"version":"2.0"}},"scenes":[{{"nodes":[0]}}],"buffers":[{{"byteLength":120}}],
            "bufferViews":[{{"buffer":0,"byteLength":120,"byteStride":40}}],
            "accessors":[{{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}},
                         {{"bufferView":0,"byteOffset":12,"componentType":5126,"count":3,"type":"VEC2"}},
                         {{"bufferView":0,"byteOffset":20,"componentType":5121,"count":3,"type":"VEC4"}},
                         {{"bufferView":0,"byteOffset":24,"componentType":5126,"count":3,"type":"VEC4"}}],
            "meshes":[{{"primitives":[{{"attributes":{{"POSITION":0,"TEXCOORD_0":1,"JOINTS_0":2,"WEIGHTS_0":3}},
                                       "material":0}}]}}],{}}})",
        rest));
}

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
