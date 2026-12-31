#pragma once

#include <bytee/core/result.hpp>
#include <bytee/render/capture.hpp>

#include <cstddef>
#include <span>
#include <vector>

namespace bytee::render::detail {

class AssetStore;

// The contents of a capture file.
[[nodiscard]] core::Result<std::vector<std::byte>> write_capture(const AssetStore& store, const Frame& frame,
                                                                 std::span<const CaptureView> views);

} // namespace bytee::render::detail
