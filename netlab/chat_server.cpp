// chat_server.cpp - Assignment: multi-user chat server
// One thread, select(), up to 60 clients. Uses net.hpp only (no #ifdef).
#include <cctype>
#include <iostream>
#include <map>
#include <string>
#include <vector>
#include "net.hpp"

constexpr size_t MAX_CLIENTS = 60;    // R1
constexpr size_t MAX_LINE = 1024;     // longest line (without the line end)
constexpr size_t MAX_NAME = 16;

struct Client {
  net::Socket sock;
  std::string inbuf;   // bytes received but not yet handled (R9)
  std::string name;
  bool dead = false;   // marked for removal at the end of the loop
};

// Ordered by socket number, so /who lists clients in that order.
static std::map<socket_t, Client> g_clients;
static unsigned g_next_user = 1;

static bool valid_name(const std::string& n) {
  if (n.empty() || n.size() > MAX_NAME) return false;
  for (unsigned char c : n)
    if (!std::isalnum(c) && c != '_') return false;
  return true;
}

static bool name_in_use(const std::string& n) {
  for (const auto& kv : g_clients)
    if (kv.second.name == n) return true;
  return false;
}

// Send one line to one client. On failure, mark the client for removal.
static void send_line(Client& c, const std::string& text) {
  const std::string line = text + "\n";
  if (!net::send_all(c.sock.get(), line.data(), line.size())) c.dead = true;
}

// Send one line to everybody except the client with socket "except".
static void broadcast(const std::string& text, socket_t except = INVALID_SOCK) {
  for (auto& kv : g_clients)
    if (kv.first != except && !kv.second.dead) send_line(kv.second, text);
}

static void handle_command(Client& c, const std::string& line) {
  std::string cmd = line.substr(0, line.find(' '));
  std::string arg;
  size_t sp = line.find(' ');
  if (sp != std::string::npos) {
    size_t start = line.find_first_not_of(' ', sp);
    if (start != std::string::npos) arg = line.substr(start);
    while (!arg.empty() && arg.back() == ' ') arg.pop_back();
  }

  if (cmd == "/nick") {                                        // R5
    if (arg.empty()) {
      send_line(c, "Error: usage: /nick NAME");
    } else if (!valid_name(arg)) {
      send_line(c, "Error: name must have 1 to 16 letters, digits, or _");
    } else if (arg == c.name) {
      send_line(c, "Error: that is already your name");
    } else if (name_in_use(arg)) {
      send_line(c, "Error: that name is in use");
    } else {
      const std::string old = c.name;
      c.name = arg;
      broadcast(old + " is now " + c.name);                    // tell all, also the sender
    }
  } else if (cmd == "/who") {                                  // R6
    std::string list = "Users:";
    for (const auto& kv : g_clients) list += " " + kv.second.name;
    send_line(c, list);
  } else if (cmd == "/quit") {                                 // R7
    send_line(c, "Goodbye");
    c.dead = true;
  } else {
    send_line(c, "Error: unknown command " + cmd);
  }
}

static void handle_line(Client& c, const std::string& line) {
  if (line.empty()) return;
  if (line[0] == '/')
    handle_command(c, line);
  else
    broadcast(c.name + ": " + line, c.sock.get());             // R4
}

// Take every complete line out of inbuf and handle it. Keep the rest. (R9)
static void process_input(Client& c) {
  size_t pos;
  while (!c.dead && (pos = c.inbuf.find('\n')) != std::string::npos) {
    std::string line = c.inbuf.substr(0, pos);
    c.inbuf.erase(0, pos + 1);
    if (!line.empty() && line.back() == '\r') line.pop_back();  // accept \r\n
    if (line.size() > MAX_LINE) {
      send_line(c, "Error: line too long");
      continue;
    }
    handle_line(c, line);
  }
  // No line end yet, and already too long: the client is not following the protocol.
  if (!c.dead && c.inbuf.size() > MAX_LINE + 1) {
    send_line(c, "Error: line too long");
    c.dead = true;
  }
}

static void accept_client(net::Socket& listener) {
  sockaddr_storage peer{};
  sock_len peer_len = sizeof peer;
  net::Socket sock(accept(listener.get(), reinterpret_cast<sockaddr*>(&peer), &peer_len));
  if (!sock.valid()) {
    std::cerr << "accept failed: " << net::error_text(net::last_error()) << "\n";
    return;
  }
  if (g_clients.size() >= MAX_CLIENTS) {
    const std::string msg = "Error: server is full\n";
    net::send_all(sock.get(), msg.data(), msg.size());
    return;  // the Socket destructor closes it
  }

  std::string name;
  do { name = "user" + std::to_string(g_next_user++); } while (name_in_use(name));  // R3

  const socket_t fd = sock.get();
  Client& c = g_clients[fd];
  c.sock = std::move(sock);
  c.name = name;
  std::cout << name << " connected from "
            << net::peer_name(reinterpret_cast<sockaddr*>(&peer), peer_len)
            << " (" << g_clients.size() << " online)" << std::endl;

  send_line(c, "Welcome, " + name + ". Commands: /nick NAME, /who, /quit");
  broadcast(name + " joined", fd);                             // R8
}

// Remove dead clients and tell the others. A failed send can mark more clients,
// so repeat until none is left.
static void remove_dead_clients() {
  for (;;) {
    std::vector<socket_t> dead;
    for (const auto& kv : g_clients)
      if (kv.second.dead) dead.push_back(kv.first);
    if (dead.empty()) return;
    for (socket_t fd : dead) {
      auto it = g_clients.find(fd);
      if (it == g_clients.end()) continue;
      const std::string name = it->second.name;
      g_clients.erase(it);                                     // closes the socket
      std::cout << name << " left (" << g_clients.size() << " online)" << std::endl;
      broadcast(name + " left");                               // R8
    }
  }
}

int main(int argc, char** argv) {
  const char* port = (argc > 1) ? argv[1] : "6000";
  try {
    net::Runtime runtime;
    net::Socket listener = net::tcp_listen(port);
    std::cout << "Chat server on port " << port << std::endl;

    for (;;) {
      // Build the fd_set: the listener and all clients.
      fd_set readable;
      FD_ZERO(&readable);
      FD_SET(listener.get(), &readable);
      socket_t highest = listener.get();
      for (const auto& kv : g_clients) {
        FD_SET(kv.first, &readable);
        if (kv.first > highest) highest = kv.first;
      }

      int ready = select(static_cast<int>(highest) + 1, &readable, nullptr, nullptr, nullptr);
      if (ready < 0) net::fail("select");

      if (FD_ISSET(listener.get(), &readable)) accept_client(listener);

      // Collect the ready fds first: handling a line can change g_clients' contents.
      std::vector<socket_t> ready_fds;
      for (const auto& kv : g_clients)
        if (FD_ISSET(kv.first, &readable)) ready_fds.push_back(kv.first);

      for (socket_t fd : ready_fds) {
        auto it = g_clients.find(fd);
        if (it == g_clients.end() || it->second.dead) continue;
        Client& c = it->second;
        char buf[2048];
        long long n = net::recv_some(fd, buf, sizeof buf);
        if (n <= 0) {
          c.dead = true;                                       // closed or error
          continue;
        }
        c.inbuf.append(buf, static_cast<size_t>(n));
        process_input(c);
      }
      remove_dead_clients();
    }
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << "\n";
    return 1;
  }
}
