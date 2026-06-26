/*
 * =============================================================================
 * UNIX DOMAIN SOCKET - Client
 * =============================================================================
 *
 * This is the client side of the Unix domain socket example.
 * It connects to the server's socket file and exchanges messages.
 *
 * The client lifecycle is simpler than the server:
 *   1. socket()  — Create the socket
 *   2. connect() — Connect to the server's socket path
 *   3. write()/read() — Exchange data
 *   4. close()   — Close the connection
 *
 * No bind() or listen() needed — the client just connects.
 *
 * Run the server first, then this client:
 *   Terminal 1: ./unix_server
 *   Terminal 2: ./unix_client
 *
 * Compile: gcc -Wall -Wextra -o unix_client unix_client.c
 * =============================================================================
 */

#include <stdio.h>        /* printf, perror                                  */
#include <stdlib.h>       /* exit, EXIT_SUCCESS, EXIT_FAILURE                */
#include <string.h>       /* memset, strlen                                  */
#include <unistd.h>       /* read, write, close                              */
#include <sys/socket.h>   /* socket, connect                                 */
#include <sys/un.h>       /* struct sockaddr_un                              */

/* Must match the server's socket path! */
#define SOCKET_PATH "/tmp/ipc_demo_unix.sock"
#define BUFFER_SIZE 256

int main(void)
{
    int sock_fd;
    struct sockaddr_un server_addr;
    char buffer[BUFFER_SIZE];

    /* -----------------------------------------------------------------------
     * Step 1: Create the socket
     * -----------------------------------------------------------------------
     * Same as the server: AF_UNIX domain, SOCK_STREAM type.
     * The client creates its own socket, then connects it to the server.
     */
    sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);

    if (sock_fd == -1) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    printf("[CLIENT] Socket created (fd=%d)\n", sock_fd);

    /* -----------------------------------------------------------------------
     * Step 2: Set up the server address and connect
     * -----------------------------------------------------------------------
     * connect(fd, addr, addrlen):
     *   - fd:      our socket file descriptor
     *   - addr:    the server's address (socket path)
     *   - addrlen: size of the address structure
     *
     * connect() establishes a connection to the server.
     * It BLOCKS until the server accepts the connection.
     *
     * If the server isn't running, connect() fails with ECONNREFUSED
     * or ENOENT (socket file doesn't exist).
     */
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sun_family = AF_UNIX;
    strncpy(server_addr.sun_path, SOCKET_PATH, sizeof(server_addr.sun_path) - 1);

    printf("[CLIENT] Connecting to %s...\n", SOCKET_PATH);

    if (connect(sock_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
        perror("connect");
        printf("[CLIENT] Make sure the server is running first!\n");
        close(sock_fd);
        exit(EXIT_FAILURE);
    }

    printf("[CLIENT] Connected to server!\n");

    /* -----------------------------------------------------------------------
     * Step 3: Send a message to the server
     * -----------------------------------------------------------------------
     * write() on a connected socket sends data to the other end.
     * Sockets are BIDIRECTIONAL — both sides can read and write.
     */
    const char *message = "Hello from Unix domain socket client!";

    ssize_t bytes_written = write(sock_fd, message, strlen(message));

    if (bytes_written == -1) {
        perror("write");
        close(sock_fd);
        exit(EXIT_FAILURE);
    }

    printf("[CLIENT] Sent (%zd bytes): \"%s\"\n", bytes_written, message);

    /* -----------------------------------------------------------------------
     * Step 4: Read the server's response
     * -----------------------------------------------------------------------
     * read() on a connected socket receives data from the other end.
     */
    ssize_t bytes_read = read(sock_fd, buffer, BUFFER_SIZE - 1);

    if (bytes_read == -1) {
        perror("read");
    } else if (bytes_read == 0) {
        printf("[CLIENT] Server closed the connection.\n");
    } else {
        buffer[bytes_read] = '\0';
        printf("[CLIENT] Received (%zd bytes): \"%s\"\n", bytes_read, buffer);
    }

    /* -----------------------------------------------------------------------
     * Step 5: Close the socket
     * -----------------------------------------------------------------------
     * close() terminates the connection. The server's read() will
     * return 0 (EOF) when we close our end.
     *
     * The client doesn't need to unlink() anything — only the server
     * manages the socket file.
     */
    close(sock_fd);

    printf("[CLIENT] Connection closed. Done.\n");

    return EXIT_SUCCESS;
}
