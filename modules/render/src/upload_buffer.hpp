#pragma once

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>

namespace bytee::render::detail {

// Data written by the CPU once per frame. Grows when it must and then stays as large. There is one per frame in flight:
// the GPU may still read the others.
class UploadBuffer {
private:
    gpu::Buffer buffer_;
    std::uint64_t address_ = 0;
    std::uint64_t capacity_ = 0;

public:
    // Replaces the contents and returns where the GPU finds them (0 for no data).
    [[nodiscard]] core::Result<std::uint64_t> write(gpu::Device& device, std::string_view name,
                                                    std::span<const std::byte> data);
    template <class Value_>
        requires std::is_trivially_copyable_v<Value_>
    [[nodiscard]] core::Result<std::uint64_t> write(gpu::Device& device, std::string_view name,
                                                    std::span<const Value_> values) {
        return write(device, name, std::as_bytes(values));
    }
};

} // namespace bytee::render::detail
