# MyShell: A Remote Multitasking CLI Shell

**COSC 354 Operating Systems · Khalifa University, Fall 2026**

**Team:** Mevona John, Mohina Rustamova

MyShell is a command-line shell written in C for Linux. We built it in three phases, and each phase adds to the one before:

| Phase | What it adds | Main concepts |
|---|---|---|
| 1 | Local shell: commands, pipes, redirection, history | `fork`, `execvp`, `wait`, `pipe`, `dup2` |
| 2 | Client and server connected by a TCP socket; the server runs the shell | `socket`, `bind`, `listen`, `accept`, `connect` |
| 3 | Up to 10 clients at once, each with its own thread, folder and history, plus a round-robin scheduler | `pthread_create`, mutex locks, semaphore, `setpgid`, `SIGSTOP`, `SIGCONT` |

## Files

| File | What it is |
|---|---|
| `phase1.c` | the local shell |
| `phase2_server.c`, `phase2_client.c` | the remote shell for one client at a time |
| `phase3_server.c`, `phase3_client.c` | the multitasking remote shell |
| `Makefile` | builds all the programs |
| `reports/` | [final report](reports/final_report.pdf), [Phase 1 report](reports/phase1_report.pdf), [Phase 2 report](reports/phase2_report.pdf) |

## Build

You need Linux, `gcc` and `make`.

```text
make        # build all the programs
make clean  # delete the built programs
```

## Run

> **Security warning:** the Phase 2 and 3 servers have no login or encryption, and they accept connections from any computer that can reach port 8080. Anyone who connects can run commands as your user. Run them only on your own machine or a trusted private network.

**Phase 1**

```text
./phase1
```

**Phases 2 and 3:** start the server first, then the client in another terminal. For Phase 3 you can open several clients.

```text
./phase3_server
./phase3_client
```

For Phase 2, use `./phase2_server` and `./phase2_client`. To connect to a server on another computer, add its IP address:

```text
./phase3_client 192.168.1.20
```

The servers use port 8080. To stop one, press Ctrl+C in its terminal.

## How Phase 3 works

1. The client sends the typed line to the server.
2. That client's thread splits the line into words, pipes and redirections.
3. The thread creates a child process for each command, and the output goes straight into the client's socket.
4. When the command finishes, the server sends one special byte (`0x04`), so the client knows the reply is complete.

**Scheduler:** round robin with a 1-second time slice. Every command line runs as its own process group. If two or more clients have a command running, the scheduler pauses one with `SIGSTOP` and continues the next with `SIGCONT`.

**Synchronization:** a semaphore allows 10 clients at once, and extra clients wait for a free place. Three mutex locks protect the client list, folder changes and the scheduler data.

In our test, a counting command took 4 seconds alone. When two clients ran it at the same time, both took about 7 seconds because they shared the CPU. The final report shows all 30 test cases.

## Using the shell

### Built-in commands

- `cd [dir]`: changes the folder; with no folder, goes to HOME
- `history`: lists the commands typed in this session
- `help`: shows the help menu
- `exit` or `quit`: leaves the shell

Any other command is found and run with `execvp`, for example `ls -l`, `mkdir`, `grep` or `sort`. In Phases 2 and 3, commands run on the server and the output appears on the client.

### Pipes, redirection and quotes

```text
cat fruits.txt | sort | uniq -c | sort -nr
sort fruits.txt > sorted.txt
echo extra >> sorted.txt
wc -l < fruits.txt
cd "my folder"
```

### Ctrl+C and Ctrl+D

- **Phase 1:** Ctrl+C stops the running command, and the shell keeps running. Ctrl+D leaves the shell.
- **Phases 2 and 3:** Ctrl+C or Ctrl+D closes the client, and the server keeps running.

## Limits

- Characters in one line: 1023
- Words in one command: 64
- Commands in one line: 16 (15 pipes)
- Lines kept in `history`: last 100
- In Phases 2 and 3, commands cannot read input from the client's keyboard
- In Phases 2 and 3, do not `cat` binary files, because a `0x04` byte ends the reply early

[Back to all courses](../README.md)
