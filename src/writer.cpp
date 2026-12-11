#include "channel.hpp"

#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <iostream>
#include <new>
#include <cstdio>
#include <chrono>
#include <thread>

int main() {
    int fd = shm_open("/my_channel",
                      O_CREAT | O_EXCL | O_RDWR, 0600);

    if (fd == -1) {
        perror("shm_open");
        return 1;
    }

    if (ftruncate(fd, sizeof(Channel)) == -1) {
        perror("ftruncate");
        close(fd);
        shm_unlink("/my_channel");
        return 1;
    }

    void* ptr = mmap(nullptr, sizeof(Channel),
                     PROT_READ | PROT_WRITE,
                     MAP_SHARED, fd, 0);

    if (ptr == MAP_FAILED) {
        perror("mmap");
        close(fd);
        shm_unlink("/my_channel");
        return 1;
    }

    Channel* channel = new (ptr) Channel();

    register_process(channel->producer);

    std::cout << "Writer PID: " << getpid() << '\n';
    std::cout << "Channel initialised" << std::endl;

    int i = 0;

    while (true) {
        pid_t reader_pid = channel->consumer.pid.load(
            std::memory_order_acquire
        );

        if (reader_pid != 0 && !is_alive(reader_pid)) {
            std::cout << "Reader has crashed\n";
            break;
        }

        if (channel->request.push(i)) {
            update_heartbeat(channel->producer);

            std::cout << "Sent: " << i << std::endl;
            ++i;
        }

        std::this_thread::sleep_for(
            std::chrono::milliseconds(100)
        );
    }

    munmap(ptr, sizeof(Channel));
    close(fd);

    return 0;
}