#include <stdio.h>      /* fgets, getchar, perror        */
#include <stdlib.h>     /* exit                          */
#include <string.h>     /* strlen                        */
#include <unistd.h>     /* read, write, close            */
#include <arpa/inet.h>  /* sockets                       */
 
#define PORT     8080
#define MAX_LINE 1024
#define END_MARK '\x04'     
 
/* Print text on the screen with write() */
void show_message(char *message)
{
    write(1, message, strlen(message));
}
 
/* Read one line from the keyboard.*/
int read_line(char line[])
{
    int ch;
    int len;
 
    if (fgets(line, MAX_LINE, stdin) == NULL)
        return 0;
 
    len = strlen(line);
 
    if (len == MAX_LINE - 1 && line[len - 1] != '\n') {
        show_message("myshell: input is too long\n");
        while ((ch = getchar()) != '\n' && ch != EOF)
            ;
        return -1;
    }
    if (len > 0 && line[len - 1] != '\n') {
        line[len] = '\n';
        line[len + 1] = '\0';
    }
 
    return 1;
}
 
int print_reply(int sock)
{
    char buffer[1024];
    int n;
    int i;
 
    while (1) {
        n = read(sock, buffer, 1024);
        if (n <= 0)
            return 0;
 
        for (i = 0; i < n; i++) {
            if (buffer[i] == END_MARK) {
                write(1, buffer, i);    
                return 1;
            }
        }
 
        write(1, buffer, n);            
    }
}
 
int main(int argc, char *argv[])
{
    int sock = 0;
    int result;
    struct sockaddr_in serv_addr;
    char line[MAX_LINE];
    char *server_ip = "127.0.0.1";      
 
    if (argc > 1)
        server_ip = argv[1];
 
    /* Stage 1: create the socket. */
    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        show_message("Socket creation error\n");
        return -1;
    }
 
    /* Define the server address. */
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);
 
    if (inet_pton(AF_INET, server_ip, &serv_addr.sin_addr) <= 0) {
        show_message("Invalid address / Address not supported\n");
        return -1;
    }
 
    /* Stage 2: connect to the server. */
    show_message("Connection request sent\n");

    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        show_message("Connection failed. Is the server running?\n");
        return -1;
    }
 
    show_message("Connected to MyShell. Type 'help' for commands.\n");
 
    while (1) {
        show_message("remote-myshell> ");
 
        result = read_line(line);
 
        if (result == 0) {              /* Ctrl+D ends the client */
            show_message("\n");
            break;
        }
        if (result == -1)               /* too long: ask for a new line */
            continue;
 
        if (send(sock, line, strlen(line), 0) < 0) {
            perror("send");
            break;
        }

        show_message("Message sent to server\n");
        show_message("Message received from server:\n");
 
        /* After exit or quit the server closes the connection, and that
         * ends this loop. It also ends it if the server stops. */
        if (print_reply(sock) == 0) {
            show_message("Disconnected from the server\n");
            break;
        }
    }
 
    close(sock);
    return 0;
}