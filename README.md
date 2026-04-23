[![progress-banner](https://backend.codecrafters.io/progress/http-server/c8fa1dbb-963f-4575-8a23-44e89d137411)](https://app.codecrafters.io/users/7bubba10?r=2qF)

# HTTP Server in C++

A fully functional HTTP/1.1 server built from scratch in C++ using POSIX sockets. Built as part of the [CodeCrafters "Build Your Own HTTP Server"](https://codecrafters.io/) challenge.

## Features

- **HTTP/1.1 support** — parses raw HTTP requests and builds well-formed responses
- **Concurrent connections** — handles multiple simultaneous clients using `std::thread`
- **Persistent connections** — keeps TCP connections alive across multiple requests (HTTP/1.1 default)
- **Connection: close** — gracefully closes connections when the client requests it
- **Gzip compression** — compresses response bodies using zlib when the client sends `Accept-Encoding: gzip`
- **Multiple compression schemes** — correctly handles comma-separated `Accept-Encoding` headers
- **File serving** — serves files from a specified directory via `GET /files/{filename}`
- **File upload** — accepts file content via `POST /files/{filename}` and writes to disk
- **Echo endpoint** — `GET /echo/{str}` returns the string as the response body
- **User-Agent endpoint** — `GET /user-agent` returns the client's User-Agent header value

## Getting Started

### Prerequisites

- C++23 compiler (g++ or clang++)
- CMake 3.13+
- zlib

### Build

```bash
mkdir build && cd build
cmake ..
make
```

### Run

```bash
./your_program.sh
```

To serve files from a specific directory:

```bash
./your_program.sh --directory /tmp/
```

The server listens on port `4221` by default.

## Usage Examples

```bash
# Basic request
curl http://localhost:4221/

# Echo endpoint
curl http://localhost:4221/echo/hello

# Echo with gzip compression
curl -H "Accept-Encoding: gzip" http://localhost:4221/echo/hello

# User-Agent header
curl http://localhost:4221/user-agent

# Serve a file
echo -n "hello world" > /tmp/foo
curl http://localhost:4221/files/foo

# Upload a file
curl -X POST -H "Content-Type: application/octet-stream" --data "hello" http://localhost:4221/files/newfile

# Persistent connection (two requests over same TCP connection)
curl --http1.1 http://localhost:4221/echo/first --next http://localhost:4221/echo/second

# Explicit connection close
curl --http1.1 http://localhost:4221/echo/hello --next http://localhost:4221/ -H "Connection: close"
```

## Implementation Details

### Architecture

The server uses a simple thread-per-connection model. The main loop accepts incoming TCP connections and spawns a detached `std::thread` for each one, allowing the server to handle multiple clients simultaneously without blocking.

Each connection is handled by `handleClient`, which loops over incoming requests on the same TCP connection until the client closes it or sends a `Connection: close` header.

### Request Parsing

HTTP requests are read into a buffer via `recv` and parsed as a raw string. The method, path, and headers are extracted using `std::string::find` and `substr`.

### Gzip Compression

Compression is handled by the `compress_gzip` function using zlib's `deflateInit2` with `windowBits = 15 | 16` to produce gzip-formatted output. The compressed body is sent after the headers in a separate `send` call.

## Tech Stack

- C++23
- POSIX Socket API
- zlib
- CMake
- pthreads
