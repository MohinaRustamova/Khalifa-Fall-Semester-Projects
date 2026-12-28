# COSC354 Project - Phases 1, 2 and 3
#
#   make        build everything
#   make clean  delete the built programs

CC = gcc
CFLAGS = -Wall -Wextra

all: phase1 phase2_server phase2_client phase3_server phase3_client

phase1: phase1.c
	$(CC) $(CFLAGS) phase1.c -o phase1

phase2_server: phase2_server.c
	$(CC) $(CFLAGS) phase2_server.c -o phase2_server

phase2_client: phase2_client.c
	$(CC) $(CFLAGS) phase2_client.c -o phase2_client

phase3_server: phase3_server.c
	$(CC) $(CFLAGS) -pthread phase3_server.c -o phase3_server

phase3_client: phase3_client.c
	$(CC) $(CFLAGS) phase3_client.c -o phase3_client

clean:
	rm -f phase1 phase2_server phase2_client phase3_server phase3_client

.PHONY: all clean