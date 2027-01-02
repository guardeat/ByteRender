// Files whose sizes are lies. No GPU.

#include "glb.hpp"
#include "gltf_file.hpp"

#include <bytee/core/result.hpp>

#include <doctest/doctest.h>

#include <format>
#include <optional>
#include <string>
#include <string_view>

namespace core = bytee::core;
namespace detail = bytee::render::gltf::detail;
using bytee::render::tests::make_glb;

namespace {

// Nothing: the file is fine. View 0 is the whole buffer, 184 bytes; view 1 is `view`.
std::optional<core::ErrorCode> problem_with(std::string_view accessor,
                                            std::string_view view = R"("buffer":0,"byteLength":4)") {
    const auto file =
        detail::GltfFile::parse(make_glb(std::format(R"({{"asset":{{"version":"2.0"}},"buffers":[{{"byteLength":184}}],
                         "bufferViews":[{{"buffer":0,"byteLength":184}},{{{}}}],"accessors":[{{{}}}]}})",
                                                     view, accessor)));
    return file ? std::nullopt : std::optional{file.error().code()};
}

// The same as the only indices of a mesh, which cgltf reads while it validates them.
std::optional<core::ErrorCode> problem_with_indices(std::string_view accessor) {
    const auto file =
        detail::GltfFile::parse(make_glb(std::format(R"({{"asset":{{"version":"2.0"}},"buffers":[{{"byteLength":184}}],
                                  "bufferViews":[{{"buffer":0,"byteLength":184}}],
                                  "accessors":[{{"componentType":5126,"count":3,"type":"VEC3"}},{{{}}}],
                                  "meshes":[{{"primitives":[{{"attributes":{{"POSITION":0}},"indices":1}}]}}]}})",
                                                     accessor)));
    return file ? std::nullopt : std::optional{file.error().code()};
}

} // namespace

TEST_CASE("Accessors may use their buffer view to its last byte, not beyond") {
    CHECK(problem_with(R"("bufferView":0,"componentType":5126,"count":46,"type":"SCALAR")") == std::nullopt);
    CHECK(problem_with(R"("bufferView":0,"componentType":5126,"count":47,"type":"SCALAR")") ==
          core::ErrorCode::InvalidArgument);
    CHECK(problem_with(R"("bufferView":0,"byteOffset":180,"componentType":5126,"count":1,"type":"SCALAR")") ==
          std::nullopt);
    CHECK(problem_with(R"("bufferView":0,"byteOffset":184,"componentType":5126,"count":1,"type":"SCALAR")") ==
          core::ErrorCode::InvalidArgument);
}

TEST_CASE("Sizes that overflow 64 bits are refused before anything is read") {
    // 4 * 2^62 bytes: 0, for who multiplies.
    CHECK(problem_with_indices(R"("bufferView":0,"componentType":5125,"count":4611686018427387905,"type":"SCALAR")") ==
          core::ErrorCode::InvalidArgument);
    CHECK(problem_with(R"("bufferView":1,"componentType":5126,"count":3,"type":"SCALAR")",
                       R"("buffer":0,"byteLength":184,"byteStride":9223372036854775804)") ==
          core::ErrorCode::InvalidArgument);
}

TEST_CASE("Accessors without data are zeros, but not any number of them") {
    CHECK(problem_with(R"("componentType":5126,"count":1000,"type":"VEC3")") == std::nullopt);
    CHECK(problem_with(R"("componentType":5126,"count":1000000000000000000,"type":"VEC3")") ==
          core::ErrorCode::InvalidArgument);
}

TEST_CASE("Sparse accessors are checked before their indices are read") {
    const auto sparse = [](std::string_view count, int indices_view) {
        return std::format(R"("componentType":5126,"count":1000,"type":"SCALAR","sparse":{{"count":{},
                               "indices":{{"bufferView":{},"componentType":5121}},"values":{{"bufferView":0}}}})",
                           count, indices_view);
    };
    CHECK(problem_with(sparse("4", 1)) == std::nullopt);
    CHECK(problem_with(sparse("5", 1)) == core::ErrorCode::InvalidArgument);
    CHECK(problem_with(sparse("4611686018427387904", 1)) == core::ErrorCode::InvalidArgument);
    // The view is long enough, but begins far behind the buffer.
    CHECK(problem_with(sparse("4", 1), R"("buffer":0,"byteOffset":1000000000000,"byteLength":4)") ==
          core::ErrorCode::InvalidArgument);
}

TEST_CASE("Numbers that are not aligned are refused: reading them is undefined") {
    CHECK(problem_with(R"("bufferView":0,"byteOffset":2,"componentType":5126,"count":1,"type":"SCALAR")") ==
          core::ErrorCode::InvalidArgument);
    CHECK(problem_with(R"("bufferView":0,"byteOffset":2,"componentType":5123,"count":1,"type":"SCALAR")") ==
          std::nullopt);
}
