// Replacements for every global operator new and delete that count allocations per thread and forward to the C
// allocator. Linked only into the allocation test executables.
//
// The counter is thread local (test-only state, not library state), so other threads' allocations never show up in a
// thread's count. Under the sanitizers the replacements still take effect: the sanitizer runtime intercepts malloc /
// free below them, and each delete frees with the function matching its new (the "counting works" test checks that the
// replacements are the ones called).

#include "allocation/allocation_counter.hpp"

#include <cstddef>
#include <cstdlib>
#include <new>

namespace {

thread_local std::size_t t_allocations = 0;

void* allocate(std::size_t size) noexcept {
    ++t_allocations;
    return std::malloc(size == 0 ? 1 : size);
}

void* allocate_aligned(std::size_t size, std::align_val_t alignment) noexcept {
    ++t_allocations;
    const auto align = static_cast<std::size_t>(alignment);
#if defined(_MSC_VER)
    return _aligned_malloc(size == 0 ? 1 : size, align);
#else
    // aligned_alloc wants a nonzero size that is a multiple of the alignment.
    const std::size_t rounded = (size + align - 1) / align * align;
    return std::aligned_alloc(align, rounded == 0 ? align : rounded);
#endif
}

void release(void* pointer) noexcept {
    std::free(pointer);
}

void release_aligned(void* pointer) noexcept {
#if defined(_MSC_VER)
    _aligned_free(pointer);
#else
    std::free(pointer);
#endif
}

void* allocate_or_throw(std::size_t size) {
    void* pointer = allocate(size);
    if (pointer == nullptr) {
        throw std::bad_alloc{};
    }
    return pointer;
}

void* allocate_aligned_or_throw(std::size_t size, std::align_val_t alignment) {
    void* pointer = allocate_aligned(size, alignment);
    if (pointer == nullptr) {
        throw std::bad_alloc{};
    }
    return pointer;
}

} // namespace

std::size_t bytee::tests::allocations_on_this_thread() noexcept {
    return t_allocations;
}

// The full set of replaceable allocation functions (C++17 and later).

void* operator new(std::size_t size) {
    return allocate_or_throw(size);
}
void* operator new[](std::size_t size) {
    return allocate_or_throw(size);
}
void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    return allocate(size);
}
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept {
    return allocate(size);
}
void* operator new(std::size_t size, std::align_val_t alignment) {
    return allocate_aligned_or_throw(size, alignment);
}
void* operator new[](std::size_t size, std::align_val_t alignment) {
    return allocate_aligned_or_throw(size, alignment);
}
void* operator new(std::size_t size, std::align_val_t alignment, const std::nothrow_t&) noexcept {
    return allocate_aligned(size, alignment);
}
void* operator new[](std::size_t size, std::align_val_t alignment, const std::nothrow_t&) noexcept {
    return allocate_aligned(size, alignment);
}

void operator delete(void* pointer) noexcept {
    release(pointer);
}
void operator delete[](void* pointer) noexcept {
    release(pointer);
}
void operator delete(void* pointer, std::size_t) noexcept {
    release(pointer);
}
void operator delete[](void* pointer, std::size_t) noexcept {
    release(pointer);
}
void operator delete(void* pointer, const std::nothrow_t&) noexcept {
    release(pointer);
}
void operator delete[](void* pointer, const std::nothrow_t&) noexcept {
    release(pointer);
}
void operator delete(void* pointer, std::align_val_t) noexcept {
    release_aligned(pointer);
}
void operator delete[](void* pointer, std::align_val_t) noexcept {
    release_aligned(pointer);
}
void operator delete(void* pointer, std::size_t, std::align_val_t) noexcept {
    release_aligned(pointer);
}
void operator delete[](void* pointer, std::size_t, std::align_val_t) noexcept {
    release_aligned(pointer);
}
void operator delete(void* pointer, std::align_val_t, const std::nothrow_t&) noexcept {
    release_aligned(pointer);
}
void operator delete[](void* pointer, std::align_val_t, const std::nothrow_t&) noexcept {
    release_aligned(pointer);
}
