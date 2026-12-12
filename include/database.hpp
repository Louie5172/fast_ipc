#pragma once

#include "protocol.hpp"
#include <unordered_map>
#include <mutex>

std::mutex mutex;

class Database {
private:
    std::unordered_map<uint64_t, uint64_t> data;

public:
    Response execute(const Request& req) {
        std::lock_guard lock(mutex);

        switch (req.op) {
            case Operation::PUT:
                data[req.key] = req.value;
                return {req.id, true, req.value};

            case Operation::GET: {
                auto it = data.find(req.key);

                if (it == data.end())
                    return {req.id, false, 0};

                return {req.id, true, it->second};
            }

            case Operation::DELETE:
                return {
                    req.id,
                    data.erase(req.key) != 0,
                    0
                };
        }

        return {req.id, false, 0};
    }
};