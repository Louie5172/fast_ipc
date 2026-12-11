#include "channel.hpp"

#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <iostream>
#include <cstdio>
#include <chrono>
#include <thread>

int main() {
    int fd = shm_open("/my_channel", O_RDWR, 0600);

    if (fd == -1) {
        perror("shm_open");
        return 1;
    }

    void* ptr = mmap(nullptr, sizeof(Channel),
                     PROT_READ | PROT_WRITE,
                     MAP_SHARED, fd, 0);

    if (ptr == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return 1;
    }

    Channel* channel = static_cast<Channel*>(ptr);

    register_process(channel->consumer);

    std::cout << "Reader PID: " << getpid() << std::endl;

    while (true) {
        int value;

        if (channel->request.pop(value)) {
            update_heartbeat(channel->consumer);

            std::cout << "Received: " << value << std::endl;
        } else {
            pid_t writer_pid = channel->producer.pid.load(
                std::memory_order_acquire
            );

            if (!is_alive(writer_pid)) {
                std::cout << "Writer has crashed\n";
                break;
            }

            std::this_thread::sleep_for(
                std::chrono::milliseconds(10)
            );
        }
    }

    munmap(ptr, sizeof(Channel));
    close(fd);

    return 0;
}