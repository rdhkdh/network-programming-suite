#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>

#define BUFFER_SIZE 1024
#define SEPARATOR   "--------------------------------------------------"

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <hostname> <port>\n", argv[0]);
        return 1;
    }

    const char *hostname = argv[1];
    int port = atoi(argv[2]);
    if (port <= 0) {
        fprintf(stderr, "Error: invalid port number.\n");
        return 1;
    }

    /* Resolve hostname to IP address */
    struct hostent *host = gethostbyname(hostname);
    if (!host) {
        fprintf(stderr, "Error: cannot resolve host '%s'\n", hostname);
        return 1;
    }

    int sock_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock_fd < 0) { perror("socket"); return 1; }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    memcpy(&server_addr.sin_addr, host->h_addr_list[0], host->h_length);
    server_addr.sin_port = htons(port);

    printf("[+] UDP client — server: %s (%s), port: %d\n",
           hostname, inet_ntoa(server_addr.sin_addr), port);
    printf("    Format  : <number> <op> <number>   e.g.  3.5 * -4\n");
    printf("    Operators: + - * / ^\n");
    printf("    Quit    : type 'exit'\n");
    puts(SEPARATOR);

    char buf[BUFFER_SIZE];

    while (1) {
        printf("> ");
        if (!fgets(buf, sizeof(buf), stdin)) break;

        buf[strcspn(buf, "\r\n")] = '\0';

        if (strcmp(buf, "exit") == 0) {
            sendto(sock_fd, "exit", 4, 0,
                   (struct sockaddr *)&server_addr, sizeof(server_addr));
            printf("[*] Session closed.\n");
            break;
        }

        if (strlen(buf) == 0) continue;

        sendto(sock_fd, buf, strlen(buf), 0,
               (struct sockaddr *)&server_addr, sizeof(server_addr));

        char result[BUFFER_SIZE] = {0};
        ssize_t n = recvfrom(sock_fd, result, sizeof(result) - 1, 0, NULL, NULL);
        if (n < 0) {
            perror("recvfrom");
            continue;
        }

        printf("    = %s\n", result);
    }

    close(sock_fd);
    return 0;
}
