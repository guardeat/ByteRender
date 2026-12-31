#pragma once

#include "capture_format.hpp"

#include <bytee/core/result.hpp>
#include <bytee/render/capture.hpp>

#include <cstddef>
#include <span>

namespace bytee::render::detail {

class AssetStore;

// Reads the contents of a capture file and adds its assets, one by one.
class CaptureLoader {
private:
    AssetStore& store_;
    CaptureIds ids_;
    CaptureReader reader_;
    Capture capture_;

public:
    CaptureLoader(AssetStore& store, std::span<const std::byte> bytes) noexcept
        : store_(store)
        , reader_(bytes, ids_) {}

    [[nodiscard]] core::Result<void> load();
    // Everything that was added, also if load() failed.
    [[nodiscard]] Capture& capture() noexcept { return capture_; }

private:
    template <class Value_, class Id_, class Add_>
    [[nodiscard]] core::Result<void> load_all(std::vector<Id_>& added, Add_ add);
    [[nodiscard]] core::Result<void> load_assets();
    [[nodiscard]] core::Result<void> load_frame();
};

} // namespace bytee::render::detail
