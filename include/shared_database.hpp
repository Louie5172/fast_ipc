#pragma once

#include "channel.hpp"
#include <array>
#include <atomic>

constexpr std::size_t MAX_CLIENTS = 16;

struct ClientSlot {
    alignas(64) std::atomic<bool> active{false};

    Channel channel;
};

struct SharedDatabase {
    std::array<ClientSlot, MAX_CLIENTS> clients;
};