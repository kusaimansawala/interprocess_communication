/*
 * =============================================================================
 * POSIX MESSAGE QUEUE - Receiver Process
 * =============================================================================
 *
 * This is the receiver side of the message queue example.
 * It opens the queue created by the sender and receives all messages.
 *
 * Key observation: Messages arrive in PRIORITY order, not the order
 * they were sent! This is a fundamental feature of message queues.
 *
 * Run the sender first to populate the queue, then run this receiver:
 *   Terminal 1: ./mq_sender
 *   Terminal 2: ./mq_receiver
 *
 * Or run the receiver first — it will block waiting for messages.
 *
 * Compile: gcc -Wall -Wextra -o mq_receiver mq_receiver.c -lrt
 * =============================================================================
 */

#include <stdio.h>       /* printf, perror                                   */
#include <stdlib.h>      /* exit, EXIT_SUCCESS, EXIT_FAILURE                 */
#include <fcntl.h>       /* O_RDONLY                                         */
#include <sys/stat.h>    /* mode constants                                   */
#include <mqueue.h>      /* mq_open, mq_receive, mq_close, mq_unlink,
                            mq_getattr                                       */

/* Must match the sender's definitions! */
#define MQ_NAME "/ipc_demo_mq"
#define MAX_MSG_SIZE 256

int main(void)
{
    mqd_t mq;
    struct mq_attr attr;
    char msg_buffer[MAX_MSG_SIZE + 1];  /* +1 for safety null terminator     */
    unsigned int priority;               /* Will hold the message's priority  */
    int msg_count = 0;

    /* -----------------------------------------------------------------------
     * Step 1: Open the existing message queue
     * -----------------------------------------------------------------------
     * mq_open(name, O_RDONLY):
     *   - O_RDONLY: open for receiving only
     *   - No O_CREAT: queue must already exist (sender creates it)
     *   - No mode/attr needed when not creating
     *
     * If the queue doesn't exist, mq_open() fails with ENOENT.
     */
    mq = mq_open(MQ_NAME, O_RDONLY);

    if (mq == (mqd_t)-1) {
        perror("mq_open");
        printf("[RECEIVER] Make sure the sender has run first!\n");
        exit(EXIT_FAILURE);
    }

    printf("[RECEIVER] Message queue opened: %s\n", MQ_NAME);

    /* -----------------------------------------------------------------------
     * Step 2: Get queue attributes to see how many messages are waiting
     * -----------------------------------------------------------------------
     * mq_getattr(mq, &attr):
     *   - Fills the mq_attr struct with current queue properties
     *   - mq_curmsgs tells us how many messages are in the queue right now
     */
    if (mq_getattr(mq, &attr) == -1) {
        perror("mq_getattr");
        mq_close(mq);
        exit(EXIT_FAILURE);
    }

    printf("[RECEIVER] Queue status:\n");
    printf("[RECEIVER]   Max messages:     %ld\n", attr.mq_maxmsg);
    printf("[RECEIVER]   Max message size: %ld bytes\n", attr.mq_msgsize);
    printf("[RECEIVER]   Messages waiting: %ld\n", attr.mq_curmsgs);
    printf("\n");

    /* -----------------------------------------------------------------------
     * Step 3: Receive all messages from the queue
     * -----------------------------------------------------------------------
     * mq_receive(mq, msg_ptr, msg_len, &priority):
     *   - mq:       message queue descriptor
     *   - msg_ptr:  buffer to store the received message
     *   - msg_len:  size of the buffer (MUST be >= mq_msgsize!)
     *   - priority: pointer to store the message's priority (can be NULL)
     *
     * Returns the number of bytes in the received message.
     * Returns -1 on error.
     *
     * CRITICAL: msg_len must be >= attr.mq_msgsize, or mq_receive()
     * fails with EMSGSIZE. This is a common mistake!
     *
     * mq_receive() always returns the HIGHEST PRIORITY message first.
     * If multiple messages have the same priority, FIFO order is used.
     *
     * If the queue is empty, mq_receive() BLOCKS until a message arrives.
     * Use O_NONBLOCK to get EAGAIN error instead of blocking.
     */

    /* We know how many messages are waiting, so receive exactly that many */
    long total_messages = attr.mq_curmsgs;

    if (total_messages == 0) {
        printf("[RECEIVER] No messages in queue. Waiting for one message...\n");
        /* Will block here until sender sends a message */
        ssize_t bytes = mq_receive(mq, msg_buffer, MAX_MSG_SIZE, &priority);
        if (bytes == -1) {
            perror("mq_receive");
            mq_close(mq);
            exit(EXIT_FAILURE);
        }
        msg_buffer[bytes] = '\0';
        printf("[RECEIVER] Message #1 (priority %u, %zd bytes): \"%s\"\n",
               priority, bytes, msg_buffer);
        msg_count = 1;
    } else {
        /* Receive all waiting messages */
        for (long i = 0; i < total_messages; i++) {
            ssize_t bytes = mq_receive(mq, msg_buffer, MAX_MSG_SIZE, &priority);
            /*
             * mq_receive() parameters:
             *   - msg_buffer: where to store the message
             *   - MAX_MSG_SIZE: buffer size (must be >= mq_msgsize)
             *   - &priority: output parameter — the message's priority
             *
             * The priority tells us how urgent this message was.
             * Messages come out highest-priority-first.
             */

            if (bytes == -1) {
                perror("mq_receive");
                mq_close(mq);
                exit(EXIT_FAILURE);
            }

            msg_buffer[bytes] = '\0';  /* Ensure null termination            */
            msg_count++;

            printf("[RECEIVER] Message #%d (priority %u, %zd bytes): \"%s\"\n",
                   msg_count, priority, bytes, msg_buffer);
        }
    }

    printf("\n[RECEIVER] Total messages received: %d\n", msg_count);
    printf("[RECEIVER] Notice: messages arrived in PRIORITY order!\n");
    printf("[RECEIVER]   Priority 5 first, then 3, then 2, then 1.\n");

    /* -----------------------------------------------------------------------
     * Step 4: Clean up — close and remove the queue
     * -----------------------------------------------------------------------
     */
    mq_close(mq);
    /*
     * mq_close(mq):
     *   - Closes our descriptor
     *   - Queue still exists in the kernel
     */

    mq_unlink(MQ_NAME);
    /*
     * mq_unlink(name):
     *   - Removes the message queue from the system
     *   - Like unlink() for files — removes the name
     *   - If other processes have it open, they can continue using it
     *     until they call mq_close()
     *   - The queue is actually destroyed when the last descriptor is closed
     *
     * If you forget mq_unlink(), the queue persists until reboot!
     * You can manually clean it up:
     *   rm /dev/mqueue/ipc_demo_mq
     *
     * Or list all message queues:
     *   ls -la /dev/mqueue/
     */

    printf("[RECEIVER] Queue closed and unlinked. Done.\n");

    return EXIT_SUCCESS;
}
