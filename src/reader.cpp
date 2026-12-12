#include "channel.hpp"
#include "process_lock.hpp"

#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <iostream>
#include <cstdio>
#include <chrono>
#include <thread>

int main() {
    ProcessLock lock("/tmp/fastipc_reader.lock");

    if (!lock.try_acquire()) {
        std::cerr << "Cannot acquire reader ownership\n";
        return 1;
    }

    int fd = shm_open("/my_channel", O_RDWR, 0600);

    if (fd == -1) {
        perror("shm_open");
        return 1;
    }

    struct stat st {};

    if (fstat(fd, &st) == -1 ||
        st.st_size != sizeof(Channel)) {
        std::cerr << "Invalid channel size\n";
        close(fd);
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

    bool disconnected = false;
    pid_t previous_pid = 0;

    while (true) {
        update_heartbeat(channel->consumer);

        pid_t writer_pid = channel->producer.pid.load(
            std::memory_order_acquire
        );

        bool alive = is_alive(writer_pid);

        if (!alive && !disconnected) {
            std::cout << "Writer disconnected\n";
            disconnected = true;
        }

        if (alive &&
            (disconnected || writer_pid != previous_pid)) {

            std::cout << "Writer connected: "
                      << writer_pid << std::endl;

            disconnected = false;
            previous_pid = writer_pid;
        }

        int value;

        if (channel->request.pop(value)) {
            std::cout << "Received: "
                      << value << std::endl;
        } else {
            std::this_thread::sleep_for(
                std::chrono::milliseconds(10)
            );
        }
    }

    munmap(ptr, sizeof(Channel));
    close(fd);
}