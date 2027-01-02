// DDS files, without a GPU.

#include "dds_file.hpp"

#include <bytee/render/dds.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <span>
#include <vector>

namespace core = bytee::core;
namespace render = bytee::render;
using bytee::render::tests::DdsFile;
using render::TextureContent;
using render::TextureFormat;

namespace {

core::ErrorCode error_of(const DdsFile& file) {
    const std::vector<std::byte> bytes = file.bytes();
    const auto read = render::read_dds(bytes, TextureContent::Color);
    REQUIRE_FALSE(read.has_value());
    return read.error().code();
}

} // namespace

TEST_CASE("A DDS file is described as it is, without copying") {
    const DdsFile file{.width = 8, .height = 4, .mip_count = 4, .pixels = std::vector<std::byte>(32 + 16 + 16 + 16)};
    const std::vector<std::byte> bytes = file.bytes();
    const auto texture = render::read_dds(bytes, TextureContent::Data);
    REQUIRE(texture.has_value());
    CHECK(texture->width == 8);
    CHECK(texture->height == 4);
    CHECK(texture->mip_count == 4);
    CHECK(texture->format == TextureFormat::Bc7);
    CHECK(texture->content == TextureContent::Data);
    CHECK(texture->pixels.data() == bytes.data() + 148);
    CHECK(texture->pixels.size() == 80);
}

TEST_CASE("Old and new names of formats") {
    struct Case {
        DdsFile file;
        TextureFormat format = TextureFormat::Rgba8;
    };
    const std::array cases{
        Case{.file = {.four_letters = 0x31545844}, .format = TextureFormat::Bc1}, // "DXT1"
        Case{.file = {.four_letters = 0x35545844}, .format = TextureFormat::Bc3}, // "DXT5"
        Case{.file = {.four_letters = 0x32495441}, .format = TextureFormat::Bc5}, // "ATI2"
        Case{.file = {.format = 29}, .format = TextureFormat::Rgba8},
        Case{.file = {.format = 71}, .format = TextureFormat::Bc1},
        Case{.file = {.format = 78}, .format = TextureFormat::Bc3},
        Case{.file = {.format = 83}, .format = TextureFormat::Bc5},
        Case{.file = {.format = 99}, .format = TextureFormat::Bc7},
    };
    for (Case test : cases) {
        test.file.pixels.resize(64);
        test.file.mip_count = 0; // also means one
        const std::vector<std::byte> bytes = test.file.bytes();
        const auto texture = render::read_dds(bytes, TextureContent::Data);
        REQUIRE(texture.has_value());
        CHECK(texture->format == test.format);
        CHECK(texture->mip_count == 1);
    }
}

TEST_CASE("What is not a picture we know is refused") {
    const std::vector<std::byte> pixels(1024);
    CHECK(error_of({.four_letters = 0x33545844, .pixels = pixels}) == core::ErrorCode::NotSupported); // "DXT3"
    CHECK(error_of({.format = 95, .pixels = pixels}) == core::ErrorCode::NotSupported);               // BC6H
    CHECK(error_of({.array_size = 2, .pixels = pixels}) == core::ErrorCode::NotSupported);
    CHECK(error_of({.caps = 0x200, .pixels = pixels}) == core::ErrorCode::NotSupported); // a cube
    CHECK(error_of({.width = 0, .pixels = pixels}) == core::ErrorCode::InvalidArgument);
    CHECK(error_of({.mip_count = 9, .pixels = pixels}) == core::ErrorCode::InvalidArgument);
    CHECK(error_of({.width = 0xFFFFFFFF, .height = 0xFFFFFFFF, .pixels = pixels}) == core::ErrorCode::InvalidArgument);
}

TEST_CASE("Broken files are refused, and nothing is read beyond their end") {
    const std::vector<std::byte> good = DdsFile{.pixels = std::vector<std::byte>(16)}.bytes();
    REQUIRE(render::read_dds(good, TextureContent::Color).has_value());
    for (std::size_t size = 0; size < good.size(); ++size) {
        const std::vector<std::byte> cut{good.begin(), good.begin() + static_cast<std::ptrdiff_t>(size)};
        CHECK_FALSE(render::read_dds(cut, TextureContent::Color).has_value());
    }
    std::mt19937 random{4}; // NOLINT: the same numbers every time
    for (int i = 0; i < 2000; ++i) {
        std::vector<std::byte> changed = good;
        changed[random() % changed.size()] = static_cast<std::byte>(random() & 0xFF);
        if (const auto texture = render::read_dds(changed, TextureContent::Color)) {
            CHECK(texture->pixels.data() + texture->pixels.size() <= changed.data() + changed.size());
        }
    }
}
