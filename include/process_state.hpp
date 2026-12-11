#pragma once

#include <atomic>
#include <cstdint>
#include <sys/types.h>
#include <signal.h>
#include <cerrno>
#include <unistd.h>

struct ProcessState {
    alignas(64) std::atomic<pid_t> pid{0};

    alignas(64) std::atomic<std::uint64_t> heartbeat{0};
};

inline bool is_alive(pid_t pid) {
    if (pid <= 0)
        return false;

    // checks whether exists without sending signal
    if (kill(pid, 0) == 0)
        return true;

    return errno == EPERM;
}

inline void register_process(ProcessState& state) {
    state.pid.store(getpid(), std::memory_order_release);
}

inline void update_heartbeat(ProcessState& state) {
    state.heartbeat.fetch_add(
        1, std::memory_order_relaxed
    );
}