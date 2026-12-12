#pragma once

#include "mpmc_queue.hpp"
#include "protocol.hpp"
#include <atomic>
#include <array>

constexpr std::size_t MAX_CLIENTS = 16;

struct ClientSlot {
    alignas(64) std::atomic<bool> active{false};

    MPMCQueue<Response, 1024> response;
};

struct Channel {
    MPMCQueue<Request, 1024> request;

    std::array<ClientSlot, MAX_CLIENTS> clients;
};