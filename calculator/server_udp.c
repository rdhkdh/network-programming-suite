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

    int sock_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock_fd < 0) { perror("socket"); return 1; }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(port);

    if (bind(sock_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind"); return 1;
    }

    printf("[*] Calculator UDP server listening on port %d\n", port);
    puts(SEPARATOR);

    char buf[BUFFER_SIZE];
    struct sockaddr_in client_addr;
    socklen_t client_len = sizeof(client_addr);

    while (1) {
        memset(buf, 0, sizeof(buf));
        ssize_t n = recvfrom(sock_fd, buf, sizeof(buf) - 1, 0,
                             (struct sockaddr *)&client_addr, &client_len);
        if (n < 0) { perror("recvfrom"); continue; }

        buf[strcspn(buf, "\r\n")] = '\0';

        char client_str[64];
        snprintf(client_str, sizeof(client_str), "%s:%d",
                 inet_ntoa(client_addr.sin_addr),
                 ntohs(client_addr.sin_port));

        if (strcmp(buf, "exit") == 0) {
            /* UDP server stays up — other clients may still connect */
            printf("[-] Client %s sent exit.\n", client_str);
            continue;
        }

        printf("[%s] Received : %s\n", client_str, buf);

        float result = 0.0f;
        char  reply[BUFFER_SIZE];

        if (evaluate(buf, &result) == 0) {
            snprintf(reply, sizeof(reply), "%.4g", result);
        } else {
            snprintf(reply, sizeof(reply), "ERROR: invalid expression");
        }

        sendto(sock_fd, reply, strlen(reply), 0,
               (struct sockaddr *)&client_addr, client_len);
        printf("    Result   : %s\n", reply);
    }

    close(sock_fd);
    return 0;
}
