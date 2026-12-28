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

#define MAX_LINE 1024   /* longest line we accept                 */
#define MAX_ARGS 64     /* most words in one command              */
#define MAX_CMDS 16     /* most commands in one line (15 pipes)   */
#define HISTORY_SIZE 100    /* how many lines the history remembers    */
#define PORT         8080   
#define END_MARK     '\x04' 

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

/*History*/
char history[HISTORY_SIZE][MAX_LINE];
int  history_total = 0;

int server_fd;

/*Print a message*/
void show_message(char *message)
{
    write(1, message, strlen(message));
}

void show_error(char *message)
{
    write(2, message, strlen(message));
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

/*Shows history*/
void history_add(char line[])
{
    int row = history_total % HISTORY_SIZE;
    int i = 0;
 
    while (line[i] != '\0') {
        history[row][i] = line[i];
        i++;
    }
    history[row][i] = '\0';
 
    history_total++;
}

/*clears terminal*/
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
void run_cd(Command *cmd, int client_socket)
{
    char *folder;
 
    if (cmd->argc > 1)
        folder = cmd->argv[1];
    else
        folder = getenv("HOME");
 
    if (folder == NULL)
        folder = "/";
 
     if (chdir(folder) == -1) {
        send_text(client_socket, "myshell: cd: ");
        send_text(client_socket, folder);
        send_text(client_socket, ": ");
        send_text(client_socket, strerror(errno));
        send_text(client_socket, "\n");
    }
}
void run_help(void)
{
    show_message(
        "MyShell - COSC354 Phase 2 (Remote CLI Shell)\n"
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
        "  cmd < in.txt   cmd > out.txt   cmd >> out.txt\n");
}
void run_history(void)
{
    int i = 0;
 
    if (history_total > HISTORY_SIZE)
        i = history_total - HISTORY_SIZE;
 
    /* Only a child runs this, so exit() prints the printf buffer once. */
    for (; i < history_total; i++)
        printf("%4d  %s\n", i + 1, history[i % HISTORY_SIZE]);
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

void run_child(Command *cmd)
{
    if (apply_redirections(cmd) == -1)
        exit(EXIT_FAILURE);
 
    if (same_word(cmd->argv[0], "help")) {
        run_help();
        exit(EXIT_SUCCESS);
    }
    if (same_word(cmd->argv[0], "history")) {
        run_history();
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

void run_pipeline(Command cmds[], int n, int client_socket)
{
    int pipes[MAX_CMDS - 1][2];
    pid_t pid;
    int created = 0;    
    int started = 0;    
    int i;
    int j;
    for (i = 0; i < n - 1; i++) {
        if (pipe(pipes[i]) == -1) {
            send_text(client_socket, "myshell: pipe failed\n");
            for (j = 0; j < created; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }
            return;
        }
        created++;
    }
    for (i = 0; i < n; i++) {
        pid = fork();
 
        if (pid == -1) {
            send_text(client_socket, "myshell: fork failed\n");
            break;                      
        }
 
        if (pid == 0) { /*Child process*/
            signal(SIGPIPE, SIG_DFL);
            dup2(client_socket, 1);
            dup2(client_socket, 2);
            if (i > 0)
                dup2(pipes[i - 1][0], 0);   /* input from the previous pipe */
            if (i < n - 1)
                dup2(pipes[i][1], 1);       /* output into the next pipe    */
            for (j = 0; j < created; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }
            close(client_socket);
            close(server_fd);
 
            run_child(&cmds[i]);
        }
        started++;
    }
    for (j = 0; j < created; j++) {
        close(pipes[j][0]);
        close(pipes[j][1]);
    }
     for (i = 0; i < started; i++)
        wait(NULL);
}
int handle_line(char line[], int client_socket)
{
    Command cmds[MAX_CMDS];
    int n = 0;
 
   
    while (line[n] == ' ' || line[n] == '\t')
        n++;
    if (line[n] == '\0')
        return 0;
 
    
    history_add(line);
 
    n = parse_line(line, cmds, client_socket);
    if (n <= 0)                      
        return 0;
    if (n == 1 && (same_word(cmds[0].argv[0], "exit") ||
                   same_word(cmds[0].argv[0], "quit")))
        return 1;
 
    if (n == 1 && same_word(cmds[0].argv[0], "cd")) {
        run_cd(&cmds[0], client_socket);
        return 0;
    }
 
    run_pipeline(cmds, n, client_socket);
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
void serve_client(int client_socket)
{
    char line[MAX_LINE];
    char end = END_MARK;
    int result;
    int finished = 0;
 
    history_total = 0;                  
 
    while (finished == 0) {
        result = read_command(client_socket, line);
 
        if (result == 0)               
            return;
 
        if (result == -1) {
            send_text(client_socket, "myshell: input is too long\n");
        } else {
            show_message("Message received from client: ");
            show_message(line);
            show_message("\n");
            finished = handle_line(line, client_socket);
        }

        if (finished == 0) {
            if (send(client_socket, &end, 1, 0) < 0)
                return;
            show_message("Reply sent to client\n");
        }
    }
 
    
    send_text(client_socket, "Goodbye!\n");
    show_message("Reply sent to client\n");
}
int main()
{
    int new_socket;
    int devnull;
    int opt = 1;
    struct sockaddr_in address;
    int addrlen = sizeof(address);
    signal(SIGPIPE, SIG_IGN);
    devnull = open("/dev/null", O_RDONLY);
    if (devnull != -1) {
        dup2(devnull, 0);
        close(devnull);
    }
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
 
    show_message("Server is listening on port 8080\n");
 
    /*  accept clients one after another*/
    while (1) {
        addrlen = sizeof(address);
        new_socket = accept(server_fd, (struct sockaddr *)&address,
                            (socklen_t *)&addrlen);
 
        if (new_socket < 0) {
            perror("Accept failed");
            continue;
        }
 
        show_message("Client connected\n");
        serve_client(new_socket);
        close(new_socket);
        show_message("Client disconnected\n");
    }
 
    close(server_fd);
    return 0;
}