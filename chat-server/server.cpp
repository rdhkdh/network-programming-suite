#include <iostream>
#include <string>
#include <vector>
#include <mutex>
#include <thread>
#include <algorithm>
#include <cstring>
#include <ctime>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define BUF_SIZE    1024
#define MAX_CLIENTS   30

using namespace std;

struct Client {
    int    fd;
    string addr;
};

static vector<Client> clients;
static mutex           clients_mtx;

static string now() {
    time_t t = time(nullptr);
    char buf[10];
    strftime(buf, sizeof(buf), "%H:%M:%S", localtime(&t));
    return buf;
}

// Send msg to every connected client except the one with fd == skip_fd
static void broadcast(const string& msg, int skip_fd = -1) {
    lock_guard<mutex> lock(clients_mtx);
    for (const auto& c : clients) {
        if (c.fd != skip_fd)
            send(c.fd, msg.c_str(), msg.size(), 0);
    }
}

static void remove_client(int fd) {
    lock_guard<mutex> lock(clients_mtx);
    clients.erase(
        remove_if(clients.begin(), clients.end(),
                  [fd](const Client& c) { return c.fd == fd; }),
        clients.end());
}

static void handle_client(Client client) {
    string joined = "[" + now() + "] " + client.addr + " joined the chat.\n";
    cout << joined;
    broadcast(joined, client.fd);

    char buf[BUF_SIZE];
    while (true) {
        memset(buf, 0, sizeof(buf));
        ssize_t n = recv(client.fd, buf, sizeof(buf) - 1, 0);
        if (n <= 0) break;

        string msg(buf, n);
        // Strip trailing newline for comparison
        string trimmed = msg;
        while (!trimmed.empty() && (trimmed.back() == '\n' || trimmed.back() == '\r'))
            trimmed.pop_back();

        if (trimmed == "/exit") break;

        string formatted = "[" + now() + "] " + client.addr + ": " + msg;
        if (formatted.back() != '\n') formatted += '\n';
        cout << formatted;
        broadcast(formatted, client.fd);
    }

    string left = "[" + now() + "] " + client.addr + " left the chat.\n";
    cout << left;
    broadcast(left, client.fd);

    remove_client(client.fd);
    close(client.fd);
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
    if (listen(server_fd, MAX_CLIENTS) < 0) {
        perror("listen"); return 1;
    }

    cout << "[*] Chat server listening on port " << port << "\n";
    cout << string(50, '-') << "\n";

    while (true) {
        sockaddr_in client_addr{};
        socklen_t   client_len = sizeof(client_addr);
        int client_fd = accept(server_fd, (sockaddr*)&client_addr, &client_len);
        if (client_fd < 0) { perror("accept"); continue; }

        {
            lock_guard<mutex> lock(clients_mtx);
            if ((int)clients.size() >= MAX_CLIENTS) {
                string full = "Server is full. Please try again later.\n";
                send(client_fd, full.c_str(), full.size(), 0);
                close(client_fd);
                continue;
            }
            clients.push_back({client_fd,
                string(inet_ntoa(client_addr.sin_addr)) + ":" +
                to_string(ntohs(client_addr.sin_port))});
        }

        // Each client gets its own thread
        thread(handle_client, clients.back()).detach();
    }

    close(server_fd);
    return 0;
}
