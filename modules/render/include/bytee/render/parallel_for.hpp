#pragma once

#include <concepts>
#include <cstddef>
#include <memory>
#include <type_traits>

namespace bytee::render {

// `jobs.parallel_for(count, range_size, function)` calls `function(begin, end)` for ranges of at most `range_size` that
// cover [0, count) once, on any threads, and returns when all are done. ByteRuntime's JobPool is one.
template <class Jobs_>
concept ParallelLoops = requires(Jobs_& jobs, std::size_t count, void (*function)(std::size_t, std::size_t)) {
    jobs.parallel_for(count, count, function);
};

// Refers to the caller's threads: this library has none of its own. Made from anything that is ParallelLoops, which
// must outlive it; without one, loops run where they are called.
class ParallelFor {
private:
    using Body = void (*)(void* function, std::size_t begin, std::size_t end);
    using Run = void (*)(void* jobs, std::size_t count, std::size_t range_size, void* function, Body body);

    void* jobs_ = nullptr;
    Run run_ = nullptr;

public:
    ParallelFor() noexcept = default;
    template <ParallelLoops Jobs_>
        requires(!std::same_as<std::remove_const_t<Jobs_>, ParallelFor> && !std::is_const_v<Jobs_>)
    ParallelFor(Jobs_& jobs) noexcept // NOLINT: on purpose, to be passed as they are
        : jobs_(std::addressof(jobs))
        , run_([](void* target, std::size_t count, std::size_t range_size, void* function, Body body) {
            static_cast<Jobs_*>(target)->parallel_for(
                count, range_size, [=](std::size_t begin, std::size_t end) { body(function, begin, end); });
        }) {}

    [[nodiscard]] bool has_threads() const noexcept { return run_ != nullptr; }

    template <std::invocable<std::size_t, std::size_t> Function_>
    void operator()(std::size_t count, std::size_t range_size, Function_ function) const {
        if (run_ == nullptr || count <= range_size) {
            if (count > 0) {
                function(std::size_t{0}, count);
            }
            return;
        }
        run_(jobs_, count, range_size, std::addressof(function),
             [](void* target, std::size_t begin, std::size_t end) { (*static_cast<Function_*>(target))(begin, end); });
    }
};

} // namespace bytee::render
