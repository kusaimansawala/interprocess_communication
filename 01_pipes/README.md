# Pipes - POSIX IPC

## What is a Pipe?

A pipe is the **simplest** IPC mechanism. It creates a unidirectional data channel
that allows one process to send data to another. Think of it as a tube — data goes
in one end and comes out the other.

There are two types:

### 1. Unnamed Pipes (Anonymous Pipes)
- Created with `pipe()` system call
- Only work between **related** processes (parent ↔ child)
- Exist only in kernel memory — no filesystem presence
- Automatically destroyed when both ends are closed

### 2. Named Pipes (FIFOs)
- Created with `mkfifo()` system call
- Appear as special files in the filesystem
- Allow **unrelated** processes to communicate
- Persist in the filesystem until explicitly removed

## Files in This Directory

| File                   | Description                                      |
|------------------------|--------------------------------------------------|
| `unnamed_pipe.c`       | Parent sends a message to child via pipe()       |
| `named_pipe_writer.c`  | Writer creates a FIFO and sends messages         |
| `named_pipe_reader.c`  | Reader opens the FIFO and receives messages      |

## How to Build & Run

```bash
# Build (from the ipc/ directory)
make pipes

# Or compile manually:
gcc -Wall -Wextra -o unnamed_pipe unnamed_pipe.c
gcc -Wall -Wextra -o named_pipe_writer named_pipe_writer.c
gcc -Wall -Wextra -o named_pipe_reader named_pipe_reader.c

# Run unnamed pipe (single program, forks internally)
./unnamed_pipe

# Run named pipe (two separate terminals)
# Terminal 1:
./named_pipe_writer
# Terminal 2:
./named_pipe_reader
```

## Key POSIX Functions

| Function    | Header        | Purpose                                    |
|-------------|---------------|--------------------------------------------|
| `pipe()`    | `<unistd.h>`  | Create an unnamed pipe (two file descriptors) |
| `mkfifo()`  | `<sys/stat.h>`| Create a named pipe (FIFO) in the filesystem  |
| `open()`    | `<fcntl.h>`   | Open a named pipe for reading or writing      |
| `read()`    | `<unistd.h>`  | Read data from a pipe                         |
| `write()`   | `<unistd.h>`  | Write data to a pipe                          |
| `close()`   | `<unistd.h>`  | Close a file descriptor                       |
| `unlink()`  | `<unistd.h>`  | Remove a named pipe from the filesystem       |

## Advantages ✅

1. **Simple to use** — minimal setup, familiar read/write interface
2. **Automatic synchronization** — read() blocks when empty, write() blocks when full
3. **No explicit cleanup needed** (unnamed pipes) — destroyed when processes exit
4. **Kernel-managed buffering** — typically 64KB, handled transparently
5. **Atomic writes** — writes ≤ PIPE_BUF (4096 bytes) are guaranteed atomic

## Disadvantages ❌

1. **Unidirectional** — data flows one way only (need two pipes for bidirectional)
2. **Unnamed pipes: related processes only** — can't use between arbitrary programs
3. **No message boundaries** — it's a byte stream, you must implement your own framing
4. **Limited capacity** — pipe buffer is finite (64KB typical); large writes block
5. **No persistence** — data is lost if not read before processes exit
6. **No random access** — strictly FIFO, can't seek or rewind

## When to Use Pipes

### ✅ Good Use Cases
- **Shell pipelines**: `ls | grep .c | wc -l` — this is pipes in action!
- **Parent-child communication**: Spawning a worker process and streaming data to it
- **Simple producer-consumer**: One process generates data, another processes it
- **Log forwarding**: Sending log output from one process to another for processing

### ❌ Avoid When
- You need **bidirectional** communication → use sockets
- You need to communicate **across machines** → use sockets
- You need **message boundaries** → use message queues
- You need **high-throughput shared data** → use shared memory
- You need **persistence** → use message queues or files

## Common Pitfalls

1. **Forgetting to close unused ends** → causes deadlocks (reader never gets EOF)
2. **Not calling pipe() before fork()** → child won't inherit the file descriptors
3. **Writing to a pipe with no readers** → process receives SIGPIPE and dies
4. **Assuming read() returns complete messages** → it's a byte stream, not message-oriented
