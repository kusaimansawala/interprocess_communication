# =============================================================================
# IPC Examples - Master Makefile
# =============================================================================
# Build all IPC examples with: make all
# Build specific category:     make pipes / shared_memory / message_queues / sockets
# Clean all binaries:          make clean
# =============================================================================

CC      = gcc
CFLAGS  = -Wall -Wextra -std=c99 -pedantic
LDFLAGS_RT = -lrt   # POSIX real-time library (for shm_open, mq_open)

# Output directories (binaries go next to source files)
PIPE_DIR   = 01_pipes
SHM_DIR    = 02_shared_memory
MQ_DIR     = 03_message_queues
SOCK_DIR   = 04_sockets

# =============================================================================
# Targets
# =============================================================================

.PHONY: all pipes shared_memory message_queues sockets clean

all: pipes shared_memory message_queues sockets
	@echo ""
	@echo "========================================="
	@echo " All IPC examples built successfully!"
	@echo "========================================="
	@echo ""
	@echo "Run examples:"
	@echo "  Pipes:          cd $(PIPE_DIR) && ./unnamed_pipe"
	@echo "  Shared Memory:  cd $(SHM_DIR)  && ./shm_writer  (then ./shm_reader)"
	@echo "  Message Queues: cd $(MQ_DIR)   && ./mq_sender   (then ./mq_receiver)"
	@echo "  Unix Sockets:   cd $(SOCK_DIR) && ./unix_server  (then ./unix_client)"
	@echo "  TCP Sockets:    cd $(SOCK_DIR) && ./tcp_server   (then ./tcp_client)"
	@echo ""

# -----------------------------------------------------------------------------
# Pipes (no extra libraries needed)
# -----------------------------------------------------------------------------
pipes: $(PIPE_DIR)/unnamed_pipe $(PIPE_DIR)/named_pipe_writer $(PIPE_DIR)/named_pipe_reader
	@echo "[OK] Pipes built."

$(PIPE_DIR)/unnamed_pipe: $(PIPE_DIR)/unnamed_pipe.c
	$(CC) $(CFLAGS) -o $@ $<

$(PIPE_DIR)/named_pipe_writer: $(PIPE_DIR)/named_pipe_writer.c
	$(CC) $(CFLAGS) -o $@ $<

$(PIPE_DIR)/named_pipe_reader: $(PIPE_DIR)/named_pipe_reader.c
	$(CC) $(CFLAGS) -o $@ $<

# -----------------------------------------------------------------------------
# Shared Memory (needs -lrt for shm_open)
# -----------------------------------------------------------------------------
shared_memory: $(SHM_DIR)/shm_writer $(SHM_DIR)/shm_reader $(SHM_DIR)/shm_bidirectional
	@echo "[OK] Shared memory built."

$(SHM_DIR)/shm_writer: $(SHM_DIR)/shm_writer.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS_RT)

$(SHM_DIR)/shm_reader: $(SHM_DIR)/shm_reader.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS_RT)

$(SHM_DIR)/shm_bidirectional: $(SHM_DIR)/shm_bidirectional.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS_RT) -lpthread

# -----------------------------------------------------------------------------
# Message Queues (needs -lrt for mq_open)
# -----------------------------------------------------------------------------
message_queues: $(MQ_DIR)/mq_sender $(MQ_DIR)/mq_receiver $(MQ_DIR)/mq_bidirectional
	@echo "[OK] Message queues built."

$(MQ_DIR)/mq_sender: $(MQ_DIR)/mq_sender.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS_RT)

$(MQ_DIR)/mq_receiver: $(MQ_DIR)/mq_receiver.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS_RT)

$(MQ_DIR)/mq_bidirectional: $(MQ_DIR)/mq_bidirectional.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS_RT)

# -----------------------------------------------------------------------------
# Sockets (no extra libraries needed on Linux)
# -----------------------------------------------------------------------------
sockets: $(SOCK_DIR)/unix_server $(SOCK_DIR)/unix_client $(SOCK_DIR)/tcp_server $(SOCK_DIR)/tcp_client
	@echo "[OK] Sockets built."

$(SOCK_DIR)/unix_server: $(SOCK_DIR)/unix_server.c
	$(CC) $(CFLAGS) -o $@ $<

$(SOCK_DIR)/unix_client: $(SOCK_DIR)/unix_client.c
	$(CC) $(CFLAGS) -o $@ $<

$(SOCK_DIR)/tcp_server: $(SOCK_DIR)/tcp_server.c
	$(CC) $(CFLAGS) -o $@ $<

$(SOCK_DIR)/tcp_client: $(SOCK_DIR)/tcp_client.c
	$(CC) $(CFLAGS) -o $@ $<

# -----------------------------------------------------------------------------
# Clean up all binaries
# -----------------------------------------------------------------------------
clean:
	rm -f $(PIPE_DIR)/unnamed_pipe
	rm -f $(PIPE_DIR)/named_pipe_writer
	rm -f $(PIPE_DIR)/named_pipe_reader
	rm -f $(SHM_DIR)/shm_writer
	rm -f $(SHM_DIR)/shm_reader
	rm -f $(SHM_DIR)/shm_bidirectional
	rm -f $(MQ_DIR)/mq_sender
	rm -f $(MQ_DIR)/mq_receiver
	rm -f $(MQ_DIR)/mq_bidirectional
	rm -f $(SOCK_DIR)/unix_server
	rm -f $(SOCK_DIR)/unix_client
	rm -f $(SOCK_DIR)/tcp_server
	rm -f $(SOCK_DIR)/tcp_client
	@echo "[OK] All binaries cleaned."
