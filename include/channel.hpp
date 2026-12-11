#pragma once

#include "ring_buffer.hpp"
#include "process_state.hpp"

struct Channel {
    ProcessState producer;
    ProcessState consumer;

    RingBuffer<int, 1024> request;
    RingBuffer<int, 1024> response;
};