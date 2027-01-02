#include "texture_format.hpp"

#include <bytee/render/dds.hpp>

#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <type_traits>

namespace bytee::render {

namespace {

constexpr std::uint32_t four_letters(const char (&text)[5]) noexcept {
    std::uint32_t code = 0;
    for (std::uint32_t i = 0; i < 4; ++i) {
        code |= std::uint32_t{static_cast<unsigned char>(text[i])} << (8 * i);
    }
    return code;
}

// The layout of the file, as Microsoft documents it.
struct DdsHeader {
    struct PixelFormat {
        std::uint32_t size = 0;
        std::uint32_t flags = 0;
        std::uint32_t four_letters = 0;
        std::array<std::uint32_t, 5> channels{};
    };
    std::uint32_t magic = 0;
    std::uint32_t size = 0;
    std::uint32_t flags = 0;
    std::uint32_t height = 0;
    std::uint32_t width = 0;
    std::uint32_t pitch = 0;
    std::uint32_t depth = 0;
    std::uint32_t mip_count = 0; // 0 also means 1
    std::array<std::uint32_t, 11> unused{};
    PixelFormat format;
    std::array<std::uint32_t, 5> caps{}; // caps[1]: whether it is a cube or a volume
};
static_assert(sizeof(DdsHeader) == 128);

struct DdsHeader10 { // follows in newer files
    std::uint32_t format = 0;
    std::uint32_t dimension = 0;
    std::uint32_t flags = 0;
    std::uint32_t array_size = 0;
    std::uint32_t flags2 = 0;
};
static_assert(sizeof(DdsHeader10) == 20);

constexpr std::uint32_t k_magic = four_letters("DDS ");
constexpr std::uint32_t k_newer = four_letters("DX10");
constexpr std::uint32_t k_header_size = sizeof(DdsHeader) - sizeof(DdsHeader::magic);
constexpr std::uint32_t k_cube_or_volume = 0x200 | 0x200000;
constexpr std::uint32_t k_cube = 0x4; // of DdsHeader10::flags
constexpr std::uint32_t k_two_dimensions = 3;

std::optional<TextureFormat> format_of_letters(std::uint32_t code) noexcept {
    switch (code) {
    case four_letters("DXT1"): return TextureFormat::Bc1;
    case four_letters("DXT5"): return TextureFormat::Bc3;
    case four_letters("ATI2"):
    case four_letters("BC5U"): return TextureFormat::Bc5;
    default: return std::nullopt;
    }
}

std::optional<TextureFormat> format_of_number(std::uint32_t number) noexcept { // DXGI_FORMAT, each as plain and as sRGB
    switch (number) {
    case 28:
    case 29: return TextureFormat::Rgba8;
    case 71:
    case 72: return TextureFormat::Bc1;
    case 77:
    case 78: return TextureFormat::Bc3;
    case 83: return TextureFormat::Bc5;
    case 98:
    case 99: return TextureFormat::Bc7;
    default: return std::nullopt;
    }
}

// Takes the next header off `rest`.
template <class Header_>
    requires std::is_trivially_copyable_v<Header_>
bool take(std::span<const std::byte>& rest, Header_& header) noexcept {
    if (rest.size() < sizeof(Header_)) {
        return false;
    }
    std::memcpy(&header, rest.data(), sizeof(Header_));
    rest = rest.subspan(sizeof(Header_));
    return true;
}

core::Error broken() {
    return core::make_error(core::ErrorCode::InvalidArgument, "read_dds: this is not a DDS file, or a broken one");
}

} // namespace

core::Result<TextureDesc> read_dds(std::span<const std::byte> file, TextureContent content) {
    DdsHeader header;
    if (!take(file, header) || header.magic != k_magic || header.size != k_header_size) {
        return broken();
    }
    std::optional<TextureFormat> format = format_of_letters(header.format.four_letters);
    bool is_flat = (header.caps[1] & k_cube_or_volume) == 0;
    if (header.format.four_letters == k_newer) {
        DdsHeader10 newer;
        if (!take(file, newer)) {
            return broken();
        }
        format = format_of_number(newer.format);
        is_flat =
            is_flat && newer.dimension == k_two_dimensions && newer.array_size <= 1 && (newer.flags & k_cube) == 0;
    }
    if (!format || !is_flat) {
        return core::make_error(core::ErrorCode::NotSupported, "read_dds: {}",
                                is_flat ? "its format is not RGBA8, BC1, BC3, BC5 or BC7"
                                        : "it is not a single picture");
    }
    TextureDesc desc{.width = header.width,
                     .height = header.height,
                     .content = content,
                     .format = *format,
                     .mip_count = header.mip_count == 0 ? 1 : header.mip_count};
    const std::optional<std::uint64_t> size = detail::pixels_size(desc);
    if (!size || file.size() < *size) {
        return broken();
    }
    desc.pixels = file.first(static_cast<std::size_t>(*size));
    return desc;
}

} // namespace bytee::render
