#include <iostream>
#include <string>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "base64.hpp"

#define MSG_LEN  1024
#define BACKLOG  10

using namespace std;
using namespace base64;

// Protocol message types
enum MsgType { MSG_REGULAR = 1, MSG_ACK = 2, MSG_CLOSE = 3 };

struct Message {
    int  type;
    char body[MSG_LEN];
};

// Reap zombie children so we don't leak processes
static void reap_children(int) {
    while (waitpid(-1, nullptr, WNOHANG) > 0);
}

static void handle_client(int sd, const string& addr) {
    cout << "[+] Client connected: " << addr << "\n";
    Message msg;

    while (true) {
        memset(&msg, 0, sizeof(msg));
        ssize_t n = recv(sd, &msg, sizeof(msg), 0);
        if (n <= 0) {
            cout << "[-] " << addr << " disconnected.\n";
            break;
        }
        if (msg.type == MSG_CLOSE) {
            cout << "[-] " << addr << " closed the session.\n";
            break;
        }

        string decoded = from_base64(msg.body);
        cout << "    [" << addr << "] encoded : " << msg.body  << "\n";
        cout << "    [" << addr << "] decoded : " << decoded   << "\n";

        // Send ACK with the decoded message echoed back
        Message ack;
        memset(&ack, 0, sizeof(ack));
        ack.type = MSG_ACK;
        string reply = "ACK: " + decoded;
        strncpy(ack.body, to_base64(reply).c_str(), MSG_LEN - 1);
        send(sd, &ack, sizeof(ack), 0);
    }

    close(sd);
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        cerr << "Usage: " << argv[0] << " <port>\n";
        return 1;
    }

    int port = atoi(argv[1]);
    if (port <= 0) {
        cerr << "Error: invalid port number.\n";
        return 1;
    }

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) { perror("socket"); return 1; }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(port);

    if (bind(server_fd, (sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("bind"); return 1;
    }
    if (listen(server_fd, BACKLOG) < 0) {
        perror("listen"); return 1;
    }

    // Automatically reap finished child processes
    struct sigaction sa{};
    sa.sa_handler = reap_children;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGCHLD, &sa, nullptr);

    cout << "[*] Base64-TCP server listening on port " << port << "\n";
    cout << string(50, '-') << "\n";

    while (true) {
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);
        int client_fd = accept(server_fd, (sockaddr*)&client_addr, &client_len);
        if (client_fd < 0) { perror("accept"); continue; }

        string client_str =
            string(inet_ntoa(client_addr.sin_addr)) + ":" +
            to_string(ntohs(client_addr.sin_port));

        pid_t pid = fork();
        if (pid == 0) {
            // Child: handle the client and exit
            close(server_fd);
            handle_client(client_fd, client_str);
            exit(0);
        }
        // Parent: close the client fd and loop back to accept
        close(client_fd);
    }

    close(server_fd);
    return 0;
}
