#include "channel.hpp"
#include "process_lock.hpp"

#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <iostream>
#include <new>
#include <cstdio>
#include <chrono>
#include <thread>
#include <cerrno>

int main() {
    ProcessLock lock("/tmp/fastipc_writer.lock");

    if (!lock.try_acquire()) {
        std::cerr << "Cannot acquire writer ownership\n";
        return 1;
    }

    bool created = false;

    int fd = shm_open("/my_channel",
                      O_CREAT | O_EXCL | O_RDWR, 0600);

    if (fd >= 0) {
        created = true;
    } else if (errno == EEXIST) {
        fd = shm_open("/my_channel", O_RDWR, 0600);
    }

    if (fd == -1) {
        perror("shm_open");
        return 1;
    }

    if (created) {
        if (ftruncate(fd, sizeof(Channel)) == -1) {
            perror("ftruncate");
            close(fd);
            shm_unlink("/my_channel");
            return 1;
        }
    } else {
        struct stat st {};

        if (fstat(fd, &st) == -1 ||
            st.st_size != sizeof(Channel)) {
            std::cerr << "Invalid channel size\n";
            close(fd);
            return 1;
        }
    }

    void* ptr = mmap(nullptr, sizeof(Channel),
                     PROT_READ | PROT_WRITE,
                     MAP_SHARED, fd, 0);

    if (ptr == MAP_FAILED) {
        perror("mmap");
        close(fd);

        if (created)
            shm_unlink("/my_channel");

        return 1;
    }

    Channel* channel;

    if (created) {
        channel = new (ptr) Channel();
        std::cout << "Created new channel\n";
    } else {
        channel = static_cast<Channel*>(ptr);
        std::cout << "Reconnected to existing channel\n";
    }

    register_process(channel->producer);

    std::cout << "Writer PID: " << getpid() << std::endl;

    int i = 0;

    while (true) {
        update_heartbeat(channel->producer);

        if (channel->request.push(i)) {
            std::cout << "Sent: " << i << std::endl;
            ++i;
        }

        std::this_thread::sleep_for(
            std::chrono::milliseconds(100)
        );
    }

    munmap(ptr, sizeof(Channel));
    close(fd);
}