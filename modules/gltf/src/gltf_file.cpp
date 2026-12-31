#include "gltf_file.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string_view>
#include <system_error>
#include <utility>

namespace bytee::render::gltf::detail {

namespace {

constexpr std::array<std::string_view, 3> k_known_extensions{"KHR_mesh_quantization", "KHR_materials_emissive_strength",
                                                             "KHR_materials_unlit"};

core::Error invalid(std::string_view problem) {
    return core::make_error(core::ErrorCode::InvalidArgument, "glTF: {}", problem);
}

std::string_view problem_of(cgltf_result result) noexcept {
    switch (result) {
    case cgltf_result_data_too_short: return "the file ends too early";
    case cgltf_result_unknown_format: return "not a glTF file";
    case cgltf_result_invalid_json: return "broken JSON";
    case cgltf_result_legacy_gltf: return "glTF 1 is not supported";
    case cgltf_result_out_of_memory: return "out of memory";
    default: return "it breaks the glTF rules";
    }
}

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

// "data:<type>;base64,<text>"
core::Result<std::vector<std::byte>> decode_data_uri(std::string_view uri) {
    constexpr std::string_view k_marker = ";base64,";
    const std::size_t marker = uri.find(k_marker);
    if (marker == std::string_view::npos) {
        return invalid("a data URI that is not base64");
    }
    const std::string_view text = uri.substr(marker + k_marker.size());
    const std::size_t digits = std::min(text.find('='), text.size());
    std::vector<std::byte> bytes(digits * 3 / 4);
    if (bytes.empty()) {
        return bytes;
    }
    void* decoded = nullptr;
    const cgltf_options options{};
    if (cgltf_load_buffer_base64(&options, bytes.size(), text.data(), &decoded) != cgltf_result_success) {
        return invalid("a data URI with broken base64");
    }
    std::memcpy(bytes.data(), decoded, bytes.size());
    std::free(decoded); // NOLINT: cgltf's default allocator is malloc
    return bytes;
}

} // namespace

core::Result<GltfFile> GltfFile::open(const std::filesystem::path& path) {
    core::Result<std::vector<std::byte>> bytes = read_file(path);
    if (!bytes) {
        return std::move(bytes).error();
    }
    GltfFile file;
    file.bytes_ = std::move(*bytes);
    file.directory_ = path.parent_path();
    BYTEE_TRY(file.parse());
    return file;
}

core::Result<GltfFile> GltfFile::parse(std::span<const std::byte> bytes) {
    GltfFile file;
    file.bytes_.assign(bytes.begin(), bytes.end());
    BYTEE_TRY(file.parse());
    return file;
}

const cgltf_scene* GltfFile::scene() const noexcept {
    if (data_->scene != nullptr) {
        return data_->scene;
    }
    return data_->scenes_count > 0 ? data_->scenes : nullptr;
}

core::Result<std::vector<std::byte>> GltfFile::image_bytes(const cgltf_image& image) const {
    if (image.buffer_view == nullptr) {
        return image.uri != nullptr ? resolve(image.uri) : invalid("an image without data");
    }
    const auto* bytes = reinterpret_cast<const std::byte*>(cgltf_buffer_view_data(image.buffer_view));
    if (bytes == nullptr) {
        return invalid("an image without data");
    }
    return std::vector<std::byte>(bytes, bytes + image.buffer_view->size);
}

core::Result<void> GltfFile::parse() {
    const cgltf_options options{};
    cgltf_data* data = nullptr;
    if (const cgltf_result result = cgltf_parse(&options, bytes_.data(), bytes_.size(), &data);
        result != cgltf_result_success) {
        return invalid(problem_of(result));
    }
    data_.reset(data);
    BYTEE_TRY(check_extensions());
    BYTEE_TRY(load_buffers());
    if (const cgltf_result result = cgltf_validate(data); result != cgltf_result_success) {
        return invalid(problem_of(result));
    }
    return {};
}

core::Result<void> GltfFile::check_extensions() const {
    for (const char* extension : std::span{data_->extensions_required, data_->extensions_required_count}) {
        if (!std::ranges::contains(k_known_extensions, std::string_view{extension})) {
            return core::make_error(core::ErrorCode::NotSupported, "glTF: the file demands {}", extension);
        }
    }
    return {};
}

core::Result<void> GltfFile::load_buffers() {
    for (cgltf_buffer& buffer : std::span{data_->buffers, data_->buffers_count}) {
        if (buffer.uri == nullptr) { // the binary part of a .glb
            if (&buffer != data_->buffers || data_->bin == nullptr || data_->bin_size < buffer.size) {
                return invalid("a buffer without data");
            }
            buffer.data = const_cast<void*>(data_->bin); // NOLINT: cgltf's type; nobody writes
            buffer.data_free_method = cgltf_data_free_method_none;
            continue;
        }
        core::Result<std::vector<std::byte>> bytes = resolve(buffer.uri);
        if (!bytes) {
            return std::move(bytes).error();
        }
        if (bytes->size() < buffer.size) {
            return invalid("a buffer that is shorter than it says");
        }
        buffer.data = buffers_.emplace_back(std::move(*bytes)).data();
        buffer.data_free_method = cgltf_data_free_method_none;
    }
    return {};
}

core::Result<std::vector<std::byte>> GltfFile::resolve(const char* uri) const {
    if (std::string_view{uri}.starts_with("data:")) {
        return decode_data_uri(uri);
    }
    if (!directory_) {
        return core::make_error(core::ErrorCode::IoError, "glTF: '{}' is another file, unknown to a file in memory",
                                uri);
    }
    std::string path{uri};
    path.resize(cgltf_decode_uri(path.data())); // %20 and the like
    return read_file(*directory_ / std::filesystem::path{std::u8string{path.begin(), path.end()}});
}

} // namespace bytee::render::gltf::detail
