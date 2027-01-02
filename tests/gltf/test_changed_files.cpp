// Valid files with a few bytes changed: whatever comes out, nothing may be read beyond the file or a mesh.

#include "glb.hpp"
#include "render_fixture.hpp"

#include <bytee/render/gltf/model.hpp>

#include <cstddef>
#include <random>
#include <span>
#include <string>
#include <vector>

namespace gltf = bytee::render::gltf;
using bytee::render::tests::make_glb;
using bytee::render::tests::RenderFixture;

namespace {

// Something of everything that is read: a skin, a texture, indices, sparse numbers, nodes in nodes.
std::vector<std::byte> rich_glb() {
    return make_glb(R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"buffers":[{"byteLength":184}],
        "bufferViews":[{"buffer":0,"byteLength":120,"byteStride":40},{"buffer":0,"byteOffset":120,"byteLength":64},
                       {"buffer":0,"byteOffset":124,"byteLength":12}],
        "accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},
                     {"bufferView":0,"byteOffset":12,"componentType":5126,"count":3,"type":"VEC2"},
                     {"bufferView":0,"byteOffset":20,"componentType":5121,"count":3,"type":"VEC4"},
                     {"bufferView":0,"byteOffset":24,"componentType":5126,"count":3,"type":"VEC4"},
                     {"bufferView":1,"componentType":5126,"count":1,"type":"MAT4"},
                     {"bufferView":2,"componentType":5123,"count":6,"type":"SCALAR"},
                     {"componentType":5126,"count":3,"type":"VEC3","sparse":{"count":1,
                      "indices":{"bufferView":2,"componentType":5121},"values":{"bufferView":1}}}],
        "meshes":[{"primitives":[{"attributes":{"POSITION":0,"TEXCOORD_0":1,"JOINTS_0":2,"WEIGHTS_0":3},"material":0},
                                 {"attributes":{"POSITION":0,"NORMAL":6,"TANGENT":3},"indices":5,"mode":5}]}],
        "nodes":[{"children":[1,2,3],"scale":[4,1,1]},{"mesh":0,"skin":0},{"translation":[0,1,0]},
                 {"mesh":0,"rotation":[0,0,0.3826834,0.9238795]}],
        "skins":[{"joints":[2],"inverseBindMatrices":4}],
        "materials":[{"alphaMode":"MASK","alphaCutoff":0.5,"pbrMetallicRoughness":{"baseColorTexture":{"index":0}}}],
        "textures":[{"source":0}],"images":[{"uri":"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8DwHwAFBQIAX8jx0gAAAABJRU5ErkJggg=="}]})");
}

bool is_digit(std::byte byte) noexcept {
    return byte >= std::byte{'0'} && byte <= std::byte{'9'};
}

} // namespace

TEST_CASE_FIXTURE(RenderFixture, "Changed files load or are refused, nothing else") {
    const std::vector<std::byte> good = rich_glb();
    gltf::remove_model(assets, must(gltf::load_model(assets, good)));

    std::vector<std::size_t> digits; // changing them leaves the JSON whole: its numbers are wrong then
    for (std::size_t i = 20; i < good.size(); ++i) {
        if (is_digit(good[i])) {
            digits.push_back(i);
        }
    }
    std::mt19937 random{13}; // NOLINT: the same numbers every time
    int loaded = 0;
    for (int i = 0; i < 2000; ++i) {
        std::vector<std::byte> changed = good;
        for (int j = 0; j < 1 + i % 3; ++j) {
            if (i % 2 == 0) {
                changed[digits[random() % digits.size()]] = static_cast<std::byte>('0' + random() % 10);
            } else {
                changed[random() % changed.size()] = static_cast<std::byte>(random() & 0xFF);
            }
        }
        if (const auto model = gltf::load_model(assets, changed)) {
            ++loaded;
            gltf::remove_model(assets, *model);
        }
    }
    CHECK(loaded > 100); // else they were refused too early to test much
    CHECK(loaded < 1900);
}
