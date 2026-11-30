
#include <iostream>
#include <thread>
#include <mutex>
#include <atomic>
#include <utility>
#include "net.hpp"

std::mutex cout_mutex;
std::atomic<int> active_clients{0};

void handle_client(net::Socket client) {
    ++active_clients;

    {
        std::lock_guard<std::mutex> lock(cout_mutex);
        std::cout << "Client connected. Active clients: "
                  << active_clients.load() << "\n";
    }

    char buffer[1024];

    while (true) {
        long long n = net::recv_some(
            client.get(), buffer, sizeof(buffer)
        );

        if (n <= 0)
            break;

        if (!net::send_all(
                client.get(), buffer, static_cast<size_t>(n)))
            break;
    }

    --active_clients;

    {
        std::lock_guard<std::mutex> lock(cout_mutex);
        std::cout << "Client disconnected. Active clients: "
                  << active_clients.load() << "\n";
    }
}

int main(int argc, char** argv) {
    const char* port = (argc > 1) ? argv[1] : "5000";

    try {
        net::Runtime runtime;
        net::Socket listener = net::tcp_listen(port);

        std::cout << "Thread server running on port "
                  << port << std::endl;

        while (true) {
            sockaddr_storage peer{};
            sock_len peer_len = sizeof(peer);

            net::Socket client(
                accept(
                    listener.get(),
                    reinterpret_cast<sockaddr*>(&peer),
                    &peer_len
                )
            );

            if (!client.valid())
                continue;

            std::thread(
                handle_client,
                std::move(client)
            ).detach();
        }

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
