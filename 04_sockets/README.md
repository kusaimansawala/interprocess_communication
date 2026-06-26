# Sockets - POSIX IPC

## What is a Socket?

A socket is a communication endpoint that allows processes to exchange data.
Sockets are the **most versatile** IPC mechanism — they work both locally
(Unix domain sockets) and over the network (TCP/IP sockets).

```
Unix Domain Sockets (Local IPC):

Process A                              Process B
┌──────────┐    /tmp/my.sock          ┌──────────┐
│  write() ├──────────────────────────►│  read()  │
│  read()  ◄──────────────────────────┤  write() │
└──────────┘    Filesystem path       └──────────┘
                (bidirectional!)


TCP Sockets (Network IPC):

Machine A                              Machine B
┌──────────┐    Network (IP:Port)     ┌──────────┐
│  write() ├──────────────────────────►│  read()  │
│  read()  ◄──────────────────────────┤  write() │
└──────────┘    192.168.1.10:8080     └──────────┘
                (works across machines!)
```

## Two Types of Sockets in This Directory

### 1. Unix Domain Sockets (`AF_UNIX`)
- Communication between processes on the **same machine**
- Uses a **filesystem path** as the address (e.g., `/tmp/my.sock`)
- Faster than TCP (no network stack overhead)
- Supports both stream (SOCK_STREAM) and datagram (SOCK_DGRAM)

### 2. TCP Sockets (`AF_INET`)
- Communication over the **network** (or locally via localhost)
- Uses **IP address + port** as the address (e.g., `127.0.0.1:8080`)
- Works across different machines
- Provides reliable, ordered delivery

## Files in This Directory

| File              | Description                                       |
|-------------------|---------------------------------------------------|
| `unix_server.c`   | Unix domain socket server (local IPC)             |
| `unix_client.c`   | Unix domain socket client (local IPC)             |
| `tcp_server.c`    | TCP socket server (network IPC)                   |
| `tcp_client.c`    | TCP socket client (network IPC)                   |

## How to Build & Run

```bash
# Build (from the ipc/ directory)
make sockets

# Or compile manually:
gcc -Wall -Wextra -o unix_server unix_server.c
gcc -Wall -Wextra -o unix_client unix_client.c
gcc -Wall -Wextra -o tcp_server tcp_server.c
gcc -Wall -Wextra -o tcp_client tcp_client.c

# Run Unix domain sockets (two terminals):
# Terminal 1:
./unix_server
# Terminal 2:
./unix_client

# Run TCP sockets (two terminals):
# Terminal 1:
./tcp_server
# Terminal 2:
./tcp_client
```

## Key POSIX Functions

| Function       | Header            | Purpose                              |
|----------------|-------------------|--------------------------------------|
| `socket()`     | `<sys/socket.h>`  | Create a socket                      |
| `bind()`       | `<sys/socket.h>`  | Bind socket to an address            |
| `listen()`     | `<sys/socket.h>`  | Mark socket as passive (server)      |
| `accept()`     | `<sys/socket.h>`  | Accept incoming connection           |
| `connect()`    | `<sys/socket.h>`  | Connect to a server                  |
| `read()`       | `<unistd.h>`      | Receive data                         |
| `write()`      | `<unistd.h>`      | Send data                            |
| `send()`       | `<sys/socket.h>`  | Send data (with flags)               |
| `recv()`       | `<sys/socket.h>`  | Receive data (with flags)            |
| `close()`      | `<unistd.h>`      | Close the socket                     |
| `setsockopt()` | `<sys/socket.h>`  | Set socket options                   |
| `htons()`      | `<arpa/inet.h>`   | Host to network byte order (short)   |
| `inet_pton()`  | `<arpa/inet.h>`   | String IP to binary                  |
| `inet_ntoa()`  | `<arpa/inet.h>`   | Binary IP to string                  |

## Socket Lifecycle Comparison

```
SERVER                              CLIENT
──────                              ──────
socket()    Create socket           socket()    Create socket
   │                                   │
bind()      Assign address             │
   │                                   │
listen()    Start listening            │
   │                                   │
accept()    Wait for client ◄────── connect()   Connect to server
   │        (blocks)                   │
   │                                   │
read()  ◄──────────────────────────  write()    Send data
   │                                   │
write() ──────────────────────────►  read()     Receive data
   │                                   │
close()     Close connection        close()     Close connection
   │
unlink()    Remove socket file
            (Unix domain only)
```

## Unix Domain vs TCP: When to Use Which?

| Feature          | Unix Domain (`AF_UNIX`)    | TCP (`AF_INET`)           |
|------------------|----------------------------|---------------------------|
| **Scope**        | Same machine only          | Any machine on network    |
| **Address**      | Filesystem path            | IP address + port         |
| **Speed**        | Faster (no network stack)  | Slower (full TCP/IP)      |
| **Reliability**  | Always reliable            | Reliable (TCP guarantees) |
| **Use case**     | Local services, daemons    | Web servers, APIs, etc.   |
| **File cleanup** | Must unlink socket file    | No file to clean up       |
| **Credentials**  | Can pass file descriptors  | Cannot                    |

## Advantages ✅

1. **Bidirectional** — full-duplex communication (both sides read and write)
2. **Network capable** — TCP sockets work across machines (unique among IPC)
3. **Versatile** — stream (TCP) or datagram (UDP) modes
4. **Well-understood** — same API used for web servers, databases, etc.
5. **Multiple clients** — server can accept many connections
6. **Portable** — socket API is available on virtually all operating systems
7. **Unix domain sockets** — faster than TCP for local IPC, can pass file descriptors

## Disadvantages ❌

1. **Complex setup** — more boilerplate than pipes or message queues
2. **No message boundaries** (TCP) — it's a byte stream, need your own framing
3. **Slower than shared memory** — data is copied through the kernel
4. **Connection management** — must handle accept/close for each client
5. **Byte order issues** — must convert between host and network byte order
6. **Error handling** — many more failure modes than simpler IPC mechanisms
7. **Security** — TCP sockets are network-accessible (firewall considerations)

## When to Use Sockets

### ✅ Good Use Cases
- **Network services**: Web servers, API servers, database connections
- **Microservices**: Communication between services on different machines
- **Client-server architecture**: Any application with remote clients
- **Local daemon communication**: Unix domain sockets for systemd, Docker, etc.
- **Bidirectional communication**: When both sides need to send and receive
- **Multiple clients**: When a server needs to handle many connections

### ❌ Avoid When
- You need **simple parent-child communication** → use pipes (much simpler)
- You need **high-throughput shared data** → use shared memory (faster)
- You need **message priorities** → use message queues
- You need **minimal setup** → pipes or message queues are simpler
- Communication is **one-way only** → pipes are simpler

## Blocking APIs in Socket Programming

By default, sockets operate in **blocking mode**. Here are the APIs that block
and WHY they block:

### APIs That Block (by default)

| API          | When It Blocks                                    | What Unblocks It                    |
|--------------|---------------------------------------------------|-------------------------------------|
| `accept()`   | No pending client connections                     | A client calls `connect()`          |
| `connect()`  | TCP handshake in progress (client-side)           | Server completes the handshake      |
| `read()`/`recv()` | No data available in the receive buffer      | Other side calls `write()`/`send()` |
| `write()`/`send()` | Kernel send buffer is full                  | Other side reads, freeing buffer    |

### APIs That Do NOT Block

| API          | Why It Doesn't Block                              |
|--------------|---------------------------------------------------|
| `socket()`   | Just creates a file descriptor in the kernel      |
| `bind()`     | Just assigns an address — instant                 |
| `listen()`   | Just marks socket as passive — instant            |
| `close()`    | Initiates shutdown — returns immediately*         |
| `setsockopt()` | Just sets a kernel flag — instant               |

*`close()` may linger if `SO_LINGER` is set, but normally returns immediately.

### How Blocking Works — Step by Step

```
SERVER (blocking)                    CLIENT
─────────────────                    ──────
accept() ← BLOCKS HERE              
   │       (sleeping, 0% CPU)       
   │       waiting for a client...  
   │                                 connect() → wakes up accept()
   │                                    │
   ▼                                    │
accept() returns client_fd              │
   │                                    │
read() ← BLOCKS HERE                   │
   │     (sleeping, 0% CPU)             │
   │     waiting for data...            │
   │                                 write("Hello") → wakes up read()
   │                                    │
   ▼                                    │
read() returns "Hello"                  │
   │                                    │
write("Reply") ─────────────────────► read() returns "Reply"
```

### Making Sockets Non-Blocking

You can switch any socket to non-blocking mode:

```c
#include <fcntl.h>

// Method 1: fcntl (change existing socket)
int flags = fcntl(sockfd, F_GETFL, 0);
fcntl(sockfd, F_SETFL, flags | O_NONBLOCK);

// Now read()/accept()/etc. return -1 with errno=EAGAIN
// instead of blocking. You must poll/retry yourself.
```

### Blocking vs Non-Blocking vs Multiplexing

| Approach        | How It Works                          | Use Case                    |
|-----------------|---------------------------------------|-----------------------------|
| **Blocking**    | Thread sleeps until data arrives      | Simple, single-client       |
| **Non-blocking**| Returns EAGAIN, you poll manually     | Rarely used alone           |
| **select()/poll()** | Monitor multiple FDs, block once | Multiple clients, portable  |
| **epoll()**     | Kernel notifies you (Linux-specific)  | High-performance servers    |

### Comparison with Other IPC Blocking

| IPC Mechanism   | Blocking API              | Who Manages Blocking?     |
|-----------------|---------------------------|---------------------------|
| Pipes           | `read()` (empty pipe)     | Kernel (automatic)        |
| Shared Memory   | `sem_wait()` (semaphore)  | YOU (manual semaphores)   |
| Message Queues  | `mq_receive()` (empty Q)  | Kernel (automatic)        |
| Sockets         | `accept()`, `read()`      | Kernel (automatic)        |

**Key takeaway**: Sockets, pipes, and message queues all have kernel-managed
blocking. Shared memory is the odd one out — you must implement your own
blocking with semaphores.

## Common Pitfalls

1. **Forgetting `htons()`** → port number is wrong (byte order issue)
2. **Not setting `SO_REUSEADDR`** → "Address already in use" on restart
3. **Not removing Unix socket file** → `bind()` fails with EADDRINUSE
4. **Assuming `read()` returns complete messages** → TCP is a byte stream!
5. **Not handling partial `write()`** → may not send all bytes in one call
6. **Forgetting to close both `server_fd` and `client_fd`** → resource leak
7. **Not handling `SIGPIPE`** → writing to a closed connection kills the process

## Testing with Standard Tools

```bash
# Test TCP server with netcat:
nc localhost 8080

# Test TCP server with curl (if it speaks HTTP):
curl http://localhost:8080

# Check if a port is in use:
ss -tlnp | grep 8080
# or
netstat -tlnp | grep 8080

# Check Unix domain socket:
ss -xlnp | grep ipc_demo
```
