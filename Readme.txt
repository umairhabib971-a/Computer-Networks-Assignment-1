 Computer Networks – Assignment 1

 About the Project

This repository contains my work for **Computer Networks Assignment 1**. The main purpose of this assignment was to understand how network communication works by building and testing different client-server applications in C++.

I worked with TCP sockets, server-client communication, message framing, HTTP requests, multithreading, and handling multiple clients. I also explored how a chat server can allow several users to communicate at the same time.

The programs were developed and tested on Windows using **C++17, MinGW (MSYS2 UCRT64), and Python** for the additional testing script.

 Assignment Objectives

The assignment has three main requirements:

1. Run the provided C++ server and client examples and capture screenshots of their outputs.
2. Attempt the multi-user chat system.
3. Upload the source code and report to a public GitHub repository.

A bonus task also asks for a script or program that can crash the provided Daytime Server or Web Server.


 1. Server and Client Programs

I implemented and tested the different networking examples provided in the assignment.

### Daytime Server and Client

The Daytime Server listens on TCP port `1313`. Whenever a client connects, the server sends the current date and time and then closes the connection.

Files:
- `daytime_server.cpp`
- `daytime_client.cpp`

Portable Socket Library

I created a common header file named `net.hpp` to make socket programming easier and reduce repeated code.

It provides reusable functions and classes for:
- Starting Winsock on Windows.
- Creating and managing sockets.
- Connecting to a server.
- Listening for client connections.
- Sending and receiving data.
- Handling TCP communication.

The same networking layer can also be used on Linux with suitable compilation settings.

 TCP Echo Server and Client

The Echo Server receives a message from a client and sends the same message back.

This example helped me understand how TCP connections work and how data can be exchanged between two programs.

Files:
- `echo_server.cpp`
- `echo_client.cpp`

### Simple Web Server

I developed a basic HTTP web server in C++ that serves files from a `www` directory.

It supports:
- HTTP GET requests.
- HTTP HEAD requests.
- HTML pages and CSS files.
- Basic HTTP response codes such as 200, 400, 404, and 405.

The server can be tested through a web browser or using `curl.exe`.

Files:
- `web_server.cpp`
- `www/index.html`
- `www/about.html`
- `www/style.css`

### TCP Message Framing

TCP provides a continuous stream of bytes rather than separate messages. To solve this problem, I implemented length-prefixed message framing.

A four-byte length header is sent before each message so the receiver knows exactly how many bytes belong to that message.

Files:
- `frame_server.cpp`
- `frame_client.cpp`

 Multithreaded Server

I implemented an echo server using C