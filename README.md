# 🌐 Capsule 2.0: High-Performance HTTP/1.1 Server

Capsule is a minimalist and highly concurrent web server written entirely in **C**. It leverages the modern, event-driven **epoll** architecture of the Linux kernel to achieve exceptional performance and efficiently handle thousands of simultaneous connections, effectively solving the classic **C10K problem**.

## ✨ Core Features

* **Event-Driven Architecture (epoll):** Utilizes an event loop based on `epoll` in **Edge-Triggered (EPOLLET)** mode for efficient I/O multiplexing, minimizing overhead compared to multi-threaded or polling models.
* **Non-Blocking I/O:** All network operations (`accept`, `recv`, `send`) are non-blocking, allowing the server to manage multiple client data streams without interruption.
* **HTTP/1.1 Protocol:** Basic support for `GET` and `HEAD` requests, including default connection persistence (`Keep-Alive`).
* **Robust State Machine:** Implements an internal state machine per connection (`READ_STATE`, `WRITE_STATE`) for clean, atomic handling of the request/response lifecycle.
* **Logging:** Comprehensive logging module that implements the Common Log Format (CLF).
* **System Integration:** Supports daemon mode operation (running in the background).

## 🛠️ Technical Deep Dive

This project showcases strong expertise in the following low-level systems concepts:

1.  **C10K Solution:** The server's design is explicitly built to handle 10,000+ concurrent connections efficiently, proving capability in scaling network services using kernel interfaces.
2.  **EPOLLET Implementation:** Using **Edge-Triggered** mode requires rigorous handling of read/write operations to ensure all pending data is processed, demonstrating a deep understanding of Linux I/O semantics.
3.  **Connection Management:** Uses a dedicated `struct connection` to maintain the state, request buffer, and metadata for each client, ensuring reliability and proper resource cleanup (`free_connection`).
4.  **Buffer Management:** Utilizes a `dynamic_buffer` utility to safely read variable-length HTTP requests from the socket before parsing.

## ⚙️ Build and Run

Capsule is designed for Linux environments due to its reliance on `epoll` and utilizes a standard `Makefile`.

### Prerequisites

* `gcc` (C99 or newer support)
* GNU `make`
* Linux OS

### Compilation

```bash
make
