
#ifndef NET_HPP
#define NET_HPP
#include <iostream>
#include <string>
#include <stdexcept>
#include <cstring>
#include <cstdint>
#include <ctime>
#include <algorithm>
#include <csignal>
#include <utility>
#include <limits>

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <winsock2.h>
#include <ws2tcpip.h>

#pragma comment(lib, "Ws2_32.lib")

using socket_t = SOCKET;
using sock_len = int;

#else

#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>

using socket_t = int;
using sock_len = socklen_t;

#endif

namespace net {

// ============================================================
// 1. INVALID SOCKET
// ============================================================

#ifdef _WIN32
constexpr socket_t INVALID_SOCKET_VALUE = INVALID_SOCKET;
#else
constexpr socket_t INVALID_SOCKET_VALUE = -1;
#endif

// ============================================================
// 2. ERROR HANDLING
// ============================================================

inline int last_error() {
#ifdef _WIN32
    return WSAGetLastError();
#else
    return errno;
#endif
}

inline std::string error_text() {
    return "Socket error: " + std::to_string(last_error());
}

// ============================================================
// 3. CLOSE SOCKET
// ============================================================

inline void close_socket(socket_t s) {
    if (s == INVALID_SOCKET_VALUE)
        return;

#ifdef _WIN32
    closesocket(s);
#else
    close(s);
#endif
}

// ============================================================
// 4. SOCKET RUNTIME
// Initializes Winsock on Windows
// ============================================================

class Runtime {
public:

    Runtime() {

#ifdef _WIN32

        WSADATA data;

        int result = WSAStartup(
            MAKEWORD(2, 2),
            &data
        );

        if (result != 0) {
            throw std::runtime_error(
                "WSAStartup failed"
            );
        }

#else

        std::signal(SIGPIPE, SIG_IGN);

#endif
    }

    ~Runtime() {

#ifdef _WIN32
        WSACleanup();
#endif

    }

    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;
};

// ============================================================
// 5. SOCKET CLASS
// Automatic socket closing using RAII
// ============================================================

class Socket {

private:

    socket_t sock;

public:

    Socket() : sock(INVALID_SOCKET_VALUE) {}

    explicit Socket(socket_t s) : sock(s) {}

    ~Socket() {
        close_socket(sock);
    }

    // Prevent copying
    Socket(const Socket&) = delete;

    Socket& operator=(const Socket&) = delete;

    // Allow moving
    Socket(Socket&& other) noexcept
        : sock(other.release()) {}

    Socket& operator=(Socket&& other) noexcept {

        if (this != &other) {
            close_socket(sock);
            sock = other.release();
        }

        return *this;
    }

    socket_t get() const {
        return sock;
    }

    bool valid() const {
        return sock != INVALID_SOCKET_VALUE;
    }

    socket_t release() {
        socket_t temp = sock;
        sock = INVALID_SOCKET_VALUE;
        return temp;
    }

    void reset(socket_t s = INVALID_SOCKET_VALUE) {
        if (sock != s) {
            close_socket(sock);
            sock = s;
        }
    }
};

// ============================================================
// 6. SEND ALL
// Sends all bytes, even if send() sends only part
// ============================================================

inline bool send_all(
    socket_t s,
    const char* data,
    size_t length
) {

    size_t total = 0;

    while (total < length) {

        size_t remaining = length - total;

#ifdef _WIN32
        int chunk = static_cast<int>(
            std::min(
                remaining,
                static_cast<size_t>(
                    std::numeric_limits<int>::max()
                )
            )
        );

        int n = send(
            s,
            data + total,
            chunk,
            0
        );

#else

        ssize_t n = send(
            s,
            data + total,
            remaining,
            0
        );

#endif

        if (n <= 0)
            return false;

        total += static_cast<size_t>(n);
    }

    return true;
}

// ============================================================
// 7. RECEIVE ALL
// Receives the exact requested number of bytes
// ============================================================

inline bool recv_all(
    socket_t s,
    char* data,
    size_t length
) {

    size_t total = 0;

    while (total < length) {

        size_t remaining = length - total;

#ifdef _WIN32

        int chunk = static_cast<int>(
            std::min(
                remaining,
                static_cast<size_t>(
                    std::numeric_limits<int>::max()
                )
            )
        );

        int n = recv(
            s,
            data + total,
            chunk,
            0
        );

#else

        ssize_t n = recv(
            s,
            data + total,
            remaining,
            0
        );

#endif

        if (n <= 0)
            return false;

        total += static_cast<size_t>(n);
    }

    return true;
}

// ============================================================
// 8. RECEIVE SOME
// Receives whatever data is currently available
// ============================================================

inline long long recv_some(
    socket_t s,
    char* buffer,
    size_t capacity
) {

    if (capacity == 0)
        return 0;

#ifdef _WIN32

    int chunk = static_cast<int>(
        std::min(
            capacity,
            static_cast<size_t>(
                std::numeric_limits<int>::max()
            )
        )
    );

    int n = recv(
        s,
        buffer,
        chunk,
        0
    );

#else

    ssize_t n = recv(
        s,
        buffer,
        capacity,
        0
    );

#endif

    return static_cast<long long>(n);
}

// ============================================================
// 9. SHUTDOWN SEND
// Stops sending while allowing receiving to continue
// ============================================================

inline void shutdown_send(socket_t s) {

#ifdef _WIN32
    shutdown(s, SD_SEND);
#else
    shutdown(s, SHUT_WR);
#endif

}

// ============================================================
// 10. TCP LISTEN
// Creates a listening TCP socket
// ============================================================

inline Socket tcp_listen(
    const char* port,
    int backlog = SOMAXCONN
) {

    addrinfo hints{};
    addrinfo* results = nullptr;

    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = AI_PASSIVE;

    int result = getaddrinfo(
        nullptr,
        port,
        &hints,
        &results
    );

    if (result != 0) {
        throw std::runtime_error(
            "getaddrinfo failed"
        );
    }

    Socket listener;

    for (
        addrinfo* p = results;
        p != nullptr;
        p = p->ai_next
    ) {

        Socket candidate(
            socket(
                p->ai_family,
                p->ai_socktype,
                p->ai_protocol
            )
        );

        if (!candidate.valid())
            continue;

        int reuse = 1;

        setsockopt(
            candidate.get(),
            SOL_SOCKET,
            SO_REUSEADDR,
            reinterpret_cast<const char*>(&reuse),
            sizeof(reuse)
        );

        if (
            bind(
                candidate.get(),
                p->ai_addr,
                static_cast<sock_len>(p->ai_addrlen)
            ) == 0
        ) {

            if (
                listen(
                    candidate.get(),
                    backlog
                ) == 0
            ) {

                listener = std::move(candidate);
                break;
            }
        }
    }

    freeaddrinfo(results);

    if (!listener.valid()) {
        throw std::runtime_error(
            "Could not create listening socket"
        );
    }

    return listener;
}

// ============================================================
// 11. TCP CONNECT
// Connects to a TCP server
// ============================================================

inline Socket tcp_connect(
    const char* host,
    const char* port
) {

    addrinfo hints{};
    addrinfo* results = nullptr;

    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    int result = getaddrinfo(
        host,
        port,
        &hints,
        &results
    );

    if (result != 0) {
        throw std::runtime_error(
            "getaddrinfo failed"
        );
    }

    Socket connection;

    for (
        addrinfo* p = results;
        p != nullptr;
        p = p->ai_next
    ) {

        Socket candidate(
            socket(
                p->ai_family,
                p->ai_socktype,
                p->ai_protocol
            )
        );

        if (!candidate.valid())
            continue;

        if (
            connect(
                candidate.get(),
                p->ai_addr,
                static_cast<sock_len>(p->ai_addrlen)
            ) == 0
        ) {

            connection = std::move(candidate);
            break;
        }
    }

    freeaddrinfo(results);

    if (!connection.valid()) {
        throw std::runtime_error(
            "Could not connect to server"
        );
    }

    return connection;
}

// ============================================================
// 12. PEER NAME
// Returns the connected client's address
// ============================================================

inline std::string peer_name(socket_t s) {

    sockaddr_storage address{};
    sock_len length = sizeof(address);

    if (
        getpeername(
            s,
            reinterpret_cast<sockaddr*>(&address),
            &length
        ) != 0
    ) {
        return "Unknown";
    }

    char host[NI_MAXHOST];
    char service[NI_MAXSERV];

    int result = getnameinfo(
        reinterpret_cast<sockaddr*>(&address),
        length,
        host,
        sizeof(host),
        service,
        sizeof(service),
        NI_NUMERICHOST | NI_NUMERICSERV
    );

    if (result != 0)
        return "Unknown";

    return std::string(host) + ":" + service;
}

// ============================================================
// 13. LOCAL TIME
// Returns current local date and time
// ============================================================

inline std::string local_time() {

    std::time_t now = std::time(nullptr);

    std::tm* time_info = std::localtime(&now);

    if (!time_info)
        return "Time unavailable";

    char buffer[100];

    std::strftime(
        buffer,
        sizeof(buffer),
        "%Y-%m-%d %H:%M:%S",
        time_info
    );

    return buffer;
}

// ============================================================
// 14. MESSAGE FRAMING
// Four-byte length prefix for TCP messages
// ============================================================

constexpr uint32_t MAX_MSG = 1024 * 1024;

// Send one complete message
inline bool send_msg(
    socket_t s,
    const std::string& msg
) {

    if (msg.size() > MAX_MSG)
        return false;

    uint32_t length = htonl(
        static_cast<uint32_t>(msg.size())
    );

    if (
        !send_all(
            s,
            reinterpret_cast<const char*>(&length),
            sizeof(length)
        )
    ) {
        return false;
    }

    if (msg.empty())
        return true;

    return send_all(
        s,
        msg.data(),
        msg.size()
    );
}

// Receive one complete message
inline bool recv_msg(
    socket_t s,
    std::string& output
) {

    uint32_t length = 0;

    if (
        !recv_all(
            s,
            reinterpret_cast<char*>(&length),
            sizeof(length)
        )
    ) {
        return false;
    }

    uint32_t message_length = ntohl(length);

    if (message_length > MAX_MSG)
        return false;

    output.assign(message_length, '\0');

    if (message_length == 0)
        return true;

    return recv_all(
        s,
        &output[0],
        message_length
    );
}

} // namespace net

#endif // NET_HPP
