/*
 * =============================================================================
 * UNNAMED PIPE (Anonymous Pipe) - POSIX IPC
 * =============================================================================
 *
 * An unnamed pipe is the simplest IPC mechanism. It creates a unidirectional
 * communication channel between a parent process and its child process.
 *
 * Key Concepts:
 *   - pipe() creates two file descriptors: fd[0] for reading, fd[1] for writing
 *   - Data flows in ONE direction only (half-duplex)
 *   - Only works between related processes (parent-child)
 *   - Data is buffered in kernel memory (typically 64KB on Linux)
 *   - When all writers close their end, readers get EOF (read returns 0)
 *   - When all readers close their end, writers get SIGPIPE
 *
 * This example: Parent sends a message to child through a pipe.
 * =============================================================================
 */

#include <stdio.h>      /* printf, perror                                    */
#include <stdlib.h>     /* exit, EXIT_SUCCESS, EXIT_FAILURE                  */
#include <string.h>     /* strlen                                            */
#include <unistd.h>     /* pipe, fork, read, write, close                    */
#include <sys/wait.h>   /* waitpid                                           */

#define BUFFER_SIZE 256

int main(void)
{
    int pipefd[2];
    /*
     * pipefd[2] is an array of two file descriptors:
     *   pipefd[0] = read end of the pipe
     *   pipefd[1] = write end of the pipe
     *
     * Think of it like a physical pipe:
     *   Data goes IN through pipefd[1] (write end)
     *   Data comes OUT through pipefd[0] (read end)
     */

    pid_t pid;
    char buffer[BUFFER_SIZE];
    const char *message = "Hello from parent process! This came through a pipe.";

    /* -----------------------------------------------------------------------
     * Step 1: Create the pipe BEFORE forking
     * -----------------------------------------------------------------------
     * pipe() must be called before fork() so that both parent and child
     * inherit the same file descriptors. After fork(), both processes have
     * copies of pipefd[0] and pipefd[1].
     */
    if (pipe(pipefd) == -1) {
        perror("pipe");       /* Print descriptive error message              */
        exit(EXIT_FAILURE);
    }

    printf("[INFO] Pipe created successfully.\n");
    printf("[INFO] Read end: fd=%d, Write end: fd=%d\n", pipefd[0], pipefd[1]);

    /* -----------------------------------------------------------------------
     * Step 2: Fork to create a child process
     * -----------------------------------------------------------------------
     * fork() creates an exact copy of the current process.
     *   - Returns 0 in the child process
     *   - Returns child's PID in the parent process
     *   - Returns -1 on error
     *
     * After fork(), BOTH processes have copies of pipefd[0] and pipefd[1].
     * Each process must close the end it doesn't use.
     */
    pid = fork();

    if (pid == -1) {
        perror("fork");
        exit(EXIT_FAILURE);
    }

    if (pid == 0) {
        /* =================================================================
         * CHILD PROCESS (Reader)
         * =================================================================
         * The child will READ from the pipe, so it:
         *   1. Closes the WRITE end (pipefd[1]) — it won't write anything
         *   2. Reads data from the READ end (pipefd[0])
         *   3. Closes the READ end when done
         */

        close(pipefd[1]);
        /*
         * Why close the write end?
         * - If the child keeps pipefd[1] open, the pipe will never signal
         *   EOF because there's still a potential writer.
         * - read() would block forever waiting for more data.
         * - Always close the end you don't use!
         */

        printf("[CHILD] Waiting to read from pipe...\n");

        ssize_t bytes_read = read(pipefd[0], buffer, BUFFER_SIZE - 1);
        /*
         * read(fd, buffer, count):
         *   - fd: file descriptor to read from (our pipe's read end)
         *   - buffer: where to store the data
         *   - count: maximum bytes to read (leave room for null terminator)
         *
         * Returns:
         *   - Number of bytes actually read (may be less than count)
         *   - 0 if EOF (all writers closed their end)
         *   - -1 on error
         *
         * read() BLOCKS if the pipe is empty but writers still exist.
         */

        if (bytes_read == -1) {
            perror("read");
            close(pipefd[0]);
            exit(EXIT_FAILURE);
        }

        buffer[bytes_read] = '\0';  /* Null-terminate the string             */

        printf("[CHILD] Received %zd bytes: \"%s\"\n", bytes_read, buffer);

        close(pipefd[0]);           /* Done reading, close the read end      */
        exit(EXIT_SUCCESS);

    } else {
        /* =================================================================
         * PARENT PROCESS (Writer)
         * =================================================================
         * The parent will WRITE to the pipe, so it:
         *   1. Closes the READ end (pipefd[0]) — it won't read anything
         *   2. Writes data to the WRITE end (pipefd[1])
         *   3. Closes the WRITE end when done (signals EOF to reader)
         */

        close(pipefd[0]);
        /*
         * Why close the read end?
         * - The parent doesn't need to read from the pipe.
         * - Keeping unused file descriptors open wastes resources.
         * - It's a best practice to close what you don't use.
         */

        printf("[PARENT] Writing message to pipe...\n");

        ssize_t bytes_written = write(pipefd[1], message, strlen(message));
        /*
         * write(fd, buffer, count):
         *   - fd: file descriptor to write to (our pipe's write end)
         *   - buffer: data to write
         *   - count: number of bytes to write
         *
         * Returns:
         *   - Number of bytes actually written
         *   - -1 on error (e.g., broken pipe if no readers)
         *
         * write() BLOCKS if the pipe buffer is full (typically 64KB).
         */

        if (bytes_written == -1) {
            perror("write");
            close(pipefd[1]);
            exit(EXIT_FAILURE);
        }

        printf("[PARENT] Wrote %zd bytes to pipe.\n", bytes_written);

        close(pipefd[1]);
        /*
         * Closing the write end is CRITICAL:
         * - It signals EOF to the reader (child's read() returns 0)
         * - Without this, the child would block forever in read()
         */

        /* Wait for child to finish to avoid zombie processes */
        waitpid(pid, NULL, 0);
        /*
         * waitpid(pid, status, options):
         *   - pid: which child to wait for
         *   - status: where to store exit status (NULL = don't care)
         *   - options: 0 = block until child exits
         *
         * Without waitpid(), the child becomes a "zombie" process after
         * it exits — it stays in the process table until the parent
         * acknowledges its termination.
         */

        printf("[PARENT] Child process finished. Exiting.\n");
    }

    return EXIT_SUCCESS;
}
