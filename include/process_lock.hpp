#pragma once

#include <sys/file.h>
#include <fcntl.h>
#include <unistd.h>

class ProcessLock {
private:
    int fd = -1;

public:
    explicit ProcessLock(const char* path) {
        fd = open(path, O_CREAT | O_RDWR | O_CLOEXEC, 0600);
    }

    bool try_acquire() {
        if (fd == -1)
            return false;

        return flock(fd, LOCK_EX | LOCK_NB) == 0;
    }

    ~ProcessLock() {
        if (fd != -1)
            close(fd);
    }

    ProcessLock(const ProcessLock&) = delete;
    ProcessLock& operator=(const ProcessLock&) = delete;
};