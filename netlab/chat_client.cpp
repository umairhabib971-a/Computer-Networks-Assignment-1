// chat_client.cpp - Assignment: chat client with two threads
// Main thread: keyboard -> server. Second thread: server -> screen. Uses net.hpp only.
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>
#include "net.hpp"

static std::atomic<bool> g_quitting{false};

// Receive text from the server and print it as it arrives (R10).
static void receiver(socket_t s) {
  char buf[2048];
  for (;;) {
    long long n = net::recv_some(s, buf, sizeof buf);
    if (n <= 0) break;
    std::cout.write(buf, static_cast<std::streamsize>(n));
    std::cout.flush();
  }
  if (!g_quitting) {
    // The server closed the connection while the main thread waits for the keyboard.
    std::cout << "Connection closed by the server." << std::endl;
    std::_Exit(0);
  }
}

int main(int argc, char** argv) {
  const char* host = (argc > 1) ? argv[1] : "127.0.0.1";
  const char* port = (argc > 2) ? argv[2] : "6000";
  try {
    net::Runtime runtime;
    net::Socket s = net::tcp_connect(host, port);

    std::thread rx(receiver, s.get());

    std::string line;
    while (std::getline(std::cin, line)) {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      const bool is_quit = (line == "/quit");
      if (is_quit) g_quitting = true;
      line += "\n";
      if (!net::send_all(s.get(), line.data(), line.size())) break;
      if (is_quit) break;
    }

    // Keyboard ended (/quit or Ctrl+D). Tell the server, then wait for it to close.
    g_quitting = true;
    net::shutdown_send(s.get());
    rx.join();
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << "\n";
    return 1;
  }
}
