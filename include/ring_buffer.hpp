#pragma once

#include <atomic>
#include <array>
#include <cstddef>
#include <algorithm>

template<typename T, std::size_t N>
class RingBuffer {
private:
    static_assert(N >= 2);
    static_assert(std::atomic<std::size_t>::is_always_lock_free);

    std::array<T, N> buffer;

    alignas(64) std::atomic<std::size_t> head{0};
    alignas(64) std::atomic<std::size_t> tail{0};

    alignas(64) std::size_t cached_tail{0};
    alignas(64) std::size_t cached_head{0};

public:
    // ZERO-COPY PRODUCER

    T* reserve() {
        auto h = head.load(std::memory_order_relaxed);
        auto next = (h + 1) % N;

        if (next == cached_tail) {
            cached_tail = tail.load(std::memory_order_acquire);

            if (next == cached_tail)
                return nullptr;
        }

        return &buffer[h];
    }

    void publish() {
        auto h = head.load(std::memory_order_relaxed);

        head.store((h + 1) % N, std::memory_order_release);
    }

    // ZERO-COPY CONSUMER

    const T* peek() {
        auto t = tail.load(std::memory_order_relaxed);

        if (t == cached_head) {
            cached_head = head.load(std::memory_order_acquire);

            if (t == cached_head)
                return nullptr;
        }

        return &buffer[t];
    }

    void consume() {
        auto t = tail.load(std::memory_order_relaxed);

        tail.store((t + 1) % N, std::memory_order_release);
    }

    // ORIGINAL COPY-BASED INTERFACE

    bool push(const T& value) {
        T* slot = reserve();

        if (!slot)
            return false;

        *slot = value;
        publish();

        return true;
    }

    bool pop(T& value) {
        const T* slot = peek();

        if (!slot)
            return false;

        value = *slot;
        consume();

        return true;
    }

    // BATCH OPERATIONS

    std::size_t push_batch(const T* values,
                           std::size_t count) {
        auto h = head.load(std::memory_order_relaxed);

        auto free = (cached_tail + N - h - 1) % N;

        if (free < count) {
            cached_tail = tail.load(std::memory_order_acquire);
            free = (cached_tail + N - h - 1) % N;
        }

        auto n = std::min(count, free);

        if (n == 0)
            return 0;

        for (std::size_t i = 0; i < n; ++i)
            buffer[(h + i) % N] = values[i];

        head.store((h + n) % N, std::memory_order_release);

        return n;
    }

    std::size_t pop_batch(T* values,
                          std::size_t count) {
        auto t = tail.load(std::memory_order_relaxed);

        auto available = (cached_head + N - t) % N;

        if (available < count) {
            cached_head = head.load(std::memory_order_acquire);
            available = (cached_head + N - t) % N;
        }

        auto n = std::min(count, available);

        if (n == 0)
            return 0;

        for (std::size_t i = 0; i < n; ++i)
            values[i] = buffer[(t + i) % N];

        tail.store((t + n) % N, std::memory_order_release);

        return n;
    }
};