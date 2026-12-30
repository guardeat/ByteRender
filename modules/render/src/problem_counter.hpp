#pragma once

#include <bytee/render/report.hpp>

#include <algorithm>
#include <cstdint>
#include <vector>

namespace bytee::render::detail {

// Adds one more object to the problems of a report.
inline void count_problem(std::vector<Problem>& problems, ProblemKind kind, std::uint64_t tag) {
    const auto found = std::ranges::find(problems, kind, &Problem::kind);
    if (found != problems.end()) {
        ++found->count;
    } else {
        problems.push_back({.kind = kind, .count = 1, .first_tag = tag});
    }
}

} // namespace bytee::render::detail
