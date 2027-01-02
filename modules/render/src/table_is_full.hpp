#pragma once

#include <bytee/core/result.hpp>

#include <cstdint>
#include <string_view>

namespace bytee::render::detail {

// What adding to a table of Assets fails with. `kind`: of what there are `capacity` already (AssetLimits).
[[nodiscard]] inline core::Error table_is_full(std::string_view kind, std::string_view name, std::uint32_t capacity) {
    return core::make_error(core::ErrorCode::LimitExceeded, "{} '{}': there is no room for more than {}", kind, name,
                            capacity);
}

} // namespace bytee::render::detail
