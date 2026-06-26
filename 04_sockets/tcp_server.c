/*
 * =============================================================================
 * TCP SOCKET - Server (Network IPC)
 * =============================================================================
 *
 * TCP sockets allow processes to communicate over a NETWORK — across
 * different machines. This is the only IPC mechanism that works over
 * the network (pipes, shared memory, and message queues are local only).
 *
 * TCP (Transmission Control Protocol) provides:
 *   - Reliable delivery (retransmits lost packets)
 *   - Ordered delivery (data arrives in the order it was sent)
 *   - Connection-oriented (must connect before sending data)
 *   - Flow control (prevents overwhelming the receiver)
 *
 * The server lifecycle is the same as Unix domain sockets, but uses
 * AF_INET (IPv4) instead of AF_UNIX, and struct sockaddr_in instead
 * of struct sockaddr_un.
 *
 * Compile: gcc -Wall -Wextra -o tcp_server tcp_server.c
 * Run:
 *   Terminal 1: ./tcp_server
 *   Terminal 2: ./tcp_client
 * =============================================================================
 */

#include <stdio.h>        /* printf, perror                                  */
#include <stdlib.h>       /* exit, EXIT_SUCCESS, EXIT_FAILURE                */
#include <string.h>       /* memset, strlen                                  */
#include <unistd.h>       /* read, write, close                              */
#include <sys/socket.h>   /* socket, bind, listen, accept, setsockopt        */
#include <netinet/in.h>   /* struct sockaddr_in, INADDR_ANY, htons           */
#include <arpa/inet.h>    /* inet_ntoa (convert IP to string)                */

#define PORT 8080          /* Port number to listen on                        */
#define BUFFER_SIZE 256
#define BACKLOG 5

int main(void)
{
    int server_fd, client_fd;
    struct sockaddr_in server_addr, client_addr;
    /*
     * struct sockaddr_in is the address structure for IPv4 sockets:
     *   - sin_family: AF_INET (IPv4)
     *   - sin_port:   port number (in network byte order!)
     *   - sin_addr:   IP address (in network byte order!)
     *
     * Compare with sockaddr_un (Unix domain) which uses a file path.
     */

    socklen_t client_len;
    char buffer[BUFFER_SIZE];
    int opt = 1;

    /* -----------------------------------------------------------------------
     * Step 1: Create the socket
     * -----------------------------------------------------------------------
     * AF_INET = IPv4 Internet protocols
     * SOCK_STREAM = TCP (reliable, connection-oriented)
     *
     * For UDP, you'd use SOCK_DGRAM instead.
     */
    server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd == -1) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    printf("[SERVER] TCP socket created (fd=%d)\n", server_fd);

    /* -----------------------------------------------------------------------
     * Step 2: Set socket options
     * -----------------------------------------------------------------------
     * setsockopt(fd, level, optname, optval, optlen):
     *   - SOL_SOCKET: socket-level option
     *   - SO_REUSEADDR: allow reusing the address immediately after close
     *
     * Without SO_REUSEADDR, if you restart the server quickly, bind()
     * fails with EADDRINUSE because the OS keeps the port in TIME_WAIT
     * state for ~60 seconds after the previous connection closes.
     *
     * SO_REUSEADDR says "I know the port was recently used, bind anyway."
     */
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        perror("setsockopt");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    printf("[SERVER] SO_REUSEADDR enabled\n");

    /* -----------------------------------------------------------------------
     * Step 3: Bind to an address and port
     * -----------------------------------------------------------------------
     * For TCP sockets, the "address" is an IP + port combination.
     *
     * INADDR_ANY means "listen on ALL network interfaces" (0.0.0.0).
     * This includes localhost (127.0.0.1) and any external IP.
     *
     * htons() converts the port number from host byte order to
     * network byte order (big-endian). This is required because
     * different CPUs may use different byte orders, but the network
     * always uses big-endian.
     *
     * htons = "Host TO Network Short" (16-bit)
     * htonl = "Host TO Network Long" (32-bit)
     * ntohs = "Network TO Host Short"
     * ntohl = "Network TO Host Long"
     */
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family      = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;    /* Listen on all interfaces */
    server_addr.sin_port        = htons(PORT);    /* Convert port to network byte order */

    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
        perror("bind");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    printf("[SERVER] Bound to 0.0.0.0:%d\n", PORT);

    /* -----------------------------------------------------------------------
     * Step 4: Listen for connections
     * -----------------------------------------------------------------------
     */
    if (listen(server_fd, BACKLOG) == -1) {
        perror("listen");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    printf("[SERVER] Listening for TCP connections...\n");

    /* -----------------------------------------------------------------------
     * Step 5: Accept a client connection
     * -----------------------------------------------------------------------
     * For TCP sockets, accept() fills in the client's IP and port.
     * We can use inet_ntoa() to convert the IP to a readable string.
     */
    printf("[SERVER] Waiting for a client to connect...\n");

    client_len = sizeof(client_addr);
    client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);

    if (client_fd == -1) {
        perror("accept");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    printf("[SERVER] Client connected from %s:%d (client_fd=%d)\n",
           inet_ntoa(client_addr.sin_addr),
           ntohs(client_addr.sin_port),
           client_fd);
    /*
     * inet_ntoa() converts a binary IP address to a dotted-decimal string.
     * ntohs() converts the port from network byte order back to host order.
     */

    /* -----------------------------------------------------------------------
     * Step 6: Exchange data
     * -----------------------------------------------------------------------
     * read()/write() work the same as Unix domain sockets.
     * You can also use send()/recv() which offer additional flags:
     *   - MSG_DONTWAIT: non-blocking
     *   - MSG_PEEK: peek at data without removing it
     *   - MSG_WAITALL: wait for full buffer
     */

    /* Read from client */
    ssize_t bytes_read = read(client_fd, buffer, BUFFER_SIZE - 1);

    if (bytes_read == -1) {
        perror("read");
    } else if (bytes_read == 0) {
        printf("[SERVER] Client disconnected.\n");
    } else {
        buffer[bytes_read] = '\0';
        printf("[SERVER] Received from client: \"%s\"\n", buffer);

        /* Send response */
        const char *response = "Hello from TCP server! You connected over the network.";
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
     * No unlink() needed for TCP sockets — there's no socket file.
     * Just close the file descriptors.
     */
    close(client_fd);
    close(server_fd);

    printf("[SERVER] Done.\n");

    return EXIT_SUCCESS;
}
