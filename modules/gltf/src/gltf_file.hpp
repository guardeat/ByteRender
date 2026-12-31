#pragma once

#include <bytee/core/result.hpp>

#include <cgltf.h>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace bytee::render::gltf::detail {

// A parsed file with everything it refers to, except images.
class GltfFile {
private:
    struct DataDeleter {
        void operator()(cgltf_data* data) const noexcept { cgltf_free(data); }
    };

    std::vector<std::byte> bytes_; // data_ points into them
    std::vector<std::vector<std::byte>> buffers_;
    std::optional<std::filesystem::path> directory_; // what URIs start from
    std::unique_ptr<cgltf_data, DataDeleter> data_;

public:
    [[nodiscard]] static core::Result<GltfFile> open(const std::filesystem::path& path);
    [[nodiscard]] static core::Result<GltfFile> parse(std::span<const std::byte> bytes);

    [[nodiscard]] const cgltf_data& data() const noexcept { return *data_; }
    // The scene the file wants to be shown, or its first.
    [[nodiscard]] const cgltf_scene* scene() const noexcept;
    [[nodiscard]] core::Result<std::vector<std::byte>> image_bytes(const cgltf_image& image) const;

private:
    [[nodiscard]] core::Result<void> parse();
    [[nodiscard]] core::Result<void> check_extensions() const;
    [[nodiscard]] core::Result<void> load_buffers();
    [[nodiscard]] core::Result<std::vector<std::byte>> resolve(const char* uri) const; // data in it, or a file
};

} // namespace bytee::render::gltf::detail
