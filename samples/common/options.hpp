#pragma once

#include <bytee/core/result.hpp>

#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>

namespace bytee::samples {

// The value after `name` on the command line, where names and values take turns.
[[nodiscard]] inline std::optional<std::string_view> find_option(int argc, char** argv, std::string_view name) {
    for (int i = 1; i + 1 < argc; i += 2) {
        if (name == argv[i]) {
            return argv[i + 1];
        }
    }
    return std::nullopt;
}

// The same for a number, which cannot be negative. Fails with InvalidArgument if the value is anything else.
template <class Number_>
    requires std::is_arithmetic_v<Number_>
[[nodiscard]] core::Result<std::optional<Number_>> find_number(int argc, char** argv, std::string_view name) {
    const std::optional<std::string_view> text = find_option(argc, argv, name);
    if (!text) {
        return std::optional<Number_>{};
    }
    // Not std::from_chars: for floats, macOS has it only since version 26.
    std::istringstream stream{std::string{*text}};
    Number_ number{};
    if (text->starts_with('-') || !(stream >> number) || !stream.eof()) {
        return core::make_error(core::ErrorCode::InvalidArgument, "{} needs a number, not '{}'", name, *text);
    }
    return std::optional<Number_>{number};
}

} // namespace bytee::samples
