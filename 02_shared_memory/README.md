# Shared Memory - POSIX IPC

## What is Shared Memory?

Shared memory is the **fastest** IPC mechanism. Instead of copying data between
processes (like pipes and message queues do), shared memory allows multiple
processes to access the **same physical memory region** directly.

```
Process A                    Process B
┌──────────┐                ┌──────────┐
│ Virtual  │                │ Virtual  │
│ Address  │                │ Address  │
│ Space    │                │ Space    │
│          │                │          │
│  ptr ────┼───┐        ┌──┼──── ptr  │
└──────────┘   │        │  └──────────┘
               ▼        ▼
         ┌─────────────────┐
         │  Shared Memory  │  ← Same physical memory!
         │  (in RAM)       │
         └─────────────────┘
```

Both processes read/write through their own pointers, but the data is in the
same physical location. No copying, no system calls for data transfer.

**Shared memory is inherently bidirectional** — any process that maps the region
with `PROT_READ | PROT_WRITE` can both read and write. Unlike pipes (which are
one-way), shared memory allows true two-way communication through the same
memory region. The examples below show a simple writer→reader flow, but in
practice both processes can freely read and modify the shared data.

## Files in This Directory

| File           | Description                                          |
|----------------|------------------------------------------------------|
| `shm_writer.c`        | Creates shared memory, writes data, waits, cleans up     |
| `shm_reader.c`        | Opens shared memory, reads data written by writer        |
| `shm_bidirectional.c` | **Bidirectional** ping-pong with POSIX semaphores (new!) |

## How to Build & Run

```bash
# Build (from the ipc/ directory)
make shared_memory

# Or compile manually (note: -lrt is needed for shm_open):
gcc -Wall -Wextra -o shm_writer shm_writer.c -lrt
gcc -Wall -Wextra -o shm_reader shm_reader.c -lrt
gcc -Wall -Wextra -o shm_bidirectional shm_bidirectional.c -lrt -lpthread

# Run one-way example (two separate terminals):
# Terminal 1:
./shm_writer
# Terminal 2 (within 10 seconds):
./shm_reader

# Run bidirectional example (single terminal — uses fork()):
./shm_bidirectional
```

## Key POSIX Functions

| Function       | Header          | Purpose                                  |
|----------------|-----------------|------------------------------------------|
| `shm_open()`   | `<sys/mman.h>`  | Create/open a shared memory object       |
| `ftruncate()`  | `<unistd.h>`    | Set the size of the shared memory        |
| `mmap()`       | `<sys/mman.h>`  | Map shared memory into process address space |
| `munmap()`     | `<sys/mman.h>`  | Unmap shared memory from address space   |
| `shm_unlink()` | `<sys/mman.h>`  | Remove the shared memory object          |

## The Lifecycle of Shared Memory

```
shm_open()     →  Creates the object (like creating a file)
                   Appears in /dev/shm/ on Linux
       ↓
ftruncate()    →  Sets the size (object starts at 0 bytes)
       ↓
mmap()         →  Maps it into your address space
                   Returns a pointer you can use directly
       ↓
[use pointer]  →  Read/write like normal memory
                   NO system calls needed for data transfer!
       ↓
munmap()       →  Removes the mapping from your address space
       ↓
shm_unlink()   →  Removes the object from /dev/shm/
                   Memory freed when last mapping is removed
```

## Advantages ✅

1. **Fastest IPC** — zero-copy, direct memory access, no system calls for data transfer
2. **Bidirectional** — both processes can read AND write the same region (unlike pipes)
3. **Random access** — unlike pipes, you can read/write any part of the shared region
4. **Large data support** — can share megabytes or gigabytes of data efficiently
5. **Flexible** — can share any data structure (structs, arrays, etc.)
6. **Persistent** — survives process crashes (until shm_unlink or reboot)
7. **Multiple readers/writers** — any number of processes can map the same region

## Disadvantages ❌

1. **No built-in synchronization** — YOU must handle race conditions with semaphores/mutexes
2. **Complex** — more setup code than pipes or message queues
3. **No message boundaries** — it's raw memory, not message-oriented
4. **Same machine only** — can't share memory across network (use sockets instead)
5. **Security concerns** — any process with permissions can access the data
6. **Cleanup responsibility** — must explicitly shm_unlink() or memory leaks persist until reboot
7. **Debugging difficulty** — race conditions in shared memory are notoriously hard to debug

## When to Use Shared Memory

### ✅ Good Use Cases
- **High-frequency data sharing**: Real-time systems, audio/video processing
- **Large dataset sharing**: Database buffer pools, image processing pipelines
- **Shared state**: Multiple processes need to read/update the same data structure
- **Memory-mapped files**: Using mmap() with regular files for persistent shared data
- **Producer-consumer with high throughput**: When pipe bandwidth is insufficient

### ❌ Avoid When
- You need **simple, one-way data flow** → use pipes (much simpler)
- You need **message boundaries** → use message queues
- You need **network communication** → use sockets
- You can't handle **synchronization complexity** → use message queues or pipes
- You need **small, infrequent data exchange** → overhead of setup isn't worth it

## Debugging Tips

```bash
# List shared memory objects on Linux:
ls -la /dev/shm/

# Remove a leaked shared memory object:
rm /dev/shm/ipc_demo_shm

# Check shared memory with ipcs (for System V shared memory):
ipcs -m
```

## Synchronization Note

The examples use a simple `ready` flag for synchronization. In production code,
use proper POSIX synchronization primitives:

```c
#include <semaphore.h>

// Named semaphore (works across unrelated processes)
sem_t *sem = sem_open("/my_sem", O_CREAT, 0666, 0);
sem_wait(sem);    // Block until signaled
sem_post(sem);    // Signal the semaphore
sem_close(sem);
sem_unlink("/my_sem");
```
