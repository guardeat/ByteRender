#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

namespace bytee::render::detail {

// The two directions have the same functions, so that one description of a format serves both: see
// capture_format.hpp. Values are stored as they lie in memory.
class ByteWriter {
private:
    std::vector<std::byte> bytes_;

public:
    template <class Value_>
        requires std::is_trivially_copyable_v<Value_>
    void value(const Value_& value) {
        const auto bytes = std::as_bytes(std::span{&value, 1});
        bytes_.insert(bytes_.end(), bytes.begin(), bytes.end());
    }
    template <class Value_>
        requires std::is_trivially_copyable_v<Value_>
    void list(const std::vector<Value_>& values) {
        value(static_cast<std::uint64_t>(values.size()));
        const auto bytes = std::as_bytes(std::span{values});
        bytes_.insert(bytes_.end(), bytes.begin(), bytes.end());
    }

    [[nodiscard]] static constexpr bool failed() noexcept { return false; }
    [[nodiscard]] std::vector<std::byte> take() && noexcept { return std::move(bytes_); }
};

// Once something is missing or wrong, everything read is zero: check failed() at the end, and before believing a count.
class ByteReader {
private:
    std::span<const std::byte> bytes_; // what is left
    bool failed_ = false;

public:
    explicit ByteReader(std::span<const std::byte> bytes) noexcept
        : bytes_(bytes) {}

    template <class Value_>
        requires std::is_trivially_copyable_v<Value_>
    void value(Value_& value) noexcept {
        value = {};
        read(std::as_writable_bytes(std::span{&value, 1}));
    }
    template <class Value_>
        requires std::is_trivially_copyable_v<Value_>
    void list(std::vector<Value_>& values) {
        std::uint64_t count = 0;
        value(count);
        values.clear();
        if (count > bytes_.size() / sizeof(Value_)) {
            fail();
            return;
        }
        values.resize(static_cast<std::size_t>(count));
        read(std::as_writable_bytes(std::span{values}));
    }

    void fail() noexcept {
        failed_ = true;
        bytes_ = {};
    }
    [[nodiscard]] bool failed() const noexcept { return failed_; }
    [[nodiscard]] bool at_end() const noexcept { return bytes_.empty(); }

private:
    void read(std::span<std::byte> target) noexcept {
        if (target.size() > bytes_.size()) {
            fail();
            return;
        }
        if (!target.empty()) {
            std::memcpy(target.data(), bytes_.data(), target.size());
            bytes_ = bytes_.subspan(target.size());
        }
    }
};

} // namespace bytee::render::detail
