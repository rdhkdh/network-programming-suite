#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>

#define BUFFER_SIZE 1024
#define SEPARATOR   "--------------------------------------------------"

/* Returns 0 on success, -1 on invalid expression. */
static int evaluate(const char *expr, float *result) {
    float a, b;
    char  op;
    if (sscanf(expr, "%f %c %f", &a, &op, &b) != 3) return -1;

    switch (op) {
        case '+': *result = a + b;          return 0;
        case '-': *result = a - b;          return 0;
        case '*': *result = a * b;          return 0;
        case '^': *result = powf(a, b);     return 0;
        case '/':
            if (b == 0.0f) {
                fprintf(stderr, "    Error: division by zero\n");
                return -1;
            }
            *result = a / b;
            return 0;
        default:
            fprintf(stderr, "    Error: unknown operator '%c'\n", op);
            return -1;
    }
}

static void handle_client(int client_fd, const char *addr) {
    char buf[BUFFER_SIZE];
    printf("[+] Client connected: %s\n", addr);

    while (1) {
        memset(buf, 0, sizeof(buf));
        ssize_t n = recv(client_fd, buf, sizeof(buf) - 1, 0);
        if (n <= 0) {
            printf("[-] Client %s disconnected.\n", addr);
            break;
        }

        buf[strcspn(buf, "\r\n")] = '\0'; /* strip trailing newline */

        if (strcmp(buf, "exit") == 0) {
            printf("[-] Client %s requested exit.\n", addr);
            break;
        }

        printf("    Received : %s\n", buf);

        float result = 0.0f;
        char  reply[BUFFER_SIZE];

        if (evaluate(buf, &result) == 0) {
            snprintf(reply, sizeof(reply), "%.4g", result);
        } else {
            snprintf(reply, sizeof(reply), "ERROR: invalid expression");
        }

        send(client_fd, reply, strlen(reply), 0);
        printf("    Result   : %s\n", reply);
    }

    close(client_fd);
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <port>\n", argv[0]);
        return 1;
    }

    int port = atoi(argv[1]);
    if (port <= 0) {
        fprintf(stderr, "Error: invalid port number.\n");
        return 1;
    }

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) { perror("socket"); return 1; }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(port);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind"); return 1;
    }
    if (listen(server_fd, 5) < 0) {
        perror("listen"); return 1;
    }

    printf("[*] Calculator TCP server listening on port %d\n", port);
    puts(SEPARATOR);

    while (1) {
        struct sockaddr_in client_addr;
        socklen_t len = sizeof(client_addr);
        int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &len);
        if (client_fd < 0) { perror("accept"); continue; }

        char addr_str[64];
        snprintf(addr_str, sizeof(addr_str), "%s:%d",
                 inet_ntoa(client_addr.sin_addr),
                 ntohs(client_addr.sin_port));

        handle_client(client_fd, addr_str);
        /* Loop back to accept the next client */
    }

    close(server_fd);
    return 0;
}
