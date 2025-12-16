# 🌐 Capsule 2.0 — High‑Performance HTTP/1.1 Server

Capsule is a minimalist, **high‑performance HTTP/1.1 web server written entirely in C**, designed to efficiently handle **thousands of concurrent connections**. The project focuses on low‑level systems programming and directly leverages the Linux kernel’s **epoll** API to address the well‑known **C10K problem**.

This repository showcases strong expertise in **network programming, event‑driven architectures, and resource‑efficient concurrency**, with an emphasis on correctness, performance, and clean design.

---

## 🚀 Key Objectives

* Solve the **C10K problem** using a modern event‑driven architecture
* Avoid thread‑per‑connection or blocking I/O models
* Implement a clean, maintainable HTTP/1.1 server core in **pure C**
* Demonstrate deep understanding of **Linux I/O semantics** and system calls

---

## ✨ Core Features & Architecture

| Domain               | Feature                              | Technical Impact                                                                    |
| -------------------- | ------------------------------------ | ----------------------------------------------------------------------------------- |
| **I/O Model**        | **epoll (Edge‑Triggered / EPOLLET)** | Minimizes syscalls and maximizes CPU efficiency for large numbers of sockets        |
| **Concurrency**      | **C10K‑Ready Architecture**          | Efficiently supports 10,000+ simultaneous connections on a single event loop        |
| **Latency**          | **Fully Non‑Blocking I/O**           | `accept`, `recv`, and `send` never block, preserving responsiveness                 |
| **State Management** | **Per‑Connection State Machine**     | Clean separation between `READ_STATE` and `WRITE_STATE` for robust request handling |
| **Protocol**         | **HTTP/1.1 + Keep‑Alive**            | Basic compliance with persistent connections                                        |
| **System**           | **Daemon Mode & Logging**            | Background execution with Common Log Format (CLF) compatible logs                   |

---

## 🧠 Technical Deep Dive

### Event‑Driven Design

Capsule uses a **single epoll‑based event loop** to manage all client connections. By operating in **Edge‑Triggered (EPOLLET)** mode, the server minimizes wakeups and requires strict handling of socket buffers until `EAGAIN` is reached — a design choice that demonstrates a strong grasp of Linux I/O internals.

### Connection State Machine

Each client connection is represented by a dedicated `struct connection`, which tracks:

* File descriptor
* Read/write buffers
* Current connection state (`READ_STATE`, `WRITE_STATE`)

This ensures **atomic request/response handling**, predictable transitions, and safe cleanup via `free_connection`.

### Resource Management

* Explicit memory ownership per connection
* Deterministic cleanup on disconnect or error
* No hidden allocations or garbage collection

### Protocol Support

* HTTP/1.1 request parsing
* Static file serving
* Default **Keep‑Alive** behavior
* MIME type detection

---

## ⚙️ Build & Execution

> **Note:** Capsule is designed for **Linux only**, due to its reliance on `epoll`.

### Prerequisites

* `gcc` (C99 or newer)
* GNU `make`
* Python 3 (for stress testing)

Install Python dependencies for tests:

```bash
pip install -r tests/requirements.txt
```

### Compilation

```bash
make
```

This produces the `capsule` executable.

---

## ▶️ Running the Server

The server requires a **port** and a **root directory** for static files.

```bash
# Usage: ./capsule <port> <root_dir> [-l <log_file>] [-s <server_name>] [-d]
./capsule 8080 ./tests/test_root_dir/ -s "Capsule Server v2.0" -d
```

### Available Options

* `-l <log_file>` : Enable access logging
* `-s <server_name>` : Custom Server header
* `-d` : Run as a daemon (background process)

---

## 🧪 Testing Strategy & Concurrency Validation

The `tests/` directory contains **functional and stress tests** designed to validate Capsule at multiple levels, from basic HTTP correctness to high‑concurrency behavior.

### 📁 Test Directory Overview

```
tests/
├── test_root_dir/        # Static files served by Capsule during tests
├── requirements.txt     # Python dependencies for test scripts
├── test_python.py       # Functional tests (HTTP requests, responses, headers)
└── test_concurrent.py   # High‑concurrency stress test (C10K validation)
```

* **Functional tests** validate correct handling of HTTP requests (status codes, files, headers, etc.).
* **Concurrency tests** validate server stability, scalability, and performance under massive parallel load.

---

## ⚡ Concurrency Validation (C10K Testing)

Capsule includes a dedicated Python script to stress‑test the server under **real concurrent load**.

> ⚠️ **Important:** The test scripts do **not** start the server automatically.
> Capsule must be running **first**, then the tests are executed from **another terminal**.

### How to Run the Concurrent Test

1. **Start the server** in a first terminal:

```bash
./capsule 8080 ./tests/test_root_dir/ -s "Capsule Server v2.0"
```

2. **Open a second terminal** and launch the concurrency test:

```bash
# Stress test with 1000 concurrent clients
python3 tests/test_concurrent.py 1000
```



---

## 📂 Repository Structure

```
.
├── src/
│   ├── http/        # HTTP parsing and response generation
│   ├── server/      # epoll loop, connection handling, main entry point
│   └── utils/       # Buffers, file I/O, MIME types, helpers
├── tests/
│   └── test_concurrent.py  # Concurrent stress‑testing script
├── Makefile
└── LICENSE
```

---

## 🔮 Future Improvements (Planned)


* Chunked transfer encoding
* Performance benchmarking vs Nginx (wrk)

---

## 👤 Author

**Amar Idinarene**

* GitHub: [https://github.com/amaridi](https://github.com/amaridi)
* LinkedIn: [https://linkedin.com/in/amaridi](https://linkedin.com/in/amaridi)

---

## 📝 License

This project is released under the **MIT License**.

You are free to use, modify, and distribute this software with proper attribution.
