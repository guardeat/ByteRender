#include "upload_buffer.hpp"

#include <algorithm>
#include <utility>

namespace bytee::render::detail {

namespace {
constexpr std::uint64_t k_min_capacity = 4096;
} // namespace

core::Result<std::uint64_t> UploadBuffer::write(gpu::Device& device, std::string_view name,
                                                std::span<const std::byte> data) {
    if (data.empty()) {
        return std::uint64_t{0};
    }
    if (data.size() > capacity_) {
        const std::uint64_t capacity = std::max({k_min_capacity, std::uint64_t{data.size()}, capacity_ * 2});
        core::Result<gpu::Buffer> buffer = device.create_buffer({.size = capacity,
                                                                 .usage = gpu::BufferUsage::Storage,
                                                                 .memory = gpu::MemoryLocation::Upload,
                                                                 .debug_name = name});
        if (!buffer) {
            return std::move(buffer).error();
        }
        buffer_ = std::move(*buffer);
        address_ = device.info(buffer_).device_address;
        capacity_ = capacity;
    }
    BYTEE_TRY(device.write(buffer_, 0, data));
    return address_;
}

} // namespace bytee::render::detail
