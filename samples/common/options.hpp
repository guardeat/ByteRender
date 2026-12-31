#pragma once

#include <optional>
#include <string_view>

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

} // namespace bytee::samples
