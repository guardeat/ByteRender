#pragma once

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace bytee::render::gltf::detail {

// Remembers what a file has and the renderer does not, each once.
inline void leave_out(std::vector<std::string>& left_out, std::string_view what) {
    if (!std::ranges::contains(left_out, what)) {
        left_out.emplace_back(what);
    }
}

} // namespace bytee::render::gltf::detail
