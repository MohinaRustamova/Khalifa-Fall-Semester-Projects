#include <stdio.h>      /* fgets, getchar, perror */            
#include <stdlib.h>     /* exit, EXIT_FAILURE     */          
#include <string.h>     /* strlen                 */            
#include <unistd.h>     /* fork, pipe, close, write, execvp  */ 
#include <sys/types.h>  /* pid_t                  */            
#include <sys/wait.h>   /* wait                   */
#include <fcntl.h>      /* open and its flags */                 
#include <errno.h>      /* errno, ENOENT    */                  
#include <signal.h>     /* signal, SIGINT */


#define MAX_LINE 1024   /* longest line we accept                 */
#define MAX_ARGS 64     /* most words in one command              */
#define MAX_CMDS 16     /* most commands in one line (15 pipes)   */
#define MAX_PATH     4096   /* longest folder path for the prompt      */
#define HISTORY_SIZE 100    /* how many lines the history remembers    */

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

/*Print a message*/
void show_message(char *message)
{
    write(1, message, strlen(message));
}

void show_error(char *message)
{
    write(2, message, strlen(message));
}

int syntax_error(char *message)
{
    show_error("myshell: syntax error: ");
    show_error(message);
    show_error("\n");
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

void show_prompt(void)
{
    char folder[MAX_PATH];
    if (getcwd(folder, MAX_PATH) == NULL) {
        folder[0] = '?';
        folder[1] = '\0';
    }
 
    /*terminal colour codes. */
    show_message("\033[1;32mmyshell\033[0m:\033[1;34m");
    show_message(folder);
    show_message("\033[0m$ ");
}

/*Read a line from input*/
int read_line(char line[])
{
    int ch;
    int len;
 
    if (fgets(line, MAX_LINE, stdin) == NULL)
        return 0;
 
    len = strlen(line);
 
    if (len > 0 && line[len - 1] == '\n') {
        line[len - 1] = '\0';              /* remove the trailing newline */
    } else if (len == MAX_LINE - 1) {
        /* No newline and the buffer is full,throw rest */
        show_message("myshell: input is too long\n");
        while ((ch = getchar()) != '\n' && ch != EOF)
            ;
        return -1;
    }
 
    return 1;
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

int save_word(Command *cmd, char *word, int *redirect)
{
    if (*redirect == READ_FILE) {
        cmd->in_file = word;
    } else if (*redirect == WRITE_FILE || *redirect == APPEND_FILE) {
        cmd->out_file = word;
        cmd->append = (*redirect == APPEND_FILE);
    } else {
        if (cmd->argc >= MAX_ARGS)
            return syntax_error("too many arguments");
        cmd->argv[cmd->argc] = word;
        cmd->argc++;
        cmd->argv[cmd->argc] = NULL;    /* execvp needs NULL at the end */
    }
 
    *redirect = NO_REDIRECT;
    return 0;
}

/*Parses a line into separate commands and words */
int parse_line(char line[], Command cmds[])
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
                if (save_word(&cmds[n], word, &redirect) == -1)
                    return -1;
            }
        }
 
        if (c == ' ' || c == '\t') {
            continue;
 
        } else if (c == '|') {
            if (redirect != NO_REDIRECT)
                return syntax_error("missing file name after redirection");
            if (cmds[n].argc == 0)
                return syntax_error("missing command before '|'");
            if (n + 1 >= MAX_CMDS)
                return syntax_error("too many pipes");
            n++;
            clear_command(&cmds[n]);
 
        } else if (c == '<' || c == '>') {
            if (redirect != NO_REDIRECT)
                return syntax_error("unexpected redirection symbol");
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
                    return syntax_error("missing closing quote");
            } else {
                line[w] = c;
                w++;
            }
        }
    }
 
    if (in_word) {                          /* the last word on the line */
        line[w] = '\0';
        if (save_word(&cmds[n], word, &redirect) == -1)
            return -1;
    }
 
    if (redirect != NO_REDIRECT)
        return syntax_error("missing file name after redirection");
 
    if (cmds[n].argc == 0) {
        if (n > 0)
            return syntax_error("missing command after '|'");
        if (cmds[0].in_file == NULL && cmds[0].out_file == NULL)
            return 0;                       /* the line was empty */
        return syntax_error("missing command");
    }
 
    return n + 1;
}

void run_cd(Command *cmd)
{
    char *folder;
 
    if (cmd->argc > 1)
        folder = cmd->argv[1];
    else
        folder = getenv("HOME");
 
    if (folder == NULL)
        folder = "/";
 
    if (chdir(folder) == -1) {
        show_error("myshell: cd: ");
        perror(folder);             
    }
}
void run_help(void)
{
    show_message(
        "MyShell - COSC354 Phase 1 (Local CLI Shell)\n"
        "\n"
        "Built-in commands (run inside the shell):\n"
        "  cd [dir]      change directory (no dir = HOME)\n"
        "  history       show the commands typed so far\n"
        "  help          show this message\n"
        "  exit | quit   leave the shell\n"
        "\n"
        "External commands (run with fork + execvp), for example:\n"
        "  ls, ls -l, pwd, mkdir, rmdir, rm, rm -r, touch, cat, echo,\n"
        "  cp, mv, wc, grep, sort, uniq, head, tail, date, whoami, ps,\n"
        "  clear, chmod, find ... and any program: ./phase1_new\n"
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
void child_exit(int status)
{
    close(0);
    exit(status);
}

void run_child(Command *cmd)
{
    if (apply_redirections(cmd) == -1)
        child_exit(EXIT_FAILURE);
 
    if (same_word(cmd->argv[0], "help")) {
        run_help();
        child_exit(EXIT_SUCCESS);
    }
    if (same_word(cmd->argv[0], "history")) {
        run_history();
        child_exit(EXIT_SUCCESS);
    }
     if (same_word(cmd->argv[0], "cd") || same_word(cmd->argv[0], "exit") ||
        same_word(cmd->argv[0], "quit"))
        child_exit(EXIT_SUCCESS);

    execvp(cmd->argv[0], cmd->argv);

    show_error("myshell: ");
    if (errno == ENOENT) {
        show_error(cmd->argv[0]);
        show_error(": command not found\n");
    } else {
        perror(cmd->argv[0]);
    }
    child_exit(EXIT_FAILURE);
}

/*Runs the pipeline of commands */
void run_pipeline(Command cmds[], int n)
{
    int pipes[MAX_CMDS - 1][2];
    pid_t pid;
    int created = 0;    /* how many pipes really exist      */
    int started = 0;    /* how many children really started */
    int i;
    int j;
 
    /* Create n-1 pipes*/
    for (i = 0; i < n - 1; i++) {
        if (pipe(pipes[i]) == -1) {
            perror("pipe");
            for (j = 0; j < created; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }
            return;
        }
        created++;
    }
 
    /* Fork() */
    for (i = 0; i < n; i++) {
        pid = fork();
 
        if (pid == -1) {
            perror("fork failed");
            break;                      
        }
 
        if (pid == 0) {    /*Child Process*/
            signal(SIGINT, SIG_DFL);

            if (i > 0)
                dup2(pipes[i - 1][0], 0);   /* input from the previous pipe */
            if (i < n - 1)
                dup2(pipes[i][1], 1);       /* output into the next pipe    */
 
            for (j = 0; j < created; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }
            run_child(&cmds[i]);
        }
        started++;
    }
    for (j = 0; j < created; j++) {
        close(pipes[j][0]);
        close(pipes[j][1]);
    }
 
    /* Wait for child processes to terminate */
    for (i = 0; i < started; i++)
        wait(NULL);
}

int main()
{
    char line[MAX_LINE];
    Command cmds[MAX_CMDS];
    int result;
    int n;
    signal(SIGINT, SIG_IGN);
 
    show_message("Welcome to MyShell (COSC354 Phase 1). Type 'help' for commands.\n");
 
    while (1) {
        show_prompt();
        result = read_line(line);
 
        if (result == 0) {              
            show_message("\n");
            break;
        }
        if (result == -1)               
            continue;
 
        n = 0;
        while (line[n] == ' ' || line[n] == '\t')
            n++;
        if (line[n] == '\0')
            continue;
 
        history_add(line);
 
        n = parse_line(line, cmds);
        if (n <= 0)                     /* empty line or a mistake */
            continue;
 
        if (n == 1 && (same_word(cmds[0].argv[0], "exit") ||
                       same_word(cmds[0].argv[0], "quit")))
            break;
 
        if (n == 1 && same_word(cmds[0].argv[0], "cd")) {
            run_cd(&cmds[0]);
            continue;
        }
 
        run_pipeline(cmds, n);
    }
 
    show_message("Goodbye!\n");
    return 0;
}
