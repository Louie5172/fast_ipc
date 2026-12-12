#pragma once

#include <cstdint>

enum class Operation : uint8_t {
    GET,
    PUT,
    DELETE
};

struct Request {
    uint64_t id;
    Operation op;
    uint64_t key;
    uint64_t value;
    uint32_t client_id;
};

struct Response {
    uint64_t id;
    bool success;
    uint64_t value;
};