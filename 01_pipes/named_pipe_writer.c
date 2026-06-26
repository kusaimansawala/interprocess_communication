/*
 * =============================================================================
 * NAMED PIPE (FIFO) - Writer Process
 * =============================================================================
 *
 * A named pipe (FIFO) is like an unnamed pipe, but it has a name in the
 * filesystem. This means UNRELATED processes can communicate — they don't
 * need to be parent-child.
 *
 * Key Differences from Unnamed Pipes:
 *   - Has a path in the filesystem (e.g., /tmp/my_fifo)
 *   - Created with mkfifo() instead of pipe()
 *   - Any process that knows the path can open it
 *   - Persists in the filesystem until explicitly removed (unlink)
 *   - Still unidirectional and follows FIFO ordering
 *
 * How it works:
 *   1. Writer creates the FIFO with mkfifo()
 *   2. Writer opens it for writing — this BLOCKS until a reader opens it
 *   3. Reader opens it for reading — this BLOCKS until a writer opens it
 *   4. Once both ends are open, data flows from writer to reader
 *
 * Run this writer first (it will block waiting for a reader):
 *   $ ./named_pipe_writer
 * Then in another terminal:
 *   $ ./named_pipe_reader
 * =============================================================================
 */

#include <stdio.h>      /* printf, perror                                    */
#include <stdlib.h>     /* exit, EXIT_SUCCESS, EXIT_FAILURE                  */
#include <string.h>     /* strlen                                            */
#include <fcntl.h>      /* open, O_WRONLY                                    */
#include <sys/stat.h>   /* mkfifo, mode constants (S_IRUSR, etc.)           */
#include <unistd.h>     /* write, close, unlink                              */
#include <errno.h>      /* errno, EEXIST                                     */

#define FIFO_PATH "/tmp/ipc_demo_fifo"

int main(void)
{
    int fd;
    const char *messages[] = {
        "Message 1: Hello from the writer!",
        "Message 2: Named pipes are great for IPC.",
        "Message 3: This is the last message. Goodbye!",
    };
    int num_messages = sizeof(messages) / sizeof(messages[0]);

    /* -----------------------------------------------------------------------
     * Step 1: Create the FIFO (named pipe) in the filesystem
     * -----------------------------------------------------------------------
     * mkfifo(path, mode):
     *   - path: filesystem path where the FIFO will appear
     *   - mode: permission bits (like chmod), e.g., 0666 = rw-rw-rw-
     *
     * Returns 0 on success, -1 on error.
     *
     * If the FIFO already exists, mkfifo() fails with errno == EEXIST.
     * We handle this gracefully — it's fine to reuse an existing FIFO.
     */
    if (mkfifo(FIFO_PATH, 0666) == -1) {
        if (errno == EEXIST) {
            printf("[WRITER] FIFO already exists at %s, reusing it.\n", FIFO_PATH);
        } else {
            perror("mkfifo");
            exit(EXIT_FAILURE);
        }
    } else {
        printf("[WRITER] FIFO created at %s\n", FIFO_PATH);
    }
    /*
     * After mkfifo(), you can see the FIFO in the filesystem:
     *   $ ls -l /tmp/ipc_demo_fifo
     *   prw-rw-rw- 1 user user 0 ... /tmp/ipc_demo_fifo
     *
     * The 'p' at the beginning indicates it's a pipe (FIFO).
     * The file has zero size — data is buffered in kernel memory, not on disk.
     */

    /* -----------------------------------------------------------------------
     * Step 2: Open the FIFO for writing
     * -----------------------------------------------------------------------
     * open(path, flags):
     *   - O_WRONLY: open for writing only
     *
     * IMPORTANT: This call BLOCKS until another process opens the FIFO
     * for reading. This is the "rendezvous" behavior of FIFOs — both
     * ends must be open before either can proceed.
     *
     * If you don't want blocking, use O_WRONLY | O_NONBLOCK, but then
     * open() will fail with ENXIO if no reader is connected yet.
     */
    printf("[WRITER] Opening FIFO for writing (will block until reader connects)...\n");

    fd = open(FIFO_PATH, O_WRONLY);

    if (fd == -1) {
        perror("open");
        exit(EXIT_FAILURE);
    }

    printf("[WRITER] Reader connected! Sending messages...\n");

    /* -----------------------------------------------------------------------
     * Step 3: Write messages to the FIFO
     * -----------------------------------------------------------------------
     * write() works exactly like writing to a regular file or unnamed pipe.
     * Each write is atomic if the data is <= PIPE_BUF (typically 4096 bytes).
     * This means short messages won't get interleaved with other writers.
     */
    for (int i = 0; i < num_messages; i++) {
        ssize_t bytes_written = write(fd, messages[i], strlen(messages[i]) + 1);
        /*
         * We write strlen + 1 to include the null terminator '\0'.
         * This makes it easier for the reader to know where each
         * message ends. In production, you'd use a proper framing
         * protocol (length prefix, delimiter, etc.).
         */

        if (bytes_written == -1) {
            perror("write");
            close(fd);
            exit(EXIT_FAILURE);
        }

        printf("[WRITER] Sent (%zd bytes): \"%s\"\n", bytes_written, messages[i]);
        sleep(1);  /* Pause between messages so you can see them arrive */
    }

    /* -----------------------------------------------------------------------
     * Step 4: Clean up
     * -----------------------------------------------------------------------
     */
    close(fd);
    /*
     * close() releases the file descriptor. When the last writer closes,
     * the reader will get EOF (read returns 0).
     */

    unlink(FIFO_PATH);
    /*
     * unlink() removes the FIFO from the filesystem.
     * Without this, the FIFO file would persist even after both
     * processes exit. It's good practice to clean up.
     *
     * Note: unlink() only removes the name. If another process still
     * has the FIFO open, it can continue using it until it closes.
     */

    printf("[WRITER] Done. FIFO removed.\n");

    return EXIT_SUCCESS;
}
