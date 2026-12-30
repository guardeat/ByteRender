#pragma once

// Counting heap allocations: the allocation test executables replace the global operator new (counting_allocator.cpp)
// so a test can assert that a frame allocates nothing.
//
//   bytee::tests::AllocationCounter counter;
//   renderer.draw(graph, frame, view);
//   CHECK(counter.count() == 0);

#include <concepts>
#include <cstddef>

namespace bytee::tests {

// Calls of any global operator new (every overload) made by the calling thread since it started.
[[nodiscard]] std::size_t allocations_on_this_thread() noexcept;

// Counts the calling thread's allocations from its construction on.
class AllocationCounter {
private:
    std::size_t start_ = allocations_on_this_thread();

public:
    AllocationCounter() = default;
    AllocationCounter(const AllocationCounter&) = delete;
    AllocationCounter& operator=(const AllocationCounter&) = delete;

    [[nodiscard]] std::size_t count() const noexcept { return allocations_on_this_thread() - start_; }
};

// The allocations `function` makes on the calling thread.
template <class Function_>
    requires std::invocable<Function_&>
[[nodiscard]] std::size_t allocations_of(Function_&& function) {
    const AllocationCounter counter;
    function();
    return counter.count();
}

} // namespace bytee::tests
