#pragma once

#include <bytee/core/result.hpp>

#include <utility>

namespace bytee::render::detail {

// Puts what was made into its place, or passes the error on: BYTEE_TRY(keep(place, make())).
template <class Value_>
[[nodiscard]] core::Result<void> keep(Value_& place, core::Result<Value_> made) {
    if (!made) {
        return std::move(made).error();
    }
    place = std::move(*made);
    return {};
}

} // namespace bytee::render::detail
