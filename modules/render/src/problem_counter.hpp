#pragma once

#include <bytee/render/report.hpp>

#include <algorithm>
#include <cstdint>
#include <vector>

namespace bytee::render::detail {

// Adds objects to the problems of a report. `tag`: of the first.
inline void count_problem(std::vector<Problem>& problems, ProblemKind kind, std::uint64_t tag,
                          std::uint32_t count = 1) {
    const auto found = std::ranges::find(problems, kind, &Problem::kind);
    if (found != problems.end()) {
        found->count += count;
    } else {
        problems.push_back({.kind = kind, .count = count, .first_tag = tag});
    }
}

} // namespace bytee::render::detail
