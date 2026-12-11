#pragma once

#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstddef>

class SharedMemory {
private:
    int fd = -1;
    void* ptr = nullptr;
    std::size_t size;

public:
    SharedMemory(const char* name,
                 std::size_t size,
                 bool create) {
        
    }

    void* data() {
        return ptr;
    }

    ~SharedMemory() {
        
    }

    SharedMemory(const SharedMemory&) = delete;
    SharedMemory& operator=(const SharedMemory&) = delete;
};