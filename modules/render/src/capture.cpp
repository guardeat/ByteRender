#include "asset_store.hpp"
#include "capture_loader.hpp"
#include "capture_writer.hpp"

#include <bytee/render/capture.hpp>
#include <bytee/render/detail/file.hpp>

#include <utility>

namespace bytee::render {

core::Result<void> save_capture(const std::filesystem::path& file, const Assets& assets, const Frame& frame,
                                std::span<const CaptureView> views) {
    const core::Result<std::vector<std::byte>> bytes = detail::write_capture(*assets.store_, frame, views);
    return bytes ? detail::write_file(file, *bytes) : core::Result<void>{bytes.error()};
}

core::Result<Capture> load_capture(Assets& assets, const std::filesystem::path& file) {
    const core::Result<std::vector<std::byte>> bytes = detail::read_file(file);
    if (!bytes) {
        return bytes.error();
    }
    detail::CaptureLoader loader{*assets.store_, *bytes};
    if (core::Result<void> loaded = loader.load(); !loaded) {
        remove_capture(assets, loader.capture());
        return std::move(loaded).error();
    }
    return std::move(loader.capture());
}

void remove_capture(Assets& assets, const Capture& capture) {
    const auto remove_all = [&assets](const auto& ids) {
        for (const auto id : ids) {
            assets.remove(id);
        }
    };
    remove_all(capture.static_groups);
    remove_all(capture.meshes);
    remove_all(capture.materials);
    remove_all(capture.textures);
    remove_all(capture.sky_textures);
}

} // namespace bytee::render
