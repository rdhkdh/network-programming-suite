#include <iostream>
#include <string>
#include <atomic>
#include <thread>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>

#define BUF_SIZE  1024
#define SEPARATOR "--------------------------------------------------"

using namespace std;

static atomic<bool> running{true};

// Background thread: continuously receives and prints server messages
static void recv_loop(int sock_fd) {
    char buf[BUF_SIZE];
    while (running) {
        memset(buf, 0, sizeof(buf));
        ssize_t n = recv(sock_fd, buf, sizeof(buf) - 1, 0);
        if (n <= 0) {
            if (running) cout << "\n[-] Disconnected from server.\n";
            running = false;
            break;
        }
        // Clear current "> " prompt, print the incoming message, restore prompt
        cout << "\r" << string(80, ' ') << "\r";
        cout << buf;
        if (buf[n - 1] != '\n') cout << "\n";
        cout << "> " << flush;
    }
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        cerr << "Usage: " << argv[0] << " <server_ip> <port>\n";
        return 1;
    }

    const char* server_ip = argv[1];
    int port = atoi(argv[2]);
    if (port <= 0) {
        cerr << "Error: invalid port number.\n";
        return 1;
    }

    struct hostent* host = gethostbyname(server_ip);
    if (!host) {
        cerr << "Error: cannot resolve host '" << server_ip << "'\n";
        return 1;
    }

    int sock_fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock_fd < 0) { perror("socket"); return 1; }

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr   = *(struct in_addr*)host->h_addr_list[0];
    server_addr.sin_port   = htons(port);

    if (connect(sock_fd, (sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("connect");
        return 1;
    }

    cout << "[+] Connected to " << server_ip << ":" << port << "\n";
    cout << SEPARATOR << "\n";
    cout << "  /broadcast <message>   — send to all connected clients\n";
    cout << "  /msg <id> <message>    — private message to client_<id>\n";
    cout << "  /list                  — show connected clients\n";
    cout << "  /exit                  — disconnect\n";
    cout << SEPARATOR << "\n";

    // Start receiver in background; main thread handles sending
    thread receiver(recv_loop, sock_fd);

    while (running) {
        cout << "> ";
        string input;
        if (!getline(cin, input) || !running) break;

        if (input.empty()) continue;

        if (input == "/exit") {
            send(sock_fd, "/exit", 5, 0);
            running = false;
            break;
        }

        send(sock_fd, input.c_str(), input.size(), 0);
    }

    running = false;
    shutdown(sock_fd, SHUT_RDWR); // unblocks recv_loop if waiting on recv
    receiver.join();
    close(sock_fd);

    cout << "[*] Session ended.\n";
    return 0;
}
