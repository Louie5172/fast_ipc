#include "channel.hpp"

#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <iostream>
#include <string>
#include <sstream>
#include <cstdio>

int main() {
    int fd = shm_open("/fastipc_db", O_RDWR, 0600);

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

    std::size_t client_id = MAX_CLIENTS;

    for (std::size_t i = 0; i < MAX_CLIENTS; ++i) {
        bool expected = false;

        if (channel->clients[i].active.compare_exchange_strong(
                expected,
                true,
                std::memory_order_acq_rel)) {

            client_id = i;
            break;
        }
    }

    if (client_id == MAX_CLIENTS) {
        std::cerr << "No available client slots\n";
        munmap(ptr, sizeof(Channel));
        close(fd);
        return 1;
    }

    auto& response_queue =
        channel->clients[client_id].response;

    std::cout << "Connected as client "
              << client_id << '\n';

    uint64_t id = 0;
    std::string line;

    while (true) {
        std::cout << "db> ";

        if (!std::getline(std::cin, line))
            break;

        std::istringstream input(line);
        std::string command;

        input >> command;

        Request req{};

        req.id = ++id;
        req.client_id = client_id;

        if (command == "PUT") {
            req.op = Operation::PUT;

            if (!(input >> req.key >> req.value)) {
                std::cout << "Usage: PUT key value\n";
                continue;
            }
        } else if (command == "GET") {
            req.op = Operation::GET;

            if (!(input >> req.key)) {
                std::cout << "Usage: GET key\n";
                continue;
            }
        } else if (command == "DELETE") {
            req.op = Operation::DELETE;

            if (!(input >> req.key)) {
                std::cout << "Usage: DELETE key\n";
                continue;
            }
        } else if (command == "EXIT") {
            break;
        } else {
            std::cout << "Unknown command\n";
            continue;
        }

        while (!channel->request.push(req)) {}

        Response res;

        while (!response_queue.pop(res)) {}

        if (res.id != req.id) {
            std::cerr << "Unexpected response ID\n";
            break;
        }

        if (!res.success) {
            std::cout << "NOT FOUND\n";
        } else if (req.op == Operation::GET) {
            std::cout << res.value << '\n';
        } else {
            std::cout << "OK\n";
        }
    }

    munmap(ptr, sizeof(Channel));
    close(fd);

    return 0;
}