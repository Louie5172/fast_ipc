#pragma once

#include <atomic>
#include <array>
#include <cstddef>
#include <type_traits>

template<typename T, std::size_t N>
class MPMCQueue {
private:
    static_assert(N >= 2);
    static_assert((N & (N - 1)) == 0);
    static_assert(std::is_trivially_copyable_v<T>);
    static_assert(std::is_nothrow_copy_assignable_v<T>);
    static_assert(std::atomic<std::size_t>::is_always_lock_free);

    struct Slot {
        std::atomic<std::size_t> sequence;
        T data;
    };

    std::array<Slot, N> buffer;

    alignas(64) std::atomic<std::size_t> head{0};
    alignas(64) std::atomic<std::size_t> tail{0};

public:
    MPMCQueue() {
        for (std::size_t i = 0; i < N; ++i) {
            buffer[i].sequence.store(
                i, std::memory_order_relaxed
            );
        }
    }

    bool push(const T& value) {
        std::size_t pos =
            head.load(std::memory_order_relaxed);

        Slot* slot; // pos is avaliable, post + 1 is ready for consumer, pos + N is released for next gen

        while (true) {
            slot = &buffer[pos & (N - 1)]; // this is equiv to modulo if N is a power of 2.

            auto seq = slot->sequence.load(
                std::memory_order_acquire
            );

            using Signed = std::make_signed_t<std::size_t>;
            auto diff = static_cast<Signed>(seq - pos); // can ceck where we are up to

            if (diff == 0) {
                if (head.compare_exchange_weak(
                        pos,
                        pos + 1,
                        std::memory_order_relaxed)) {
                    break;
                }
            } else if (diff < 0) { // we gotta have that the thing we are pushing is avaliable for release
                return false;
            } else {
                pos = head.load(std::memory_order_relaxed); // we get the current val since the old one did not work
            }
        }

        slot->data = value; // copy now

        slot->sequence.store( // avaliable for the consumer now
            pos + 1, std::memory_order_release
        );

        return true;
    }

    bool pop(T& value) {
        std::size_t pos =
            tail.load(std::memory_order_relaxed);

        Slot* slot;

        while (true) {
            slot = &buffer[pos & (N - 1)];

            auto seq = slot->sequence.load(
                std::memory_order_acquire
            );

            using Signed = std::make_signed_t<std::size_t>;
            auto diff = static_cast<Signed>(seq - (pos + 1));

            if (diff == 0) {
                if (tail.compare_exchange_weak(
                        pos,
                        pos + 1,
                        std::memory_order_relaxed)) {
                    break;
                }
            } else if (diff < 0) {
                return false;
            } else {
                pos = tail.load(std::memory_order_relaxed);
            }
        }

        value = slot->data;

        slot->sequence.store(
            pos + N, std::memory_order_release
        ); // consumed

        return true;
    }
};