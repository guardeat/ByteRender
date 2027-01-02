#pragma once

// Small .glb files, made in the test.

#include <bytee/math/mat.hpp>
#include <bytee/math/vec.hpp>

#include <cstddef>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bytee::render::tests {

// What the buffer of make_glb() has: three vertices, then a matrix that changes nothing.
struct GlbVertex {
    math::Vec3 position;
    math::Vec2 uv;
    std::uint8_t joints[4]{};
    math::Vec4 weights{1.0f, 0.0f, 0.0f, 0.0f};
};
static_assert(sizeof(GlbVertex) == 40);
inline constexpr std::size_t k_glb_buffer_size = 3 * sizeof(GlbVertex) + sizeof(math::Mat4);
static_assert(k_glb_buffer_size == 184);

// `json` with a buffer: a triangle in the XY plane that covers the middle, joints and weights for one joint.
[[nodiscard]] inline std::vector<std::byte> make_glb(std::string json) {
    const std::vector<GlbVertex> vertices{
        {.position = {-1, -1, 0}, .uv = {}}, {.position = {1, -1, 0}, .uv = {}}, {.position = {0, 1, 0}, .uv = {}}};
    const math::Mat4 identity;
    json.resize((json.size() + 3) / 4 * 4, ' ');
    std::vector<std::byte> glb;
    const auto append = [&glb](std::span<const std::byte> bytes) { glb.insert(glb.end(), bytes.begin(), bytes.end()); };
    const auto append_words = [&](std::initializer_list<std::uint32_t> words) {
        append(std::as_bytes(std::span{words.begin(), words.size()}));
    };
    constexpr auto k_size = static_cast<std::uint32_t>(k_glb_buffer_size);
    const auto json_size = static_cast<std::uint32_t>(json.size());
    append_words({0x46546C67, 2, 28 + json_size + k_size});
    append_words({json_size, 0x4E4F534A});
    append(std::as_bytes(std::span{json}));
    append_words({k_size, 0x004E4942});
    append(std::as_bytes(std::span{vertices}));
    append(std::as_bytes(std::span{&identity, 1}));
    return glb;
}

inline constexpr std::string_view k_skinned_triangle =
    R"("POSITION":0,"TEXCOORD_0":1,"JOINTS_0":2,"WEIGHTS_0":3)"; // the accessors of triangle_glb()

// `rest`: nodes, materials and so on. Mesh 0 is the triangle with material 0; accessor 4 is the matrix.
[[nodiscard]] inline std::vector<std::byte> triangle_glb(std::string_view rest,
                                                         std::string_view attributes = k_skinned_triangle) {
    return make_glb(std::format(
        R"({{"asset":{{"version":"2.0"}},"scenes":[{{"nodes":[0]}}],"buffers":[{{"byteLength":184}}],
            "bufferViews":[{{"buffer":0,"byteLength":120,"byteStride":40}},
                           {{"buffer":0,"byteOffset":120,"byteLength":64}}],
            "accessors":[{{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}},
                         {{"bufferView":0,"byteOffset":12,"componentType":5126,"count":3,"type":"VEC2"}},
                         {{"bufferView":0,"byteOffset":20,"componentType":5121,"count":3,"type":"VEC4"}},
                         {{"bufferView":0,"byteOffset":24,"componentType":5126,"count":3,"type":"VEC4"}},
                         {{"bufferView":1,"componentType":5126,"count":1,"type":"MAT4"}}],
            "meshes":[{{"primitives":[{{"attributes":{{{}}},"material":0}}]}}],{}}})",
        attributes, rest));
}

} // namespace bytee::render::tests
