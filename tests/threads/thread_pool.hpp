#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <thread>
#include <vector>

namespace bytee::render::tests {

// The simplest thing that is ParallelLoops, for tests and benchmarks: programs bring their own, such as ByteRuntime's
// JobPool. One loop at a time.
class ThreadPool {
private:
    std::function<void(std::size_t, std::size_t)> function_;
    std::size_t count_ = 0;
    std::size_t range_size_ = 1;
    std::atomic<std::size_t> next_ = 0;
    std::atomic<std::uint32_t> loop_ = 0; // grows with each: threads wait for it to change
    std::atomic<std::uint32_t> busy_ = 0; // threads that are not done with the loop
    std::atomic<bool> ends_ = false;
    std::vector<std::thread> threads_;

public:
    // `thread_count`: besides the one that calls.
    explicit ThreadPool(std::uint32_t thread_count) {
        for (std::uint32_t i = 0; i < thread_count; ++i) {
            threads_.emplace_back([this] { work(); });
        }
    }
    ~ThreadPool() {
        ends_ = true;
        ++loop_;
        loop_.notify_all();
        for (std::thread& thread : threads_) {
            thread.join();
        }
    }
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    template <class Function_>
    void parallel_for(std::size_t count, std::size_t range_size, Function_ function) {
        function_ = std::ref(function); // small enough not to be allocated
        count_ = count;
        range_size_ = range_size;
        next_ = 0;
        busy_ = static_cast<std::uint32_t>(threads_.size());
        ++loop_;
        loop_.notify_all();
        take_ranges();
        for (std::uint32_t busy = busy_; busy != 0; busy = busy_) {
            busy_.wait(busy);
        }
    }

private:
    void take_ranges() {
        for (std::size_t begin = next_.fetch_add(range_size_); begin < count_; begin = next_.fetch_add(range_size_)) {
            function_(begin, begin + range_size_ < count_ ? begin + range_size_ : count_);
        }
    }
    void work() {
        for (std::uint32_t seen = 0;;) {
            loop_.wait(seen);
            ++seen; // every thread takes part in every loop: none can be missed
            if (ends_) {
                return;
            }
            take_ranges();
            if (--busy_ == 0) {
                busy_.notify_one();
            }
        }
    }
};

} // namespace bytee::render::tests
