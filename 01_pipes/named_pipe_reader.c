/*
 * =============================================================================
 * NAMED PIPE (FIFO) - Reader Process
 * =============================================================================
 *
 * This is the reader side of the named pipe example.
 * Run the writer first, then run this reader in a separate terminal.
 *
 * Usage:
 *   Terminal 1: $ ./named_pipe_writer    (blocks until reader connects)
 *   Terminal 2: $ ./named_pipe_reader    (connects and receives messages)
 * =============================================================================
 */

#include <stdio.h>      /* printf, perror                                    */
#include <stdlib.h>     /* exit, EXIT_SUCCESS, EXIT_FAILURE                  */
#include <fcntl.h>      /* open, O_RDONLY                                    */
#include <unistd.h>     /* read, close                                       */

#define FIFO_PATH "/tmp/ipc_demo_fifo"
#define BUFFER_SIZE 256

int main(void)
{
    int fd;
    char buffer[BUFFER_SIZE];

    /* -----------------------------------------------------------------------
     * Step 1: Open the FIFO for reading
     * -----------------------------------------------------------------------
     * open(path, O_RDONLY):
     *   - Opens the existing FIFO created by the writer
     *   - BLOCKS until a writer opens the other end
     *
     * We don't call mkfifo() here because the writer already created it.
     * If the FIFO doesn't exist, open() will fail with ENOENT.
     */
    printf("[READER] Opening FIFO for reading (will block until writer connects)...\n");

    fd = open(FIFO_PATH, O_RDONLY);

    if (fd == -1) {
        perror("open");
        printf("[READER] Make sure the writer is running first!\n");
        exit(EXIT_FAILURE);
    }

    printf("[READER] Connected to writer! Waiting for messages...\n\n");

    /* -----------------------------------------------------------------------
     * Step 2: Read messages in a loop until EOF
     * -----------------------------------------------------------------------
     * We read in a loop because:
     *   - The writer sends multiple messages with sleep() between them
     *   - read() may return partial data (less than BUFFER_SIZE)
     *   - read() returns 0 when all writers have closed their end (EOF)
     */
    ssize_t bytes_read;

    while ((bytes_read = read(fd, buffer, BUFFER_SIZE - 1)) > 0) {
        /*
         * read() returns:
         *   > 0: number of bytes read (success)
         *     0: EOF — all writers have closed the FIFO
         *    -1: error
         *
         * We read up to BUFFER_SIZE - 1 to leave room for '\0'.
         *
         * Note: Since the writer includes '\0' in each message, we might
         * receive multiple null-terminated strings in a single read().
         * For simplicity, we just print what we got. In production code,
         * you'd parse the buffer to extract individual messages.
         */

        buffer[bytes_read] = '\0';  /* Safety: ensure null termination       */

        printf("[READER] Received %zd bytes: \"%s\"\n", bytes_read, buffer);
    }

    if (bytes_read == -1) {
        perror("read");
        close(fd);
        exit(EXIT_FAILURE);
    }

    /*
     * If we reach here, read() returned 0 (EOF).
     * This means the writer closed its end of the FIFO.
     */
    printf("\n[READER] Writer disconnected (EOF). Closing.\n");

    /* -----------------------------------------------------------------------
     * Step 3: Clean up
     * -----------------------------------------------------------------------
     */
    close(fd);
    /*
     * We don't unlink() here because the writer handles cleanup.
     * Only one process should be responsible for removing the FIFO.
     */

    return EXIT_SUCCESS;
}
