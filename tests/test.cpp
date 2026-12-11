#include "ring_buffer.hpp"
#include <thread>
#include <cassert>
#include <iostream>

int main() {
    RingBuffer<int, 1024> queue;
    constexpr int COUNT = 1'000'000;
    // constexpr int COUNT = 10;

    std::thread producer([&] {
        for (int i = 0; i < COUNT; ++i) {
            while (!queue.push(i)) {}
        }
    });

    std::thread consumer([&] {
        for (int i = 0; i < COUNT; ++i) {
            int value;

            while (!queue.pop(value)) {}

            assert(value == i);
        }
    });

    producer.join();
    consumer.join();

    std::cout << "Passed\n";
}