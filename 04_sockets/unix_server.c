/*
 * =============================================================================
 * UNIX DOMAIN SOCKET - Server
 * =============================================================================
 *
 * Unix domain sockets are used for IPC between processes on the SAME machine.
 * They use the socket API (same as network sockets) but communicate through
 * the filesystem instead of the network stack — making them faster than TCP.
 *
 * Two types of Unix domain sockets:
 *   - SOCK_STREAM: Connection-oriented, reliable, ordered (like TCP)
 *   - SOCK_DGRAM:  Connectionless, message-oriented (like UDP)
 *
 * This example uses SOCK_STREAM (connection-oriented).
 *
 * The socket lifecycle (server side):
 *   1. socket()  — Create the socket
 *   2. bind()    — Bind to a filesystem path
 *   3. listen()  — Start listening for connections
 *   4. accept()  — Accept an incoming connection
 *   5. read()/write() — Exchange data
 *   6. close()   — Close the connection
 *   7. unlink()  — Remove the socket file
 *
 * Compile: gcc -Wall -Wextra -o unix_server unix_server.c
 * Run:
 *   Terminal 1: ./unix_server
 *   Terminal 2: ./unix_client
 * =============================================================================
 */

#include <stdio.h>        /* printf, perror                                  */
#include <stdlib.h>       /* exit, EXIT_SUCCESS, EXIT_FAILURE                */
#include <string.h>       /* memset, strlen, strcmp                          */
#include <unistd.h>       /* read, write, close, unlink                      */
#include <sys/socket.h>   /* socket, bind, listen, accept                    */
#include <sys/un.h>       /* struct sockaddr_un (Unix domain address)        */

/*
 * Path for the Unix domain socket file.
 * This file is created by bind() and acts as the "address" for the socket.
 * It appears in the filesystem but doesn't contain data — it's a special file.
 */
#define SOCKET_PATH "/tmp/ipc_demo_unix.sock"
#define BUFFER_SIZE 256
#define BACKLOG 5  /* Maximum pending connections in listen queue */

int main(void)
{
    int server_fd, client_fd;
    /*
     * server_fd: the "listening" socket — waits for incoming connections
     * client_fd: the "connected" socket — used to talk to a specific client
     *
     * Think of it like a receptionist (server_fd) who directs you to
     * a specific desk (client_fd) for your conversation.
     */

    struct sockaddr_un server_addr, client_addr;
    /*
     * struct sockaddr_un is the address structure for Unix domain sockets:
     *   - sun_family: always AF_UNIX
     *   - sun_path:   filesystem path (max ~108 characters)
     *
     * This is different from struct sockaddr_in used for TCP/IP sockets.
     */

    socklen_t client_len;
    char buffer[BUFFER_SIZE];

    /* -----------------------------------------------------------------------
     * Step 1: Create the socket
     * -----------------------------------------------------------------------
     * socket(domain, type, protocol):
     *   - domain:   AF_UNIX = Unix domain (local IPC)
     *               AF_INET = IPv4 network
     *               AF_INET6 = IPv6 network
     *   - type:     SOCK_STREAM = connection-oriented (like TCP)
     *               SOCK_DGRAM  = connectionless (like UDP)
     *   - protocol: 0 = default protocol for the domain/type combination
     *
     * Returns a file descriptor for the socket.
     */
    server_fd = socket(AF_UNIX, SOCK_STREAM, 0);

    if (server_fd == -1) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    printf("[SERVER] Socket created (fd=%d)\n", server_fd);

    /* -----------------------------------------------------------------------
     * Step 2: Remove any existing socket file
     * -----------------------------------------------------------------------
     * If a previous run crashed without cleanup, the socket file might
     * still exist. bind() will fail with EADDRINUSE if it does.
     * unlink() removes it. It's safe to call even if the file doesn't exist.
     */
    unlink(SOCKET_PATH);

    /* -----------------------------------------------------------------------
     * Step 3: Bind the socket to a filesystem path
     * -----------------------------------------------------------------------
     * bind(fd, addr, addrlen):
     *   - fd:      socket file descriptor
     *   - addr:    pointer to address structure (cast to struct sockaddr*)
     *   - addrlen: size of the address structure
     *
     * For Unix domain sockets, "binding" means creating a special file
     * at the specified path. Clients connect to this path.
     */
    memset(&server_addr, 0, sizeof(server_addr));
    /*
     * Always zero out the address structure first!
     * This ensures sun_path is null-terminated and no garbage data.
     */

    server_addr.sun_family = AF_UNIX;
    /*
     * sun_family must be AF_UNIX for Unix domain sockets.
     */

    strncpy(server_addr.sun_path, SOCKET_PATH, sizeof(server_addr.sun_path) - 1);
    /*
     * Copy the socket path into sun_path.
     * Use strncpy to prevent buffer overflow (sun_path is ~108 bytes).
     * The -1 ensures null termination.
     */

    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
        perror("bind");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    printf("[SERVER] Bound to %s\n", SOCKET_PATH);

    /* -----------------------------------------------------------------------
     * Step 4: Listen for incoming connections
     * -----------------------------------------------------------------------
     * listen(fd, backlog):
     *   - fd:      socket file descriptor
     *   - backlog: maximum number of pending connections in the queue
     *
     * After listen(), the socket is in "passive" mode — it doesn't
     * send or receive data itself, it just waits for connections.
     *
     * The backlog is NOT the max number of simultaneous connections.
     * It's the max number of connections waiting to be accept()ed.
     */
    if (listen(server_fd, BACKLOG) == -1) {
        perror("listen");
        close(server_fd);
        unlink(SOCKET_PATH);
        exit(EXIT_FAILURE);
    }

    printf("[SERVER] Listening for connections (backlog=%d)...\n", BACKLOG);

    /* -----------------------------------------------------------------------
     * Step 5: Accept an incoming connection
     * -----------------------------------------------------------------------
     * accept(fd, addr, addrlen):
     *   - fd:      listening socket
     *   - addr:    filled with client's address (can be NULL)
     *   - addrlen: in/out parameter for address size (can be NULL)
     *
     * Returns a NEW file descriptor for the connected client.
     * The original server_fd continues listening for more connections.
     *
     * accept() BLOCKS until a client connects.
     */
    printf("[SERVER] Waiting for a client to connect...\n");

    client_len = sizeof(client_addr);
    client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);

    if (client_fd == -1) {
        perror("accept");
        close(server_fd);
        unlink(SOCKET_PATH);
        exit(EXIT_FAILURE);
    }

    printf("[SERVER] Client connected! (client_fd=%d)\n", client_fd);

    /* -----------------------------------------------------------------------
     * Step 6: Exchange data with the client
     * -----------------------------------------------------------------------
     * Once connected, we use read() and write() — same as pipes or files!
     * The socket is bidirectional (full-duplex), unlike pipes.
     */

    /* Read a message from the client */
    ssize_t bytes_read = read(client_fd, buffer, BUFFER_SIZE - 1);

    if (bytes_read == -1) {
        perror("read");
    } else if (bytes_read == 0) {
        printf("[SERVER] Client disconnected.\n");
    } else {
        buffer[bytes_read] = '\0';
        printf("[SERVER] Received from client: \"%s\"\n", buffer);

        /* Send a response back to the client */
        const char *response = "Hello from Unix domain socket server!";
        ssize_t bytes_written = write(client_fd, response, strlen(response));

        if (bytes_written == -1) {
            perror("write");
        } else {
            printf("[SERVER] Sent response: \"%s\"\n", response);
        }
    }

    /* -----------------------------------------------------------------------
     * Step 7: Clean up
     * -----------------------------------------------------------------------
     */
    close(client_fd);   /* Close the client connection                       */
    close(server_fd);   /* Close the listening socket                        */
    unlink(SOCKET_PATH);
    /*
     * unlink() removes the socket file from the filesystem.
     * Without this, the file persists and bind() will fail next time
     * with EADDRINUSE ("Address already in use").
     *
     * You can see socket files with: ls -la /tmp/ipc_demo_unix.sock
     * They show as type 's' (socket):
     *   srwxrwxrwx 1 user user 0 ... /tmp/ipc_demo_unix.sock
     */

    printf("[SERVER] Cleaned up. Done.\n");

    return EXIT_SUCCESS;
}
