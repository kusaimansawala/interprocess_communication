/*
 * =============================================================================
 * POSIX MESSAGE QUEUE - Sender Process
 * =============================================================================
 *
 * Message queues provide a way to send discrete, structured messages between
 * processes. Unlike pipes (byte streams), message queues preserve message
 * boundaries — each mq_send() corresponds to exactly one mq_receive().
 *
 * Key Features:
 *   - Messages have PRIORITIES (higher priority = delivered first)
 *   - Messages have BOUNDARIES (each send = one complete message)
 *   - Queue PERSISTS in the kernel until explicitly removed
 *   - Works between UNRELATED processes (like named pipes)
 *   - Configurable maximum message size and queue depth
 *
 * POSIX vs System V Message Queues:
 *   - POSIX: mq_open, mq_send, mq_receive (cleaner API, recommended)
 *   - System V: msgget, msgsnd, msgrcv (older, more complex)
 *   - This example uses the POSIX API
 *
 * Compile: gcc -Wall -Wextra -o mq_sender mq_sender.c -lrt
 * The -lrt flag links the POSIX real-time library.
 *
 * Run:
 *   Terminal 1: ./mq_sender
 *   Terminal 2: ./mq_receiver
 * (Order doesn't matter — messages persist in the queue!)
 * =============================================================================
 */

#include <stdio.h>       /* printf, perror, snprintf                         */
#include <stdlib.h>      /* exit, EXIT_SUCCESS, EXIT_FAILURE                 */
#include <string.h>      /* strlen                                           */
#include <fcntl.h>       /* O_CREAT, O_WRONLY                                */
#include <sys/stat.h>    /* mode constants                                   */
#include <mqueue.h>      /* mq_open, mq_send, mq_close, mq_unlink           */
#include <unistd.h>      /* sleep                                            */

/*
 * Message queue name — must start with '/' (POSIX requirement).
 * On Linux, message queues appear under /dev/mqueue/
 * So "/ipc_demo_mq" becomes /dev/mqueue/ipc_demo_mq
 */
#define MQ_NAME "/ipc_demo_mq"

/*
 * Maximum message size in bytes. Each message can be up to this size.
 * This must match between sender and receiver.
 */
#define MAX_MSG_SIZE 256

/*
 * Maximum number of messages that can be queued at once.
 * If the queue is full, mq_send() will BLOCK until space is available.
 */
#define MAX_MSG_COUNT 10

int main(void)
{
    mqd_t mq;
    /*
     * mqd_t is the message queue descriptor type.
     * It's similar to a file descriptor (int) but specifically for
     * message queues. Used in all subsequent mq_* calls.
     */

    struct mq_attr attr;
    /*
     * struct mq_attr defines the queue's properties:
     *   - mq_flags:    0 or O_NONBLOCK
     *   - mq_maxmsg:   Maximum number of messages in the queue
     *   - mq_msgsize:  Maximum size of each message (bytes)
     *   - mq_curmsgs:  Current number of messages (read-only)
     */

    char msg_buffer[MAX_MSG_SIZE];

    /* -----------------------------------------------------------------------
     * Step 1: Configure the message queue attributes
     * -----------------------------------------------------------------------
     */
    attr.mq_flags   = 0;              /* Blocking mode (default)             */
    attr.mq_maxmsg  = MAX_MSG_COUNT;  /* Max 10 messages in queue            */
    attr.mq_msgsize = MAX_MSG_SIZE;   /* Each message up to 256 bytes        */
    attr.mq_curmsgs = 0;              /* Currently 0 messages (ignored on create) */

    /*
     * Note on mq_maxmsg limits:
     * Linux has a system-wide limit: /proc/sys/fs/mqueue/msg_max
     * Default is usually 10. To increase:
     *   echo 100 > /proc/sys/fs/mqueue/msg_max  (requires root)
     *
     * If you set mq_maxmsg higher than the limit, mq_open() fails
     * with EINVAL (unless you're root).
     */

    /* -----------------------------------------------------------------------
     * Step 2: Create/open the message queue
     * -----------------------------------------------------------------------
     * mq_open(name, oflag, mode, attr):
     *   - name:  Queue name (must start with '/')
     *   - oflag: O_CREAT  = create if doesn't exist
     *            O_WRONLY  = open for sending only
     *   - mode:  Permission bits (0666 = rw-rw-rw-)
     *   - attr:  Queue attributes (NULL = use defaults)
     *
     * Returns a message queue descriptor (mqd_t).
     * Returns (mqd_t)-1 on error.
     */
    mq = mq_open(MQ_NAME, O_CREAT | O_WRONLY, 0666, &attr);

    if (mq == (mqd_t)-1) {
        perror("mq_open");
        exit(EXIT_FAILURE);
    }

    printf("[SENDER] Message queue opened: %s\n", MQ_NAME);
    printf("[SENDER] Max messages: %ld, Max message size: %ld bytes\n",
           attr.mq_maxmsg, attr.mq_msgsize);

    /* -----------------------------------------------------------------------
     * Step 3: Send messages with different priorities
     * -----------------------------------------------------------------------
     * mq_send(mq, msg_ptr, msg_len, priority):
     *   - mq:       message queue descriptor
     *   - msg_ptr:  pointer to the message data
     *   - msg_len:  length of the message (must be <= mq_msgsize)
     *   - priority: message priority (0 = lowest, higher = more urgent)
     *
     * Returns 0 on success, -1 on error.
     *
     * IMPORTANT: Messages are delivered in PRIORITY ORDER, not FIFO!
     * Higher priority messages are received first. Within the same
     * priority, messages are delivered in FIFO order.
     *
     * If the queue is full, mq_send() BLOCKS until space is available.
     * Use O_NONBLOCK to get EAGAIN error instead of blocking.
     */

    /* Send a low-priority message first */
    snprintf(msg_buffer, MAX_MSG_SIZE,
             "Low priority message (sent first)");
    if (mq_send(mq, msg_buffer, strlen(msg_buffer) + 1, 1) == -1) {
        /*
         * strlen + 1 includes the null terminator.
         * Priority = 1 (low)
         */
        perror("mq_send");
        mq_close(mq);
        exit(EXIT_FAILURE);
    }
    printf("[SENDER] Sent (priority 1): \"%s\"\n", msg_buffer);

    /* Send a high-priority message second */
    snprintf(msg_buffer, MAX_MSG_SIZE,
             "HIGH PRIORITY message (sent second, received first!)");
    if (mq_send(mq, msg_buffer, strlen(msg_buffer) + 1, 5) == -1) {
        /* Priority = 5 (high) — this will be received BEFORE priority 1 */
        perror("mq_send");
        mq_close(mq);
        exit(EXIT_FAILURE);
    }
    printf("[SENDER] Sent (priority 5): \"%s\"\n", msg_buffer);

    /* Send a medium-priority message third */
    snprintf(msg_buffer, MAX_MSG_SIZE,
             "Medium priority message (sent third)");
    if (mq_send(mq, msg_buffer, strlen(msg_buffer) + 1, 3) == -1) {
        /* Priority = 3 (medium) */
        perror("mq_send");
        mq_close(mq);
        exit(EXIT_FAILURE);
    }
    printf("[SENDER] Sent (priority 3): \"%s\"\n", msg_buffer);

    /* Send a few more messages at the same priority to show FIFO within priority */
    for (int i = 1; i <= 3; i++) {
        snprintf(msg_buffer, MAX_MSG_SIZE,
                 "Regular message #%d (priority 2)", i);
        if (mq_send(mq, msg_buffer, strlen(msg_buffer) + 1, 2) == -1) {
            perror("mq_send");
            mq_close(mq);
            exit(EXIT_FAILURE);
        }
        printf("[SENDER] Sent (priority 2): \"%s\"\n", msg_buffer);
    }

    printf("\n[SENDER] All messages sent! Total: 6 messages\n");
    printf("[SENDER] Run './mq_receiver' to receive them.\n");
    printf("[SENDER] Notice: they arrive in PRIORITY order, not send order!\n");

    /* -----------------------------------------------------------------------
     * Step 4: Close the message queue
     * -----------------------------------------------------------------------
     * mq_close(mq):
     *   - Closes the descriptor (like close() for files)
     *   - Does NOT remove the queue — messages persist!
     *   - Other processes can still open and use the queue
     *
     * This is different from mq_unlink(), which removes the queue.
     * We let the receiver handle cleanup (mq_unlink).
     */
    mq_close(mq);

    printf("[SENDER] Queue closed (messages persist for receiver).\n");

    return EXIT_SUCCESS;
}
