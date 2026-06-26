/*
 * =============================================================================
 * POSIX SHARED MEMORY - Bidirectional Communication (Single Program, 2 Processes)
 * =============================================================================
 *
 * This example demonstrates the REAL challenge you asked about:
 *
 *   "What happens if both processes try to write at the same time?"
 *
 * ANSWER: You get a RACE CONDITION — corrupted, unpredictable data.
 *
 * SOLUTION: There are two complementary strategies:
 *
 *   Strategy 1: SEPARATE MEMORY REGIONS
 *     Divide the shared memory into distinct areas:
 *       - Region A: Process 1 writes, Process 2 reads
 *       - Region B: Process 2 writes, Process 1 reads
 *     This avoids write-write conflicts entirely.
 *
 *   Strategy 2: SYNCHRONIZATION with semaphores
 *     Use POSIX semaphores to coordinate access:
 *       - sem_wait() = "wait until it's my turn"
 *       - sem_post() = "signal the other process that it's their turn"
 *
 * This example uses BOTH strategies together for a robust "ping-pong"
 * conversation between a parent and child process.
 *
 * SHARED MEMORY LAYOUT:
 *   ┌─────────────────────────────────────────────────┐
 *   │  parent_to_child[256]  ← Parent writes here     │
 *   │  child_to_parent[256]  ← Child writes here      │
 *   │  turn (int)            ← Whose turn it is       │
 *   │  done (int)            ← Conversation over flag │
 *   └─────────────────────────────────────────────────┘
 *
 * SEMAPHORE FLOW (ping-pong):
 *   Parent writes → posts sem_child → waits on sem_parent
 *   Child reads   → writes reply    → posts sem_parent → waits on sem_child
 *
 * Compile: gcc -Wall -Wextra -o shm_bidirectional shm_bidirectional.c -lrt -lpthread
 * Run:     ./shm_bidirectional
 * =============================================================================
 */

#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <semaphore.h>

#define SHM_NAME     "/ipc_bidir_shm"
#define SEM_PARENT   "/ipc_sem_parent"   /* Signals parent that it's their turn */
#define SEM_CHILD    "/ipc_sem_child"    /* Signals child that it's their turn  */
#define MSG_SIZE     256

/*
 * ==========================================================================
 * THE SHARED DATA STRUCTURE
 * ==========================================================================
 *
 * KEY DESIGN: We use SEPARATE BUFFERS for each direction.
 *
 *   parent_to_child[] — ONLY the parent writes here, ONLY the child reads
 *   child_to_parent[] — ONLY the child writes here, ONLY the parent reads
 *
 * This eliminates write-write conflicts on the data buffers.
 * The 'turn' and 'done' fields are protected by semaphores.
 *
 * WHY THIS MATTERS:
 *   If both processes wrote to the SAME buffer simultaneously:
 *     - Process A writes "Hello" (5 bytes)
 *     - Process B writes "World" (5 bytes) at the same time
 *     - Result could be "HWorl", "Hellod", or any garbage mix
 *     - This is a DATA RACE — undefined behavior in C!
 *
 *   With separate buffers:
 *     - Parent writes "Hello" to parent_to_child → safe, child isn't writing here
 *     - Child writes "World" to child_to_parent → safe, parent isn't writing here
 *     - No conflict possible on the data itself
 */
typedef struct {
    char parent_to_child[MSG_SIZE];  /* Parent writes, child reads           */
    char child_to_parent[MSG_SIZE];  /* Child writes, parent reads           */
    int  turn;                       /* 0 = parent's turn, 1 = child's turn  */
    int  done;                       /* 1 = conversation is over             */
} shared_bidir_t;


/*
 * ==========================================================================
 * PARENT PROCESS: Sends messages, reads replies
 * ==========================================================================
 */
static void run_parent(shared_bidir_t *shm, sem_t *sem_p, sem_t *sem_c)
{
    /* Messages the parent will send */
    const char *messages[] = {
        "Hello child! How are you?",
        "I'm doing great too! What's 6 * 7?",
        "Correct! Goodbye!",
        NULL  /* Sentinel — marks end of conversation */
    };

    for (int i = 0; messages[i] != NULL; i++) {
        /*
         * STEP 1: Write our message to the parent_to_child buffer.
         *
         * This is SAFE because:
         *   - We own this buffer (child never writes here)
         *   - The child is blocked on sem_wait(sem_c), so it's not
         *     reading this buffer yet
         */
        printf("[PARENT] Writing: \"%s\"\n", messages[i]);
        strncpy(shm->parent_to_child, messages[i], MSG_SIZE - 1);
        shm->parent_to_child[MSG_SIZE - 1] = '\0';

        /* Mark if this is the last message */
        if (messages[i + 1] == NULL) {
            shm->done = 1;
        }

        /*
         * STEP 2: Signal the child — "I've written, your turn to read & reply"
         *
         * sem_post(sem_c):
         *   - Increments the semaphore value from 0 to 1
         *   - This UNBLOCKS the child (which is waiting in sem_wait(sem_c))
         *   - Think of it as: "Hey child, wake up! There's data for you."
         */
        sem_post(sem_c);

        /*
         * STEP 3: Wait for the child's reply
         *
         * sem_wait(sem_p):
         *   - If semaphore value is 0, BLOCKS until child calls sem_post(sem_p)
         *   - If semaphore value is > 0, decrements it and continues
         *   - Think of it as: "I'll sleep until the child signals me."
         *
         * This is MUCH better than polling (while loop with usleep):
         *   - No CPU wasted spinning
         *   - Guaranteed memory visibility (semaphores act as memory barriers)
         *   - No race conditions
         */
        sem_wait(sem_p);

        /*
         * STEP 4: Read the child's reply from child_to_parent buffer.
         *
         * This is SAFE because:
         *   - The child has finished writing (it called sem_post before we got here)
         *   - We only READ this buffer, never write to it
         */
        printf("[PARENT] Received reply: \"%s\"\n\n", shm->child_to_parent);
    }
}


/*
 * ==========================================================================
 * CHILD PROCESS: Reads messages, sends replies
 * ==========================================================================
 */
static void run_child(shared_bidir_t *shm, sem_t *sem_p, sem_t *sem_c)
{
    /* Replies the child will send (matched to parent's messages) */
    const char *replies[] = {
        "Hi parent! I'm fine, thanks!",
        "42, of course!",
        "Bye parent! See you next time!",
    };

    for (int i = 0; ; i++) {
        /*
         * STEP 1: Wait for the parent to write a message
         *
         * sem_wait(sem_c):
         *   - BLOCKS until parent calls sem_post(sem_c)
         *   - The child sleeps here, using ZERO CPU
         *   - When it wakes up, the parent's message is guaranteed to be
         *     fully written (semaphore provides a memory barrier)
         */
        sem_wait(sem_c);

        /*
         * STEP 2: Read the parent's message from parent_to_child buffer.
         *
         * SAFE because parent has finished writing (it called sem_post).
         */
        printf("  [CHILD] Received: \"%s\"\n", shm->parent_to_child);

        /*
         * STEP 3: Write our reply to child_to_parent buffer.
         *
         * SAFE because parent is blocked on sem_wait(sem_p) and
         * never writes to this buffer anyway.
         */
        if (i < 3) {
            printf("  [CHILD] Replying: \"%s\"\n", replies[i]);
            strncpy(shm->child_to_parent, replies[i], MSG_SIZE - 1);
            shm->child_to_parent[MSG_SIZE - 1] = '\0';
        }

        /*
         * STEP 4: Signal the parent — "I've read your message and written my reply"
         */
        sem_post(sem_p);

        /* Check if conversation is over */
        if (shm->done) {
            printf("  [CHILD] Conversation ended.\n");
            break;
        }
    }
}


int main(void)
{
    int shm_fd;
    shared_bidir_t *shm;
    sem_t *sem_p, *sem_c;

    printf("=== Bidirectional Shared Memory with Semaphore Synchronization ===\n\n");

    /* -----------------------------------------------------------------------
     * Step 1: Create shared memory
     * ----------------------------------------------------------------------- */
    shm_fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
    if (shm_fd == -1) { perror("shm_open"); exit(EXIT_FAILURE); }

    if (ftruncate(shm_fd, sizeof(shared_bidir_t)) == -1) {
        perror("ftruncate"); exit(EXIT_FAILURE);
    }

    /*
     * IMPORTANT: Both parent and child map with PROT_READ | PROT_WRITE.
     * Both CAN read and write to the entire region.
     * But by CONVENTION (our struct design), each only writes to its own buffer.
     *
     * The semaphores enforce the TIMING (who goes when).
     * The struct design enforces the LOCATION (who writes where).
     * Together, they prevent all race conditions.
     */
    shm = (shared_bidir_t *)mmap(NULL, sizeof(shared_bidir_t),
                                  PROT_READ | PROT_WRITE, MAP_SHARED,
                                  shm_fd, 0);
    if (shm == MAP_FAILED) { perror("mmap"); exit(EXIT_FAILURE); }

    close(shm_fd);

    /* Initialize shared memory to zeros */
    memset(shm, 0, sizeof(shared_bidir_t));

    /* -----------------------------------------------------------------------
     * Step 2: Create named semaphores
     * -----------------------------------------------------------------------
     *
     * sem_open(name, oflag, mode, initial_value):
     *   - name: Must start with '/' (appears in /dev/shm/ on Linux)
     *   - O_CREAT: Create if doesn't exist
     *   - mode: Permissions (0666 = rw for all)
     *   - initial_value: Starting count
     *
     * We initialize BOTH to 0:
     *   - sem_parent = 0 → parent starts blocked (waits for child's reply)
     *   - sem_child  = 0 → child starts blocked (waits for parent's message)
     *
     * The parent kicks things off by writing first, then posting sem_child.
     *
     * WHY NAMED SEMAPHORES?
     *   Named semaphores (sem_open) work across unrelated processes.
     *   Unnamed semaphores (sem_init) only work with shared memory or threads.
     *   We use named ones here for clarity, but either would work since
     *   we're using fork() and shared memory.
     */
    sem_p = sem_open(SEM_PARENT, O_CREAT, 0666, 0);
    sem_c = sem_open(SEM_CHILD,  O_CREAT, 0666, 0);

    if (sem_p == SEM_FAILED || sem_c == SEM_FAILED) {
        perror("sem_open"); exit(EXIT_FAILURE);
    }

    /* -----------------------------------------------------------------------
     * Step 3: Fork — parent and child communicate via shared memory
     * -----------------------------------------------------------------------
     *
     * After fork():
     *   - Both processes have the shared memory mapped at the same address
     *   - Both have the semaphores open
     *   - Writes by one process are IMMEDIATELY visible to the other
     *     (because MAP_SHARED maps the same physical pages)
     *
     * The semaphores ensure that:
     *   1. The writer finishes BEFORE the reader starts reading
     *   2. The reader finishes BEFORE the writer overwrites
     *   3. Memory changes are properly flushed (semaphores act as barriers)
     */
    pid_t pid = fork();

    if (pid == -1) {
        perror("fork"); exit(EXIT_FAILURE);
    }

    if (pid == 0) {
        /* ---------- CHILD PROCESS ---------- */
        run_child(shm, sem_p, sem_c);

        /* Child cleanup */
        munmap(shm, sizeof(shared_bidir_t));
        sem_close(sem_p);
        sem_close(sem_c);
        exit(EXIT_SUCCESS);

    } else {
        /* ---------- PARENT PROCESS ---------- */
        run_parent(shm, sem_p, sem_c);

        /* Wait for child to finish */
        waitpid(pid, NULL, 0);

        /* Parent cleanup — remove all IPC resources */
        munmap(shm, sizeof(shared_bidir_t));
        shm_unlink(SHM_NAME);
        sem_close(sem_p);
        sem_close(sem_c);
        sem_unlink(SEM_PARENT);
        sem_unlink(SEM_CHILD);

        printf("\n=== All IPC resources cleaned up. ===\n");
    }

    return EXIT_SUCCESS;
}

/*
 * ==========================================================================
 * SUMMARY: WHY BOTH STRATEGIES ARE NEEDED
 * ==========================================================================
 *
 * STRATEGY 1 — Separate memory regions (struct design):
 *   ┌──────────────────────────────────────────────┐
 *   │  parent_to_child[]  ← Parent WRITES here     │  No write-write
 *   │  child_to_parent[]  ← Child WRITES here      │  conflict possible!
 *   └──────────────────────────────────────────────┘
 *
 * STRATEGY 2 — Semaphore synchronization (timing):
 *   Parent writes → sem_post(child) → sem_wait(parent)
 *   Child reads   → writes reply    → sem_post(parent) → sem_wait(child)
 *
 *   This ensures:
 *   ✓ Writer finishes before reader starts (no read-during-write)
 *   ✓ Reader finishes before writer overwrites (no write-during-read)
 *   ✓ Memory visibility guaranteed (semaphores are memory barriers)
 *
 * WITHOUT SYNCHRONIZATION, even with separate buffers, you could have:
 *   - Parent reads child_to_parent BEFORE child finishes writing → garbage
 *   - Child reads parent_to_child BEFORE parent finishes writing → garbage
 *
 * WITHOUT SEPARATE BUFFERS, even with synchronization:
 *   - Both could write to the same buffer in the same "turn" → corruption
 *   - You'd need a mutex to protect every single read/write → slower
 *
 * BOTH TOGETHER = safe, efficient bidirectional shared memory IPC.
 * ==========================================================================
 */
