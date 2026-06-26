# Message Queues - POSIX IPC

## What is a Message Queue?

A message queue is a kernel-managed list of messages that processes can send to
and receive from. Unlike pipes (byte streams), message queues preserve **message
boundaries** and support **priorities**.

```
Sender Process                              Receiver Process
┌──────────┐     ┌─────────────────────┐    ┌──────────┐
│          │     │   Message Queue     │    │          │
│ mq_send()├────►│ ┌───┐┌───┐┌───┐┌───┐├───►│mq_receive│
│          │     │ │P:5││P:3││P:2││P:1│ │    │          │
└──────────┘     │ └───┘└───┘└───┘└───┘│    └──────────┘
                 └─────────────────────┘
                 Messages delivered highest
                 priority first!
```

Each `mq_send()` creates exactly one message. Each `mq_receive()` retrieves
exactly one complete message. No partial reads, no message merging.

## Files in This Directory

| File                  | Description                                        |
|-----------------------|----------------------------------------------------|
| `mq_sender.c`         | Creates queue, sends 6 messages with varying priorities |
| `mq_receiver.c`       | Opens queue, receives messages (priority order!)   |
| `mq_bidirectional.c`  | **Bidirectional** ping-pong using two queues (new!) |

## How to Build & Run

```bash
# Build (from the ipc/ directory)
make message_queues

# Or compile manually (note: -lrt is needed):
gcc -Wall -Wextra -o mq_sender mq_sender.c -lrt
gcc -Wall -Wextra -o mq_receiver mq_receiver.c -lrt

# Run (order doesn't matter — messages persist in the queue!):
# Terminal 1:
./mq_sender
# Terminal 2:
./mq_receiver

# Or run sender first, then receiver — messages wait in the queue
```

## Key POSIX Functions

| Function        | Header        | Purpose                                |
|-----------------|---------------|----------------------------------------|
| `mq_open()`     | `<mqueue.h>`  | Create/open a message queue            |
| `mq_send()`     | `<mqueue.h>`  | Send a message to the queue            |
| `mq_receive()`  | `<mqueue.h>`  | Receive a message from the queue       |
| `mq_getattr()`  | `<mqueue.h>`  | Get queue attributes (size, count)     |
| `mq_setattr()`  | `<mqueue.h>`  | Set queue attributes (e.g., nonblock)  |
| `mq_close()`    | `<mqueue.h>`  | Close the queue descriptor             |
| `mq_unlink()`   | `<mqueue.h>`  | Remove the queue from the system       |
| `mq_notify()`   | `<mqueue.h>`  | Register for async notification        |

## Message Priority System

Messages are delivered in **priority order**, not FIFO:

```
Send order:                    Receive order:
1. "Low"     (priority 1)     1. "High"    (priority 5)  ← highest first
2. "High"    (priority 5)     2. "Medium"  (priority 3)
3. "Medium"  (priority 3)     3. "Regular" (priority 2)
4. "Regular" (priority 2)     4. "Low"     (priority 1)  ← lowest last
```

Within the same priority level, messages follow FIFO order.

## Advantages ✅

1. **Message boundaries preserved** — each send = one complete message (no framing needed)
2. **Priority support** — urgent messages can jump the queue
3. **Persistence** — messages survive sender crash (until mq_unlink or reboot)
4. **Decoupled** — sender and receiver don't need to run simultaneously
5. **Works between unrelated processes** — any process can open the queue by name
6. **Blocking and non-blocking modes** — flexible for different use cases
7. **Async notification** — mq_notify() can signal when a message arrives
8. **Kernel-managed** — no synchronization needed (kernel handles it)

## Disadvantages ❌

1. **Slower than shared memory** — data is copied to/from kernel space
2. **Fixed maximum message size** — set at creation time, can't be changed
3. **Fixed maximum queue depth** — limited by system settings
4. **System-wide limits** — Linux limits on queue count and sizes
5. **Same machine only** — can't send messages across network
6. **Overhead** — each send/receive is a system call (context switch)
7. **No streaming** — not suitable for continuous data flow (use pipes)

## When to Use Message Queues

### ✅ Good Use Cases
- **Task distribution**: Distributing work items to worker processes
- **Event notification**: Sending events between loosely coupled components
- **Command/control**: Sending commands to daemon processes
- **Logging**: Collecting log messages from multiple processes
- **Priority-based processing**: When some messages are more urgent than others
- **Decoupled architectures**: When sender and receiver have different lifecycles

### ❌ Avoid When
- You need **continuous data streaming** → use pipes
- You need **high-throughput data sharing** → use shared memory
- You need **network communication** → use sockets
- You need **very large messages** → use shared memory (message size is limited)
- You need **bidirectional conversation** → use sockets (or two queues)

## System Limits (Linux)

```bash
# View current limits:
cat /proc/sys/fs/mqueue/msg_max        # Max messages per queue (default: 10)
cat /proc/sys/fs/mqueue/msgsize_max    # Max message size (default: 8192)
cat /proc/sys/fs/mqueue/queues_max     # Max queues system-wide (default: 256)

# List existing message queues:
ls -la /dev/mqueue/

# Remove a leaked queue:
rm /dev/mqueue/ipc_demo_mq
```

## Common Pitfalls

1. **Buffer too small for mq_receive()** → must be >= `mq_msgsize`, not just the actual message size
2. **Forgetting -lrt** → linker error: undefined reference to `mq_open`
3. **Queue name without leading '/'** → `mq_open()` fails with EINVAL
4. **Exceeding system limits** → `mq_open()` fails with EINVAL or EMFILE
5. **Forgetting mq_unlink()** → queue persists until reboot, consuming kernel resources
