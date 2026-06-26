/*
 * =============================================================================
 * POSIX SHARED MEMORY - Reader Process
 * =============================================================================
 *
 * This is the reader side of the shared memory example.
 * It opens the shared memory object created by the writer, maps it into
 * its own address space, and reads the data.
 *
 * Run the writer first, then run this reader in a separate terminal:
 *   Terminal 1: ./shm_writer
 *   Terminal 2: ./shm_reader
 *
 * Compile: gcc -Wall -Wextra -o shm_reader shm_reader.c -lrt
 * =============================================================================
 */

/* Feature test macros: expose POSIX functions in C99 mode.
 * _POSIX_C_SOURCE 200809L enables core POSIX APIs.
 * _DEFAULT_SOURCE enables usleep() (removed from POSIX.1-2008 but still
 * widely available via _DEFAULT_SOURCE / _BSD_SOURCE on Linux). */
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE

#include <stdio.h>       /* printf, perror                                   */
#include <stdlib.h>      /* exit, EXIT_SUCCESS, EXIT_FAILURE                 */
#include <fcntl.h>       /* O_RDONLY                                         */
#include <sys/mman.h>    /* shm_open, mmap, munmap                           */
#include <sys/stat.h>    /* mode constants                                   */
#include <unistd.h>      /* close, usleep                                    */

/* Must match the writer's definitions exactly! */
#define SHM_NAME "/ipc_demo_shm"

typedef struct {
    int  ready;              /* Simple flag: 0 = not ready, 1 = data written */
    int  value;              /* An integer value to share                    */
    char message[256];       /* A string message to share                    */
} shared_data_t;

int main(void)
{
    int shm_fd;
    shared_data_t *data;

    /* -----------------------------------------------------------------------
     * Step 1: Open the EXISTING shared memory object
     * -----------------------------------------------------------------------
     * shm_open(name, O_RDONLY, 0):
     *   - O_RDONLY: open for reading only (we won't modify the data)
     *   - mode 0: ignored when not creating (no O_CREAT flag)
     *
     * Note: We do NOT use O_CREAT here. If the shared memory doesn't
     * exist (writer hasn't run yet), shm_open() will fail with ENOENT.
     */
    shm_fd = shm_open(SHM_NAME, O_RDONLY, 0);

    if (shm_fd == -1) {
        perror("shm_open");
        printf("[READER] Make sure the writer is running first!\n");
        exit(EXIT_FAILURE);
    }

    printf("[READER] Shared memory object opened: %s\n", SHM_NAME);

    /* -----------------------------------------------------------------------
     * Step 2: Map the shared memory into our address space
     * -----------------------------------------------------------------------
     * Same as the writer, but with PROT_READ only (read-only access).
     * We use MAP_SHARED so we see the writer's changes.
     *
     * We don't need ftruncate() because the writer already set the size.
     */
    data = (shared_data_t *)mmap(
        NULL,                           /* Let kernel choose address         */
        sizeof(shared_data_t),          /* Size to map                       */
        PROT_READ,                      /* Read-only access                  */
        MAP_SHARED,                     /* See other processes' changes       */
        shm_fd,                         /* File descriptor                   */
        0                               /* Offset from start                 */
    );

    if (data == MAP_FAILED) {
        perror("mmap");
        close(shm_fd);
        exit(EXIT_FAILURE);
    }

    printf("[READER] Shared memory mapped at address: %p\n", (void *)data);

    /* Close the file descriptor — mapping remains valid */
    close(shm_fd);

    /* -----------------------------------------------------------------------
     * Step 3: Wait for data to be ready, then read it
     * -----------------------------------------------------------------------
     * We poll the 'ready' flag. This is a BUSY WAIT — it wastes CPU.
     * In production, use POSIX semaphores (sem_wait/sem_post) instead.
     *
     * usleep(100000) = sleep 100ms between checks to reduce CPU usage.
     */
    printf("[READER] Waiting for writer to set data...\n");

    while (data->ready == 0) {
        usleep(100000);  /* 100ms — poll, don't spin at full speed */
    }
    /*
     * WARNING: This polling approach has issues:
     *   1. Wastes CPU (even with usleep, it's not efficient)
     *   2. No memory barrier — compiler/CPU might cache the value
     *   3. Not atomic — could read partially written data
     *
     * For learning purposes, this works fine. For production:
     *   - Use sem_wait() to block until the writer signals
     *   - Use volatile or atomic operations for the flag
     *   - Or use pthread_mutex + pthread_cond for condition variables
     */

    /* -----------------------------------------------------------------------
     * Step 4: Read the data from shared memory
     * -----------------------------------------------------------------------
     * Just access the struct through the pointer — it's that simple!
     * No read() system call, no copying. Direct memory access.
     */
    printf("[READER] Data is ready! Reading from shared memory:\n");
    printf("[READER]   value   = %d\n", data->value);
    printf("[READER]   message = \"%s\"\n", data->message);
    printf("[READER]   ready   = %d\n", data->ready);

    /* -----------------------------------------------------------------------
     * Step 5: Clean up
     * -----------------------------------------------------------------------
     * We only munmap() — we don't shm_unlink() because the writer
     * is responsible for removing the shared memory object.
     */
    munmap((void *)data, sizeof(shared_data_t));
    /*
     * Note: We cast away const because munmap() expects void*.
     * After munmap(), the 'data' pointer is invalid — don't use it!
     */

    printf("[READER] Shared memory unmapped. Done.\n");

    return EXIT_SUCCESS;
}
