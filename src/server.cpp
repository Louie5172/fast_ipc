#include "channel.hpp"
#include "database.hpp"
#include "process_lock.hpp"

#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <iostream>
#include <new>
#include <cstdio>
#include <thread>
#include <vector>

constexpr int NUM_WORKERS = 2;

void worker_loop(Channel* channel, Database& database) {
    while (true) {
        Request req;

        if (!channel->request.pop(req))
            continue;

        if (req.client_id >= MAX_CLIENTS)
            continue;

        auto& client = channel->clients[req.client_id];

        if (!client.active.load(std::memory_order_acquire))
            continue;

        Response res = database.execute(req);

        while (!client.response.push(res)) {}
    }
}

int main() {
    ProcessLock lock("/tmp/fastipc_server.lock");

    if (!lock.try_acquire()) {
        std::cerr << "Server already running\n";
        return 1;
    }

    int fd = shm_open("/fastipc_db",
                      O_CREAT | O_EXCL | O_RDWR, 0600);

    if (fd == -1) {
        perror("shm_open");
        return 1;
    }

    if (ftruncate(fd, sizeof(Channel)) == -1) {
        perror("ftruncate");
        close(fd);
        shm_unlink("/fastipc_db");
        return 1;
    }

    void* ptr = mmap(nullptr, sizeof(Channel),
                     PROT_READ | PROT_WRITE,
                     MAP_SHARED, fd, 0);

    if (ptr == MAP_FAILED) {
        perror("mmap");
        close(fd);
        shm_unlink("/fastipc_db");
        return 1;
    }

    Channel* channel = new (ptr) Channel();

    Database database;

    std::vector<std::thread> workers;

    for (int i = 0; i < NUM_WORKERS; ++i) {
        workers.emplace_back([&] {
            worker_loop(channel, database);
        });
    }

    std::cout << "Database server ready with "
              << NUM_WORKERS << " workers"
              << std::endl;

    for (auto& worker : workers) {
        worker.join();
    }

    munmap(ptr, sizeof(Channel));
    close(fd);
    shm_unlink("/fastipc_db");

    return 0;
}