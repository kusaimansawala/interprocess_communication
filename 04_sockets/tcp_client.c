/*
 * =============================================================================
 * TCP SOCKET - Client (Network IPC)
 * =============================================================================
 *
 * This is the client side of the TCP socket example.
 * It connects to the server using an IP address and port number.
 *
 * The client lifecycle:
 *   1. socket()  — Create the socket
 *   2. connect() — Connect to server's IP:port
 *   3. write()/read() — Exchange data
 *   4. close()   — Close the connection
 *
 * This client connects to localhost (127.0.0.1), but you could change
 * the IP to connect to a server on another machine!
 *
 * Compile: gcc -Wall -Wextra -o tcp_client tcp_client.c
 * Run:
 *   Terminal 1: ./tcp_server
 *   Terminal 2: ./tcp_client
 * =============================================================================
 */

#include <stdio.h>        /* printf, perror                                  */
#include <stdlib.h>       /* exit, EXIT_SUCCESS, EXIT_FAILURE                */
#include <string.h>       /* memset, strlen                                  */
#include <unistd.h>       /* read, write, close                              */
#include <sys/socket.h>   /* socket, connect                                 */
#include <netinet/in.h>   /* struct sockaddr_in, htons                       */
#include <arpa/inet.h>    /* inet_pton (convert string IP to binary)         */

#define SERVER_IP "127.0.0.1"  /* Localhost — same machine                   */
#define PORT 8080               /* Must match the server's port               */
#define BUFFER_SIZE 256

int main(void)
{
    int sock_fd;
    struct sockaddr_in server_addr;
    char buffer[BUFFER_SIZE];

    /* -----------------------------------------------------------------------
     * Step 1: Create the socket
     * -----------------------------------------------------------------------
     * AF_INET + SOCK_STREAM = TCP socket
     */
    sock_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (sock_fd == -1) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    printf("[CLIENT] TCP socket created (fd=%d)\n", sock_fd);

    /* -----------------------------------------------------------------------
     * Step 2: Set up the server address and connect
     * -----------------------------------------------------------------------
     * For TCP, we need the server's IP address and port number.
     *
     * inet_pton(af, src, dst):
     *   - "Presentation TO Network" — converts a string IP address
     *     (like "127.0.0.1") to binary format.
     *   - af:  AF_INET for IPv4, AF_INET6 for IPv6
     *   - src: string IP address
     *   - dst: where to store the binary result
     *
     * Returns 1 on success, 0 if the string is not a valid IP,
     * -1 on error.
     *
     * The older function inet_addr() is deprecated — use inet_pton().
     */
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port   = htons(PORT);

    if (inet_pton(AF_INET, SERVER_IP, &server_addr.sin_addr) <= 0) {
        perror("inet_pton");
        close(sock_fd);
        exit(EXIT_FAILURE);
    }

    printf("[CLIENT] Connecting to %s:%d...\n", SERVER_IP, PORT);

    /*
     * connect(fd, addr, addrlen):
     *   - Initiates a TCP connection to the server
     *   - Performs the TCP three-way handshake (SYN → SYN-ACK → ACK)
     *   - BLOCKS until the connection is established or fails
     *
     * Common errors:
     *   - ECONNREFUSED: server not running or port not open
     *   - ETIMEDOUT: server unreachable (network issue)
     *   - ENETUNREACH: no route to the server
     */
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
     */
    const char *message = "Hello from TCP client! This could be from another machine.";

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
     * Step 5: Close the connection
     * -----------------------------------------------------------------------
     * close() initiates the TCP connection teardown:
     *   - Sends FIN to the server
     *   - Server responds with ACK
     *   - Server sends its own FIN
     *   - We respond with ACK
     *
     * This is the TCP four-way handshake for connection termination.
     */
    close(sock_fd);

    printf("[CLIENT] Connection closed. Done.\n");

    return EXIT_SUCCESS;
}
