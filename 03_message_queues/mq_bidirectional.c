/*
 * =============================================================================
 * POSIX MESSAGE QUEUES - Bidirectional Communication
 * =============================================================================
 *
 * YOUR QUESTION:
 *   "Message queues are also bidirectional, right? How is synchronization
 *    maintained? How can we make sure both parties don't write to the queue
 *    at the same time?"
 *
 * GREAT NEWS: Message queues handle this MUCH more elegantly than shared memory!
 *
 * =============================================================================
 * KEY INSIGHT: WHY MESSAGE QUEUES DON'T HAVE THE SAME PROBLEM
 * =============================================================================
 *
 * With SHARED MEMORY:
 *   - Both processes access the SAME memory location
 *   - If both write simultaneously → DATA CORRUPTION
 *   - YOU must add semaphores/mutexes to prevent this
 *   - YOU must design separate memory regions
 *
 * With MESSAGE QUEUES:
 *   - The KERNEL manages the queue internally
 *   - mq_send() and mq_receive() are ATOMIC operations
 *   - Both processes CAN write to the same queue at the same time — it's SAFE!
 *   - The kernel handles all locking internally
 *   - Each message is a discrete, complete unit (no partial reads/writes)
 *
 * So the answer is: BOTH parties CAN write to the queue at the same time,
 * and it's perfectly safe! The kernel serializes the operations internally.
 *
 * =============================================================================
 * BUT: BIDIRECTIONAL COMMUNICATION STILL NEEDS DESIGN
 * =============================================================================
 *
 * Even though concurrent writes are safe, bidirectional communication has
 * a DESIGN challenge: How does each process know which messages are for it?
 *
 * There are TWO common approaches:
 *
 *   APPROACH 1: TWO SEPARATE QUEUES (recommended, used in this example)
 *     - Queue A: Process 1 → Process 2 (P1 sends, P2 receives)
 *     - Queue B: Process 2 → Process 1 (P2 sends, P1 receives)
 *     - Clean separation, no confusion about message ownership
 *     - Each process reads from its own "inbox"
 *
 *   APPROACH 2: SINGLE QUEUE WITH MESSAGE TYPES
 *     - One queue, but messages include a "type" or "destination" field
 *     - Both processes read from the same queue, filter by type
 *     - More complex, risk of reading someone else's message
 *     - System V message queues support this natively (msgrcv with type)
 *     - POSIX message queues do NOT have built-in type filtering
 *
 * We use APPROACH 1 because it's cleaner and more robust.
 *
 * =============================================================================
 * COMPARISON: Message Queue vs Shared Memory Synchronization
 * =============================================================================
 *
 *   Feature              | Shared Memory          | Message Queue
 *   ---------------------|------------------------|---------------------------
 *   Concurrent writes    | UNSAFE (race condition)| SAFE (kernel serializes)
 *   Synchronization      | YOU provide (semaphore)| KERNEL provides (built-in)
 *   Data corruption risk | HIGH without sync      | NONE (atomic operations)
 *   Message boundaries   | NONE (raw bytes)       | YES (each send = 1 msg)
 *   Partial read/write   | POSSIBLE (dangerous)   | IMPOSSIBLE (all or nothing)
 *   Bidirectional design | Separate buffers + sems| Two queues (simple!)
 *   Speed                | FASTEST (zero-copy)    | Slower (kernel copy)
 *   Blocking support     | Manual (sem_wait)      | Built-in (mq_receive blocks)
 *
 * =============================================================================
 *
 * Compile: gcc -Wall -Wextra -o mq_bidirectional mq_bidirectional.c -lrt
 * Run:     ./mq_bidirectional
 * =============================================================================
 */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <mqueue.h>
#include <sys/wait.h>

/*
 * TWO QUEUES — one for each direction.
 *
 * Think of them as two one-way mailboxes:
 *   MQ_P_TO_C: Parent's outbox / Child's inbox
 *   MQ_C_TO_P: Child's outbox / Parent's inbox
 *
 *   Parent                          Child
 *   ┌──────────┐                   ┌──────────┐
 *   │          │  MQ_P_TO_C        │          │
 *   │ mq_send()├──────────────────►│mq_receive│
 *   │          │                   │          │
 *   │mq_receive│◄──────────────────┤ mq_send()│
 *   │          │  MQ_C_TO_P        │          │
 *   └──────────┘                   └──────────┘
 */
#define MQ_P_TO_C  "/ipc_mq_parent_to_child"
#define MQ_C_TO_P  "/ipc_mq_child_to_parent"
#define MSG_SIZE   256
#define MAX_MSGS   10

/*
 * ==========================================================================
 * PARENT PROCESS: Sends questions, receives answers
 * ==========================================================================
 */
static void run_parent(mqd_t send_q, mqd_t recv_q)
{
    char buffer[MSG_SIZE];

    /* Messages the parent will send */
    const char *questions[] = {
        "Hello child! How are you?",
        "What's the answer to life, the universe, and everything?",
        "Goodbye!",
        NULL
    };

    for (int i = 0; questions[i] != NULL; i++) {
        /*
         * STEP 1: Send a message to the child via MQ_P_TO_C
         *
         * mq_send(mqdes, msg_ptr, msg_len, priority):
         *   - mqdes:    queue descriptor (from mq_open)
         *   - msg_ptr:  pointer to the message data
         *   - msg_len:  length of the message in bytes
         *   - priority: message priority (0 = lowest)
         *
         * THIS IS ATOMIC AND THREAD-SAFE:
         *   - Even if the child calls mq_send() on a DIFFERENT queue
         *     at the exact same time, there's NO conflict
         *   - Even if another process calls mq_send() on the SAME queue
         *     at the exact same time, the kernel serializes them safely
         *   - The message is either fully sent or not at all
         *
         * If the queue is full, mq_send() BLOCKS until space is available
         * (unless O_NONBLOCK is set, in which case it returns EAGAIN).
         */
        printf("[PARENT] Sending: \"%s\"\n", questions[i]);
        if (mq_send(send_q, questions[i], strlen(questions[i]) + 1, 0) == -1) {
            perror("parent mq_send");
            return;
        }

        /*
         * STEP 2: Receive the child's reply from MQ_C_TO_P
         *
         * mq_receive(mqdes, msg_ptr, msg_len, priority_ptr):
         *   - mqdes:       queue descriptor
         *   - msg_ptr:     buffer to receive into
         *   - msg_len:     buffer size (MUST be >= mq_msgsize!)
         *   - priority_ptr: receives the message's priority (NULL = don't care)
         *
         * THIS BLOCKS until a message is available:
         *   - No busy-waiting, no polling, no CPU waste
         *   - The kernel wakes us up when the child sends a reply
         *   - Compare this to shared memory where we had to use
         *     semaphores (sem_wait) to achieve the same thing!
         *
         * The message is REMOVED from the queue after receiving.
         * Each mq_receive() gets exactly ONE complete message.
         */
        ssize_t bytes = mq_receive(recv_q, buffer, MSG_SIZE, NULL);
        if (bytes == -1) {
            perror("parent mq_receive");
            return;
        }
        printf("[PARENT] Received reply: \"%s\"\n\n", buffer);
    }
}

/*
 * ==========================================================================
 * CHILD PROCESS: Receives questions, sends answers
 * ==========================================================================
 */
static void run_child(mqd_t recv_q, mqd_t send_q)
{
    char buffer[MSG_SIZE];

    /* Replies the child will send */
    const char *answers[] = {
        "Hi parent! I'm doing great!",
        "42, obviously!",
        "Bye parent! Take care!",
    };

    for (int i = 0; i < 3; i++) {
        /*
         * STEP 1: Receive a message from the parent via MQ_P_TO_C
         *
         * mq_receive() BLOCKS here until the parent sends something.
         * This is the built-in synchronization — no semaphores needed!
         *
         * KEY DIFFERENCE FROM SHARED MEMORY:
         *   Shared memory: sem_wait(sem_child) — we added this ourselves
         *   Message queue: mq_receive() — blocking is BUILT IN
         *
         * The kernel guarantees:
         *   1. We get a COMPLETE message (no partial reads)
         *   2. The message was FULLY written by the sender
         *   3. No other process can "steal" this message from us
         *      (each message is delivered to exactly one receiver)
         */
        ssize_t bytes = mq_receive(recv_q, buffer, MSG_SIZE, NULL);
        if (bytes == -1) {
            perror("child mq_receive");
            return;
        }
        printf("  [CHILD] Received: \"%s\"\n", buffer);

        /*
         * STEP 2: Send a reply to the parent via MQ_C_TO_P
         *
         * We're writing to a DIFFERENT queue than the one we read from.
         * But even if we wrote to the SAME queue, it would be safe!
         *
         * WHY IS CONCURRENT WRITING SAFE?
         *   The kernel uses internal locks on the queue data structure.
         *   When Process A calls mq_send():
         *     1. Kernel acquires the queue's internal lock
         *     2. Kernel copies the message into the queue buffer
         *     3. Kernel releases the lock
         *   If Process B calls mq_send() at the same time:
         *     1. Kernel tries to acquire the lock — it's held by A
         *     2. Process B WAITS until A's send completes
         *     3. Then B acquires the lock and sends its message
         *
         *   This all happens INSIDE the kernel — you never see it.
         *   From your perspective, both sends "just work."
         */
        printf("  [CHILD] Replying: \"%s\"\n", answers[i]);
        if (mq_send(send_q, answers[i], strlen(answers[i]) + 1, 0) == -1) {
            perror("child mq_send");
            return;
        }
    }
}

int main(void)
{
    mqd_t p_to_c, c_to_p;

    printf("=== Bidirectional Message Queue Communication ===\n");
    printf("=== (No semaphores needed — kernel handles sync!) ===\n\n");

    /*
     * -----------------------------------------------------------------------
     * Step 1: Set queue attributes
     * -----------------------------------------------------------------------
     * mq_attr defines the queue's capacity:
     *   - mq_maxmsg:  maximum number of messages the queue can hold
     *   - mq_msgsize: maximum size of each message in bytes
     *
     * These are set at creation time and CANNOT be changed later.
     * If you need different limits, you must create a new queue.
     */
    struct mq_attr attr;
    attr.mq_flags   = 0;          /* Flags (0 = blocking mode)              */
    attr.mq_maxmsg  = MAX_MSGS;   /* Max messages in queue                  */
    attr.mq_msgsize = MSG_SIZE;    /* Max size of each message               */
    attr.mq_curmsgs = 0;          /* Current messages (ignored for mq_open) */

    /*
     * -----------------------------------------------------------------------
     * Step 2: Create TWO message queues (one per direction)
     * -----------------------------------------------------------------------
     *
     * WHY TWO QUEUES instead of one?
     *
     * With ONE queue, both processes send AND receive on the same queue.
     * Problem: The parent might accidentally receive its OWN message
     * instead of the child's reply! POSIX message queues don't have
     * message "types" or "destinations" — any receiver gets the next
     * highest-priority message, regardless of who sent it.
     *
     * With TWO queues:
     *   - Parent SENDS to p_to_c, RECEIVES from c_to_p
     *   - Child SENDS to c_to_p, RECEIVES from p_to_c
     *   - No confusion about message ownership
     *   - Clean, simple, robust
     *
     * NOTE: System V message queues (msgget/msgsnd/msgrcv) DO support
     * message types, allowing filtering on a single queue. But POSIX
     * message queues are generally preferred for new code.
     */

    /* Remove any leftover queues from previous runs */
    mq_unlink(MQ_P_TO_C);
    mq_unlink(MQ_C_TO_P);

    p_to_c = mq_open(MQ_P_TO_C, O_CREAT | O_RDWR, 0666, &attr);
    c_to_p = mq_open(MQ_C_TO_P, O_CREAT | O_RDWR, 0666, &attr);

    if (p_to_c == (mqd_t)-1 || c_to_p == (mqd_t)-1) {
        perror("mq_open");
        exit(EXIT_FAILURE);
    }

    printf("[INFO] Two message queues created:\n");
    printf("[INFO]   %s (parent → child)\n", MQ_P_TO_C);
    printf("[INFO]   %s (child → parent)\n\n", MQ_C_TO_P);

    /*
     * -----------------------------------------------------------------------
     * Step 3: Fork and communicate
     * -----------------------------------------------------------------------
     *
     * After fork(), both processes inherit the queue descriptors.
     * Each process uses one queue for sending and the other for receiving.
     *
     * SYNCHRONIZATION IS AUTOMATIC:
     *   - mq_receive() blocks until a message is available
     *   - mq_send() blocks if the queue is full
     *   - No semaphores, no mutexes, no busy-waiting
     *   - The kernel handles everything!
     *
     * Compare this to shared memory where we needed:
     *   - sem_open() to create semaphores
     *   - sem_wait() / sem_post() to coordinate
     *   - Careful struct design with separate buffers
     *   - Memory barrier concerns
     *
     * Message queues trade SPEED for SIMPLICITY:
     *   - Slower (data copied to/from kernel)
     *   - But MUCH simpler (no sync code needed)
     */
    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        exit(EXIT_FAILURE);
    }

    if (pid == 0) {
        /* ---------- CHILD PROCESS ---------- */
        /* Child receives from p_to_c, sends to c_to_p */
        run_child(p_to_c, c_to_p);

        mq_close(p_to_c);
        mq_close(c_to_p);
        exit(EXIT_SUCCESS);

    } else {
        /* ---------- PARENT PROCESS ---------- */
        /* Parent sends to p_to_c, receives from c_to_p */
        run_parent(p_to_c, c_to_p);

        /* Wait for child to finish */
        waitpid(pid, NULL, 0);

        /* Cleanup — close and remove both queues */
        mq_close(p_to_c);
        mq_close(c_to_p);
        mq_unlink(MQ_P_TO_C);
        mq_unlink(MQ_C_TO_P);

        printf("=== Both queues cleaned up. Done. ===\n");
    }

    return EXIT_SUCCESS;
}

/*
 * ==========================================================================
 * SUMMARY: WHY MESSAGE QUEUES ARE EASIER FOR BIDIRECTIONAL IPC
 * ==========================================================================
 *
 * SHARED MEMORY (what we did before):
 *   ┌─────────────────────────────────────────────────────────┐
 *   │  1. Create shared memory (shm_open + mmap)             │
 *   │  2. Design struct with SEPARATE buffers per direction   │
 *   │  3. Create SEMAPHORES for synchronization               │
 *   │  4. Carefully sem_wait/sem_post around every read/write │
 *   │  5. Handle memory barriers and visibility               │
 *   │  6. Clean up: munmap + shm_unlink + sem_unlink          │
 *   └─────────────────────────────────────────────────────────┘
 *   Complexity: HIGH    Speed: FASTEST    Sync: MANUAL
 *
 * MESSAGE QUEUES (this example):
 *   ┌─────────────────────────────────────────────────────────┐
 *   │  1. Create two queues (mq_open × 2)                    │
 *   │  2. Send with mq_send(), receive with mq_receive()     │
 *   │  3. That's it! Kernel handles all synchronization.      │
 *   └─────────────────────────────────────────────────────────┘
 *   Complexity: LOW     Speed: MODERATE   Sync: AUTOMATIC
 *
 * WHEN TO CHOOSE WHICH:
 *   - Need SPEED (video/audio, real-time)? → Shared memory + semaphores
 *   - Need SIMPLICITY (commands, events)?  → Message queues
 *   - Need MESSAGE BOUNDARIES?             → Message queues
 *   - Need PRIORITIES?                     → Message queues
 *   - Need to share LARGE data?            → Shared memory
 *   - Need NETWORK support?                → Sockets (neither of these)
 * ==========================================================================
 */
