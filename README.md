# Inter-Process Communication (IPC) in POSIX

This project provides hands-on examples of the four major IPC mechanisms available
in POSIX-compliant systems (Linux/Unix). Each mechanism is organized into its own
directory with complete, working code and detailed explanations.

## Directory Structure

```
ipc/
├── README.md                  ← You are here
├── 01_pipes/                  ← Pipes (unnamed & named/FIFO)
│   ├── unnamed_pipe.c
│   ├── named_pipe_writer.c
│   ├── named_pipe_reader.c
│   └── README.md
├── 02_shared_memory/          ← POSIX Shared Memory
│   ├── shm_writer.c
│   ├── shm_reader.c
│   └── README.md
├── 03_message_queues/         ← POSIX Message Queues
│   ├── mq_sender.c
│   ├── mq_receiver.c
│   └── README.md
├── 04_sockets/                ← POSIX Sockets (Unix Domain & TCP)
│   ├── unix_server.c
│   ├── unix_client.c
│   ├── tcp_server.c
│   ├── tcp_client.c
│   └── README.md
└── Makefile                   ← Build everything at once
```

## Quick Start

```bash
# Build all examples
make all

# Build a specific category
make pipes
make shared_memory
make message_queues
make sockets

# Clean all binaries
make clean
```

## IPC Comparison at a Glance

| Mechanism       | Speed     | Direction       | Complexity | Network? | Persistence | Best For                        |
|-----------------|-----------|-----------------|------------|----------|-------------|---------------------------------|
| Pipes           | Fast      | Unidirectional  | Low        | No       | No          | Parent-child data streaming     |
| Shared Memory   | Fastest   | Bidirectional   | High       | No       | Optional    | High-throughput data sharing    |
| Message Queues  | Moderate  | Bidirectional*  | Medium     | No       | Yes*        | Structured message passing      |
| Sockets         | Moderate  | Bidirectional   | High       | Yes      | No          | Network/cross-machine comms     |

*Message queues persist until explicitly removed or system reboot.

## When to Use What? (Decision Guide)

1. **Need to communicate between parent and child process with simple data flow?**
   → Use **Pipes** (simplest option)

2. **Need to share large amounts of data with minimal copying overhead?**
   → Use **Shared Memory** (fastest, but you manage synchronization)

3. **Need structured, prioritized messages between unrelated processes?**
   → Use **Message Queues** (built-in message boundaries and priorities)

4. **Need to communicate across machines or over a network?**
   → Use **Sockets** (the only option that works over networks)

5. **Need to communicate between unrelated processes on the same machine?**
   → Use **Named Pipes (FIFOs)**, **Message Queues**, or **Unix Domain Sockets**
