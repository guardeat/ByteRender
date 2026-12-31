#pragma once

#include <bytee/core/result.hpp>

#include <cstddef>
#include <filesystem>
#include <span>
#include <vector>

namespace bytee::render::detail {

// Whole files. Fail with IoError.
[[nodiscard]] core::Result<std::vector<std::byte>> read_file(const std::filesystem::path& path);
[[nodiscard]] core::Result<void> write_file(const std::filesystem::path& path, std::span<const std::byte> bytes);

} // namespace bytee::render::detail
