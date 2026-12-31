#include <bytee/render/detail/file.hpp>

#include <cstdint>
#include <fstream>
#include <system_error>

namespace bytee::render::detail {

core::Result<std::vector<std::byte>> read_file(const std::filesystem::path& path) {
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(path, error);
    std::ifstream stream{path, std::ios::binary};
    if (error || !stream) {
        return core::make_error(core::ErrorCode::IoError, "cannot open '{}'", path.string());
    }
    std::vector<std::byte> bytes(static_cast<std::size_t>(size));
    stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size));
    if (!stream) {
        return core::make_error(core::ErrorCode::IoError, "cannot read '{}'", path.string());
    }
    return bytes;
}

core::Result<void> write_file(const std::filesystem::path& path, std::span<const std::byte> bytes) {
    std::ofstream stream{path, std::ios::binary | std::ios::trunc};
    stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    stream.close(); // writes what is left: only now is it known to have worked
    if (!stream) {
        return core::make_error(core::ErrorCode::IoError, "cannot write '{}'", path.string());
    }
    return {};
}

} // namespace bytee::render::detail
