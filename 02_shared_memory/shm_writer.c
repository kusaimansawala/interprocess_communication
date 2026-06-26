/*
 * =============================================================================
 * POSIX SHARED MEMORY - Writer Process
 * =============================================================================
 *
 * Shared memory is the FASTEST IPC mechanism because data is not copied
 * between processes — both processes access the SAME physical memory region.
 *
 * How it works:
 *   1. shm_open()  — Create/open a shared memory object (like a file)
 *   2. ftruncate() — Set the size of the shared memory region
 *   3. mmap()      — Map the shared memory into the process's address space
 *   4. Use the memory directly (read/write like a normal pointer)
 *   5. munmap()    — Unmap when done
 *   6. shm_unlink()— Remove the shared memory object
 *
 * IMPORTANT: Shared memory provides NO synchronization. If two processes
 * read/write simultaneously, you get race conditions. In production, you'd
 * use semaphores or mutexes to coordinate access. This example uses a simple
 * flag-based approach for demonstration purposes.
 *
 * Compile: gcc -Wall -Wextra -o shm_writer shm_writer.c -lrt
 * The -lrt flag links the POSIX real-time library (needed for shm_open).
 *
 * Run:
 *   Terminal 1: ./shm_writer
 *   Terminal 2: ./shm_reader
 * =============================================================================
 */

/* Feature test macro: expose POSIX functions like ftruncate() in C99 mode */
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>       /* printf, perror                                   */
#include <stdlib.h>      /* exit, EXIT_SUCCESS, EXIT_FAILURE                 */
#include <string.h>      /* strcpy, memset                                   */
#include <fcntl.h>       /* O_CREAT, O_RDWR, mode constants                 */
#include <sys/mman.h>    /* shm_open, mmap, munmap, shm_unlink              */
#include <sys/stat.h>    /* mode constants (S_IRUSR, etc.)                   */
#include <unistd.h>      /* ftruncate, close, sleep                          */

/*
 * We define a shared memory name. By POSIX convention, it starts with '/'.
 * On Linux, shared memory objects appear under /dev/shm/.
 * So "/ipc_demo_shm" becomes /dev/shm/ipc_demo_shm
 */
#define SHM_NAME "/ipc_demo_shm"

/*
 * We define a structure that will live in shared memory.
 * Both writer and reader must agree on this layout.
 *
 * The 'ready' flag is a simple (non-production) synchronization mechanism:
 *   - Writer sets ready = 1 after writing data
 *   - Reader polls ready until it becomes 1, then reads data
 *
 * WARNING: In production, use POSIX semaphores (sem_t) or pthread mutexes
 * for proper synchronization. A simple flag can have race conditions and
 * doesn't guarantee memory visibility across CPUs without barriers.
 */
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
     * Step 1: Create the shared memory object
     * -----------------------------------------------------------------------
     * shm_open(name, oflag, mode):
     *   - name:  Name of the shared memory object (must start with '/')
     *   - oflag: O_CREAT = create if doesn't exist
     *            O_RDWR  = open for reading and writing
     *   - mode:  Permission bits (0666 = rw-rw-rw-)
     *
     * Returns a file descriptor (like open() for regular files).
     * The shared memory object starts with size 0 — we must set its size.
     *
     * On Linux, this creates /dev/shm/ipc_demo_shm
     */
    shm_fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);

    if (shm_fd == -1) {
        perror("shm_open");
        exit(EXIT_FAILURE);
    }

    printf("[WRITER] Shared memory object created: %s\n", SHM_NAME);
    printf("[WRITER] File descriptor: %d\n", shm_fd);

    /* -----------------------------------------------------------------------
     * Step 2: Set the size of the shared memory region
     * -----------------------------------------------------------------------
     * ftruncate(fd, length):
     *   - fd:     file descriptor from shm_open()
     *   - length: desired size in bytes
     *
     * This allocates the actual memory. Without this, the shared memory
     * object has size 0 and mmap() would fail or give us nothing useful.
     *
     * We set it to sizeof(shared_data_t) — exactly enough for our struct.
     */
    if (ftruncate(shm_fd, sizeof(shared_data_t)) == -1) {
        perror("ftruncate");
        close(shm_fd);
        exit(EXIT_FAILURE);
    }

    printf("[WRITER] Shared memory sized to %zu bytes\n", sizeof(shared_data_t));

    /* -----------------------------------------------------------------------
     * Step 3: Map the shared memory into our address space
     * -----------------------------------------------------------------------
     * mmap(addr, length, prot, flags, fd, offset):
     *   - addr:   NULL = let the kernel choose the address
     *   - length: how many bytes to map (sizeof our struct)
     *   - prot:   PROT_READ | PROT_WRITE = we can read and write
     *   - flags:  MAP_SHARED = changes are visible to other processes
     *             (MAP_PRIVATE would create a copy-on-write private mapping)
     *   - fd:     file descriptor from shm_open()
     *   - offset: 0 = start from the beginning
     *
     * Returns a pointer to the mapped memory region.
     * After mmap(), we can use this pointer like any normal pointer!
     * Writes through this pointer are immediately visible to other
     * processes that have mapped the same shared memory object.
     */
    data = (shared_data_t *)mmap(
        NULL,                           /* Let kernel choose address         */
        sizeof(shared_data_t),          /* Size to map                       */
        PROT_READ | PROT_WRITE,         /* Read and write access             */
        MAP_SHARED,                     /* Share with other processes         */
        shm_fd,                         /* File descriptor                   */
        0                               /* Offset from start                 */
    );

    if (data == MAP_FAILED) {
        perror("mmap");
        close(shm_fd);
        exit(EXIT_FAILURE);
    }

    printf("[WRITER] Shared memory mapped at address: %p\n", (void *)data);

    /*
     * After mmap(), we can close the file descriptor. The mapping
     * remains valid — it's independent of the file descriptor.
     * The shared memory object still exists in /dev/shm/.
     */
    close(shm_fd);

    /* -----------------------------------------------------------------------
     * Step 4: Write data to shared memory
     * -----------------------------------------------------------------------
     * Now we simply write to the struct through our pointer.
     * This is just normal memory access — no system calls needed!
     * This is why shared memory is the fastest IPC mechanism.
     */
    printf("[WRITER] Writing data to shared memory...\n");

    /* Initialize the region to zeros first */
    memset(data, 0, sizeof(shared_data_t));

    /* Write our data */
    data->value = 42;
    strcpy(data->message, "Hello from shared memory! No copying needed.");

    /*
     * Set the ready flag LAST, after all data is written.
     * This is a simple (but imperfect) way to signal the reader.
     * A proper solution would use a POSIX semaphore.
     */
    data->ready = 1;

    printf("[WRITER] Data written:\n");
    printf("[WRITER]   value   = %d\n", data->value);
    printf("[WRITER]   message = \"%s\"\n", data->message);
    printf("[WRITER]   ready   = %d\n", data->ready);

    /* -----------------------------------------------------------------------
     * Step 5: Wait for reader to finish, then clean up
     * -----------------------------------------------------------------------
     * We sleep to give the reader time to read the data.
     * In production, you'd use semaphores for proper coordination.
     */
    printf("\n[WRITER] Waiting 10 seconds for reader to read data...\n");
    printf("[WRITER] Run './shm_reader' in another terminal now!\n");
    sleep(10);

    /* -----------------------------------------------------------------------
     * Step 6: Unmap and remove shared memory
     * -----------------------------------------------------------------------
     */
    munmap(data, sizeof(shared_data_t));
    /*
     * munmap(addr, length):
     *   - Removes the mapping from our address space
     *   - After this, accessing 'data' pointer is undefined behavior
     *   - Does NOT destroy the shared memory object itself
     */

    shm_unlink(SHM_NAME);
    /*
     * shm_unlink(name):
     *   - Removes the shared memory object from /dev/shm/
     *   - Like unlink() for files — removes the name
     *   - If other processes still have it mapped, they can continue
     *     using it until they munmap()
     *   - The actual memory is freed when the last mapping is removed
     *
     * If you forget shm_unlink(), the shared memory persists until reboot!
     * You can manually clean it up: rm /dev/shm/ipc_demo_shm
     */

    printf("[WRITER] Shared memory unmapped and unlinked. Done.\n");

    return EXIT_SUCCESS;
}
