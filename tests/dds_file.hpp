#pragma once

// DDS files as texture tools write them, for tests.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace bytee::render::tests {

struct DdsFile {
    std::uint32_t width = 4;
    std::uint32_t height = 4;
    std::uint32_t mip_count = 1;
    std::uint32_t four_letters = 0x30315844; // "DX10"
    std::uint32_t format = 98;               // BC7 in DXGI_FORMAT; only with "DX10"
    std::uint32_t array_size = 1;
    std::uint32_t caps = 0; // 0x200: a cube
    std::vector<std::byte> pixels;

    [[nodiscard]] std::vector<std::byte> bytes() const {
        std::array<std::uint32_t, 37> header{}; // 32 words, and 5 of the newer header
        header[0] = 0x20534444;                 // "DDS "
        header[1] = 124;
        header[3] = height;
        header[4] = width;
        header[7] = mip_count;
        header[19] = 32;
        header[20] = 4; // the format has four letters
        header[21] = four_letters;
        header[28] = caps;
        const bool is_newer = four_letters == DdsFile{}.four_letters;
        header[32] = format;
        header[33] = 3; // two dimensions
        header[35] = array_size;
        const auto words = std::as_bytes(std::span{header}.first(is_newer ? 37u : 32u));
        std::vector<std::byte> file{words.begin(), words.end()};
        file.insert(file.end(), pixels.begin(), pixels.end());
        return file;
    }
};

} // namespace bytee::render::tests
