#include <stdio.h>      /* fgets, getchar, printf, perror       */
#include <stdlib.h>     /* exit, EXIT_FAILURE, getenv           */
#include <string.h>     /* strlen                               */
#include <unistd.h>     /* fork, pipe, close, write, execvp     */
#include <fcntl.h>      /* open and its flags                   */
#include <errno.h>      /* errno, ENOENT                        */
#include <signal.h>     /* signal, SIGPIPE                      */
#include <sys/types.h>  /* pid_t                                */
#include <sys/wait.h>   /* wait                                 */
#include <arpa/inet.h>  /* sockets                              */
#include <pthread.h>    /* threads, mutex locks                 */
#include <semaphore.h>  /* semaphores                           */
 
#define MAX_LINE 1024   /* longest line we accept                 */
#define MAX_ARGS 64     /* most words in one command              */
#define MAX_CMDS 16     /* most commands in one line (15 pipes)   */
#define HISTORY_SIZE 100    /* how many lines the history remembers    */
#define PORT         8080   
#define END_MARK     '\x04' 
#define MAX_PATH     4096   /* longest folder path                     */
#define MAX_CLIENTS  10     /* clients served at the same time         */
#define MAX_FDS      1024   /* highest descriptor a child has to close */
#define TIME_SLICE   1      /* seconds each job runs before switching  */
#define NO_JOB       -1     /* the scheduler has nothing running       */
 
#define NO_REDIRECT  0      /* values for "the next word is a file"    */
#define READ_FILE    1      /* <   */
#define WRITE_FILE   2      /* >   */
#define APPEND_FILE  3      /* >>  */

/*One command */
typedef struct {
    char *argv[MAX_ARGS + 1];   /* the words, with NULL after the last */
    int   argc;                 /* how many words                      */
    char *in_file;              /* file after <, or NULL                 */
    char *out_file;             /* file after > or >>, or NULL           */
    int   append;               /* 1 for >>, 0 for >                     */
} Command;

typedef struct {
    int   used;                 /* 1 while a client is using this slot   */
    int   id;                   /* client number shown in the server log */
    int   socket;               /* the client's socket                   */
    char  folder[MAX_PATH];     /* this client's current folder          */
    char  history[HISTORY_SIZE][MAX_LINE];
    int   history_total;
    int   job_active;           /* 1 while a command line is running     */
    pid_t job_group;            /* process group of the running command  */
} Client;

Client clients[MAX_CLIENTS];
 
char start_folder[MAX_PATH];    /* the folder every new client starts in */
int  running_slot = NO_JOB;     /* the client whose job has the CPU now  */
 
pthread_mutex_t clients_lock;   /* protects the used flags in clients[]  */
pthread_mutex_t folder_lock;    /* only one thread may call chdir()      */
pthread_mutex_t job_lock;       /* protects job_active, job_group and
                                   running_slot                          */
sem_t free_slots;               /* counts the free places in clients[]   */

/*Print a message*/
void show_message(char *message)
{
    write(1, message, strlen(message));
}
 
void show_error(char *message)
{
    write(2, message, strlen(message));
}

void log_message(int id, char *text, char *extra)
{
    char message[MAX_LINE + 64];
 
    sprintf(message, "Client %d: %s%s\n", id, text, extra);
    show_message(message);
}

/*Send text to client*/
void send_text(int client_socket, char *text)
{
    send(client_socket, text, strlen(text), 0);
}
 
int syntax_error(int client_socket, char *message)
{
    send_text(client_socket, "myshell: syntax error: ");
    send_text(client_socket, message);
    send_text(client_socket, "\n");
    return -1;
}

/*Compare two strings*/
int same_word(char *a, char *b)
{
    int i = 0;
 
    while (a[i] != '\0' && a[i] == b[i])
        i++;
 
    return a[i] == b[i];
}

/*Saves a line in this client's history*/
void history_add(Client *client, char line[])
{
    int row = client->history_total % HISTORY_SIZE;
    int i = 0;
 
    while (line[i] != '\0') {
        client->history[row][i] = line[i];
        i++;
    }
    client->history[row][i] = '\0';
 
    client->history_total++;
}

/*Copies a folder path*/
void copy_folder(char *to, char *from)
{
    int i = 0;
 
    while (from[i] != '\0') {
        to[i] = from[i];
        i++;
    }
    to[i] = '\0';
}

/*Resets a command to empty*/
void clear_command(Command *cmd)
{
    cmd->argc = 0;
    cmd->argv[0] = NULL;
    cmd->in_file = NULL;
    cmd->out_file = NULL;
    cmd->append = 0;
}

int save_word(Command *cmd, char *word, int *redirect, int client_socket)
{
    if (*redirect == READ_FILE) {
        cmd->in_file = word;
    } else if (*redirect == WRITE_FILE || *redirect == APPEND_FILE) {
        cmd->out_file = word;
        cmd->append = (*redirect == APPEND_FILE);
    } else {
        if (cmd->argc >= MAX_ARGS)
            return syntax_error(client_socket, "too many arguments");
        cmd->argv[cmd->argc] = word;
        cmd->argc++;
        cmd->argv[cmd->argc] = NULL;    /* execvp needs NULL at the end */
    }
 
    *redirect = NO_REDIRECT;
    return 0;
}

/*Parses a line into separate commands and words */
int parse_line(char line[], Command cmds[], int client_socket)
{
    int i;
    int w = 0;
    int n = 0;                      
    int in_word = 0;                
    int redirect = NO_REDIRECT;
    char *word = NULL;              
    char c;
 
    clear_command(&cmds[0]);
 
    for (i = 0; line[i] != '\0'; i++) {
        c = line[i];
 
        /* Spaces, '|', '<' and '>' all end the current word. */
        if (c == ' ' || c == '\t' || c == '|' || c == '<' || c == '>') {
            if (in_word) {
                line[w] = '\0';
                w++;
                in_word = 0;
                if (save_word(&cmds[n], word, &redirect, client_socket) == -1)
                    return -1;
            }
        }
 
        if (c == ' ' || c == '\t') {
            continue;
 
        } else if (c == '|') {
            if (redirect != NO_REDIRECT)
                return syntax_error(client_socket, "missing file name after redirection");
            if (cmds[n].argc == 0)
                return syntax_error(client_socket, "missing command before '|'");
            if (n + 1 >= MAX_CMDS)
                return syntax_error(client_socket, "too many pipes");
            n++;
            clear_command(&cmds[n]);
 
        } else if (c == '<' || c == '>') {
            if (redirect != NO_REDIRECT)
                return syntax_error(client_socket, "unexpected redirection symbol");
            if (c == '<') {
                redirect = READ_FILE;
            } else if (line[i + 1] == '>') {
                redirect = APPEND_FILE;
                i++;                        /* skip the second '>' */
            } else {
                redirect = WRITE_FILE;
            }
 
        } else {
            if (in_word == 0) {             /* first character of a word */
                word = &line[w];
                in_word = 1;
            }
 
            if (c == '"' || c == '\'') {    /* copy until the closing quote */
                i++;
                while (line[i] != '\0' && line[i] != c) {
                    line[w] = line[i];
                    w++;
                    i++;
                }
                if (line[i] == '\0')
                    return syntax_error(client_socket, "missing closing quote");
            } else {
                line[w] = c;
                w++;
            }
        }
    }
 
    if (in_word) {                          /* the last word on the line */
        line[w] = '\0';
        if (save_word(&cmds[n], word, &redirect, client_socket) == -1)
            return -1;
    }
 
    if (redirect != NO_REDIRECT)
        return syntax_error(client_socket, "missing file name after redirection");
 
    if (cmds[n].argc == 0) {
        if (n > 0)
            return syntax_error(client_socket, "missing command after '|'");
        if (cmds[0].in_file == NULL && cmds[0].out_file == NULL)
            return 0;                       /* the line was empty */
        return syntax_error(client_socket, "missing command");
    }
 
    return n + 1;
}

void run_cd(Command *cmd, Client *client)
{
    char *folder;
    char *error = NULL;
 
    if (cmd->argc > 1)
        folder = cmd->argv[1];
    else
        folder = getenv("HOME");
 
    if (folder == NULL)
        folder = "/";
 
    pthread_mutex_lock(&folder_lock);
    chdir(client->folder);              /* so "cd .." starts from here */
    if (chdir(folder) == -1)
        error = strerror(errno);
    else
        getcwd(client->folder, MAX_PATH);
    pthread_mutex_unlock(&folder_lock);
 
    if (error != NULL) {
        send_text(client->socket, "myshell: cd: ");
        send_text(client->socket, folder);
        send_text(client->socket, ": ");
        send_text(client->socket, error);
        send_text(client->socket, "\n");
    }
}
void run_help(void)
{
    show_message(
        "MyShell - COSC354 Phase 3 (Remote Multitasking CLI Shell)\n"
        "\n"
        "Built-in commands (run inside the server):\n"
        "  cd [dir]      change directory (no dir = HOME)\n"
        "  history       show the commands typed so far\n"
        "  help          show this message\n"
        "  exit | quit   leave the shell\n"
        "\n"
        "External commands (run with fork + execvp), for example:\n"
        "  ls, ls -l, pwd, mkdir, rmdir, rm, rm -r, touch, cat, echo,\n"
        "  cp, mv, wc, grep, sort, uniq, head, tail, date, whoami, ps,\n"
        "  clear, chmod, find ... and any program: ./hello\n"
        "\n"
        "Composed commands:\n"
        "  cmd1 | cmd2                 (1 pipe)\n"
        "  cmd1 | cmd2 | cmd3          (2 pipes)\n"
        "  cmd1 | cmd2 | cmd3 | cmd4   (3 pipes, up to 15 supported)\n"
        "  cmd < in.txt   cmd > out.txt   cmd >> out.txt\n"
        "\n"
        "Clients run at the same time. Commands take turns in time slices.\n");
}

void run_history(Client *client)
{
    int i = 0;
 
    if (client->history_total > HISTORY_SIZE)
        i = client->history_total - HISTORY_SIZE;
 
    /* Only a child runs this, so exit() prints the printf buffer once. */
    for (; i < client->history_total; i++)
        printf("%4d  %s\n", i + 1, client->history[i % HISTORY_SIZE]);
}

int apply_redirections(Command *cmd)
{
    int fd;
    int flags;
 
    if (cmd->in_file != NULL) {
        fd = open(cmd->in_file, O_RDONLY);
        if (fd == -1) {
            show_error("myshell: ");
            perror(cmd->in_file);
            return -1;
        }
        dup2(fd, 0);
        close(fd);
    }
 
    if (cmd->out_file != NULL) {
        flags = O_WRONLY | O_CREAT;
        if (cmd->append)
            flags = flags | O_APPEND;
        else
            flags = flags | O_TRUNC;
 
        fd = open(cmd->out_file, flags, 0644);
        if (fd == -1) {
            show_error("myshell: ");
            perror(cmd->out_file);
            return -1;
        }
        dup2(fd, 1);
        close(fd);
    }
 
    return 0;
}

void run_child(Command *cmd, Client *client)
{
    if (apply_redirections(cmd) == -1)
        exit(EXIT_FAILURE);
 
    if (same_word(cmd->argv[0], "help")) {
        run_help();
        exit(EXIT_SUCCESS);
    }
    if (same_word(cmd->argv[0], "history")) {
        run_history(client);
        exit(EXIT_SUCCESS);
    }
    if (same_word(cmd->argv[0], "cd") || same_word(cmd->argv[0], "exit") ||
        same_word(cmd->argv[0], "quit"))
        exit(EXIT_SUCCESS);
 
    execvp(cmd->argv[0], cmd->argv);
    show_error("myshell: ");
    if (errno == ENOENT) {
        show_error(cmd->argv[0]);
        show_error(": command not found\n");
    } else {
        perror(cmd->argv[0]);
    }
    exit(EXIT_FAILURE);
}

/*Round Robin Scheduling */
void switch_job(void)
{
    int start;
    int i;
    int slot;
    int next = NO_JOB;
    char text[32];
 
    start = (running_slot == NO_JOB) ? 0 : running_slot + 1;
 
    /* look through the slots in a circle, starting after the current job */
    for (i = 0; i < MAX_CLIENTS; i++) {
        slot = (start + i) % MAX_CLIENTS;
        if (clients[slot].job_active) {
            next = slot;
            break;
        }
    }
 
    if (next == NO_JOB || next == running_slot)
        return;
 
    if (running_slot != NO_JOB)
        kill(-clients[running_slot].job_group, SIGSTOP);
 
    kill(-clients[next].job_group, SIGCONT);
    running_slot = next;
 
    sprintf(text, "%d", clients[next].id);
    log_message(clients[next].id, "scheduler gives the time slice to client ", text);
}

/*Swtiches to next job after every time slice*/
void *scheduler_thread(void *arg)
{
    (void)arg;
 
    while (1) {
        sleep(TIME_SLICE);
 
        pthread_mutex_lock(&job_lock);
        switch_job();
        pthread_mutex_unlock(&job_lock);
    }
 
    return NULL;
}

/*Add a new job if nothing else running, otherwise stopped until scheduler reaches it*/
void job_started(Client *client, pid_t group, int slot)
{
    pthread_mutex_lock(&job_lock);
 
    client->job_group = group;
    client->job_active = 1;
 
    if (running_slot == NO_JOB)
        running_slot = slot;
    else
        kill(-group, SIGSTOP);
 
    pthread_mutex_unlock(&job_lock);
}

/*Remove a finished job */
void job_finished(Client *client, int slot)
{
    pthread_mutex_lock(&job_lock);
 
    client->job_active = 0;
 
    if (running_slot == slot) {
        running_slot = NO_JOB;
        switch_job();
    }
 
    pthread_mutex_unlock(&job_lock);
}

void run_pipeline(Command cmds[], int n, Client *client)
{
    int pipes[MAX_CMDS - 1][2];
    pid_t pids[MAX_CMDS];
    pid_t pid;
    pid_t group = 0;    
    int slot = client - clients;
    int created = 0;    
    int started = 0;    
    int i;
    int j;
    for (i = 0; i < n - 1; i++) {
        if (pipe(pipes[i]) == -1) {
            send_text(client->socket, "myshell: pipe failed\n");
            for (j = 0; j < created; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }
            return;
        }
        created++;}
    for (i = 0; i < n; i++) {
        pid = fork();
 
        if (pid == -1) {
            send_text(client->socket, "myshell: fork failed\n");
            break;                      
        }
        if (pid == 0) { /*Child process*/
            signal(SIGPIPE, SIG_DFL);
            setpgid(0, group);              /* join the job's group */
            chdir(client->folder);          /* this client's folder */
            dup2(client->socket, 1);
            dup2(client->socket, 2);
            if (i > 0)
                dup2(pipes[i - 1][0], 0);   /* input from the previous pipe */
            if (i < n - 1)
                dup2(pipes[i][1], 1);       /* output into the next pipe    */

            for (j = 3; j < MAX_FDS; j++)
                close(j);
 
            run_child(&cmds[i], client);
        }
        if (group == 0)
            group = pid;                    /* first child leads the group */
        setpgid(pid, group);
        pids[started] = pid;
        started++;
    }
    for (j = 0; j < created; j++) {
        close(pipes[j][0]);
        close(pipes[j][1]);
    }
 
    if (started > 0)
        job_started(client, group, slot);
    for (i = 0; i < started; i++)
        waitpid(pids[i], NULL, 0);
 
    if (started > 0)
        job_finished(client, slot);
}

int handle_line(char line[], Client *client)
{
    Command cmds[MAX_CMDS];
    int n = 0;
 
   
    while (line[n] == ' ' || line[n] == '\t')
        n++;
    if (line[n] == '\0')
        return 0;
 
    
    history_add(client, line);
 
    n = parse_line(line, cmds, client->socket);
    if (n <= 0)                      
        return 0;
    if (n == 1 && (same_word(cmds[0].argv[0], "exit") ||
                   same_word(cmds[0].argv[0], "quit")))
        return 1;
 
    if (n == 1 && same_word(cmds[0].argv[0], "cd")) {
        run_cd(&cmds[0], client);
        return 0;
    }
 
    run_pipeline(cmds, n, client);
    return 0;
}

int read_command(int client_socket, char line[])
{
    char c;
    int len = 0;
    int too_long = 0;
 
    while (read(client_socket, &c, 1) > 0) {
        if (c == '\n') {
            line[len] = '\0';
            if (too_long)
                return -1;
            return 1;
        }
 
        if (len < MAX_LINE - 1) {
            line[len] = c;
            len++;
        } else {
            too_long = 1;               
        }
    }
 
    return 0;
}

void serve_client(Client *client)
{
    char line[MAX_LINE];
    char end = END_MARK;
    int result;
    int finished = 0;
 
    while (finished == 0) {
        result = read_command(client->socket, line);
 
        if (result == 0)               
            return;
 
        if (result == -1) {
            send_text(client->socket, "myshell: input is too long\n");
        } else {
            log_message(client->id, "message received: ", line);
            finished = handle_line(line, client);
        }
 
        if (finished == 0) {
            if (send(client->socket, &end, 1, 0) < 0)
                return;
            log_message(client->id, "reply sent", "");
        }
    }
 
    send_text(client->socket, "Goodbye!\n");
    log_message(client->id, "reply sent", "");
}
void *client_thread(void *arg)
{
    Client *client = (Client *)arg;
    pthread_detach(pthread_self());
 
    log_message(client->id, "connected", "");
    serve_client(client);
    close(client->socket);
    log_message(client->id, "disconnected", "");
 
    pthread_mutex_lock(&clients_lock);
    client->used = 0;
    pthread_mutex_unlock(&clients_lock);
 
    sem_post(&free_slots);              /* one more client can be served */
    return NULL;
}

Client *new_client(int new_socket, int id)
{
    Client *client = NULL;
    int i;
 
    pthread_mutex_lock(&clients_lock);
 
    for (i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].used == 0) {
            client = &clients[i];
            client->used = 1;
            break;
        }
    }
 
    pthread_mutex_unlock(&clients_lock);
 
    client->id = id;
    client->socket = new_socket;
    client->history_total = 0;
    copy_folder(client->folder, start_folder);
    return client;
}
int main()
{
    int server_fd;
    int new_socket;
    int devnull;
    int opt = 1;
    int next_id = 1;
    struct sockaddr_in address;
    int addrlen = sizeof(address);
    Client *client;
    pthread_t thread;
    pthread_t scheduler;
 
    signal(SIGPIPE, SIG_IGN);
    devnull = open("/dev/null", O_RDONLY);
    if (devnull != -1) {
        dup2(devnull, 0);
        close(devnull);
    }
 
    getcwd(start_folder, MAX_PATH);
 
    pthread_mutex_init(&clients_lock, NULL);
    pthread_mutex_init(&folder_lock, NULL);
    pthread_mutex_init(&job_lock, NULL);
    sem_init(&free_slots, 0, MAX_CLIENTS);
 
    /*Create socket*/
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        perror("Socket failed");
        exit(EXIT_FAILURE);
    }
    /*Prevents "address already in use" error*/
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("Setsockopt failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }
    /* bind the socket to the port. */
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);
 
    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("Bind failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }
 
    /* listen for clients. */
    if (listen(server_fd, 3) < 0) {
        perror("Listen failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }
 
    /* start the time-based scheduler */
    if (pthread_create(&scheduler, NULL, scheduler_thread, NULL) != 0) {
        show_error("Scheduler thread failed\n");
        exit(EXIT_FAILURE);
    }
 
    show_message("Server is listening on port 8080\n");
 
    /* accept clients and give each one its own thread */
    while (1) {
        sem_wait(&free_slots);          /* wait here if all slots are full */
 
        addrlen = sizeof(address);
        new_socket = accept(server_fd, (struct sockaddr *)&address,
                            (socklen_t *)&addrlen);
 
        if (new_socket < 0) {
            perror("Accept failed");
            sem_post(&free_slots);
            continue;
        }
 
        client = new_client(new_socket, next_id);
        next_id++;
 
        if (pthread_create(&thread, NULL, client_thread, client) != 0) {
            perror("Thread failed");
            close(new_socket);
            pthread_mutex_lock(&clients_lock);
            client->used = 0;
            pthread_mutex_unlock(&clients_lock);
            sem_post(&free_slots);
        }
    }
 
    close(server_fd);
    return 0;
}