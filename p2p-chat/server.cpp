#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>
#include <cstring>
#include <ctime>
#include <cerrno>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define MAX_CLIENTS 30
#define BUF_SIZE    1024
#define SEPARATOR   "--------------------------------------------------"

using namespace std;

struct ClientInfo {
    int    fd;
    int    id;
    string addr;
};

static int next_id = 1;
static unordered_map<int, ClientInfo> clients; // fd → ClientInfo

static string now() {
    time_t t = time(nullptr);
    char buf[10];
    strftime(buf, sizeof(buf), "%H:%M:%S", localtime(&t));
    return buf;
}

static void send_to(int fd, const string& msg) {
    send(fd, msg.c_str(), msg.size(), 0);
}

// Relay msg to every client except skip_fd
static void relay_all(const string& msg, int skip_fd = -1) {
    for (auto& [fd, c] : clients) {
        if (fd != skip_fd)
            send_to(fd, msg);
    }
}

static string client_list_str() {
    if (clients.empty()) return "[server] No other clients connected.\n";
    string s = "[server] Online: ";
    for (auto& [fd, c] : clients)
        s += "client_" + to_string(c.id) + "  ";
    return s + "\n";
}

static int fd_for_id(int target_id) {
    for (auto& [fd, c] : clients)
        if (c.id == target_id) return fd;
    return -1;
}

static void disconnect_client(int fd) {
    if (clients.count(fd) == 0) return;
    ClientInfo& c = clients[fd];
    string msg = "[server] client_" + to_string(c.id) + " left the chat.\n";
    cout << "[" << now() << "] " << msg;
    relay_all(msg, fd);
    close(fd);
    clients.erase(fd);
}

// Route a message from sender_fd. Returns true if the sender should be disconnected.
static bool route_message(int sender_fd, const string& raw) {
    ClientInfo& sender = clients[sender_fd];
    string from = "client_" + to_string(sender.id);

    if (raw.rfind("/broadcast ", 0) == 0) {
        string text = raw.substr(11);
        string msg  = "[broadcast][" + now() + "] " + from + ": " + text + "\n";
        cout << msg;
        relay_all(msg, sender_fd);

    } else if (raw.rfind("/msg ", 0) == 0) {
        // Format: /msg <id> <text>
        size_t space = raw.find(' ', 5);
        if (space == string::npos) {
            send_to(sender_fd, "[server] Usage: /msg <client_id> <message>\n");
            return false;
        }
        try {
            int target_id = stoi(raw.substr(5, space - 5));
            string text   = raw.substr(space + 1);
            int target_fd = fd_for_id(target_id);
            if (target_fd < 0) {
                send_to(sender_fd, "[server] client_" + to_string(target_id) + " is not connected.\n");
                return false;
            }
            string msg = "[private][" + now() + "] " + from + ": " + text + "\n";
            cout << msg;
            send_to(target_fd, msg);
        } catch (const exception&) {
            send_to(sender_fd, "[server] Usage: /msg <client_id> <message>\n");
        }

    } else if (raw == "/list") {
        send_to(sender_fd, client_list_str());

    } else if (raw == "/exit") {
        return true; // caller handles disconnection

    } else {
        string help =
            "[server] Unknown command. Available commands:\n"
            "  /broadcast <message>   — send to all connected clients\n"
            "  /msg <id> <message>    — private message to client_<id>\n"
            "  /list                  — show connected clients\n"
            "  /exit                  — disconnect from server\n";
        send_to(sender_fd, help);
    }

    return false;
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        cerr << "Usage: " << argv[0] << " <port>\n";
        return 1;
    }

    int port = stoi(argv[1]);
    if (port <= 0) {
        cerr << "Error: invalid port number.\n";
        return 1;
    }

    int server_fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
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

    cout << "[*] P2P relay server listening on port " << port << "\n";
    cout << "    Admin: /list   /exit\n";
    cout << SEPARATOR << "\n";

    bool running = true;
    while (running) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(server_fd, &readfds);
        FD_SET(STDIN_FILENO, &readfds);
        int max_fd = server_fd;

        for (auto& [fd, c] : clients) {
            FD_SET(fd, &readfds);
            if (fd > max_fd) max_fd = fd;
        }

        struct timeval tv;
        tv.tv_sec  = 2;
        tv.tv_usec = 0;

        int activity = select(max_fd + 1, &readfds, nullptr, nullptr, &tv);
        if (activity < 0 && errno != EINTR) { perror("select"); continue; }

        // --- New connection ---
        if (FD_ISSET(server_fd, &readfds)) {
            sockaddr_in client_addr{};
            socklen_t   len = sizeof(client_addr);
            int client_fd = accept(server_fd, (sockaddr*)&client_addr, &len);
            if (client_fd < 0) { perror("accept"); continue; }

            if ((int)clients.size() >= MAX_CLIENTS) {
                string full = "[server] Server full. Try again later.\n";
                send(client_fd, full.c_str(), full.size(), 0);
                close(client_fd);
                continue;
            }

            int    id       = next_id++;
            string addr_str = string(inet_ntoa(client_addr.sin_addr)) + ":" +
                              to_string(ntohs(client_addr.sin_port));
            clients[client_fd] = { client_fd, id, addr_str };

            cout << "[" << now() << "] [+] client_" << id
                 << " connected (" << addr_str << ")\n";

            // Welcome the new client
            string welcome =
                "[server] Welcome! You are client_" + to_string(id) + ".\n" +
                client_list_str() +
                "[server] Commands: /broadcast <msg>  "
                "/msg <id> <msg>  /list  /exit\n";
            send_to(client_fd, welcome);

            // Announce to existing clients
            string notify = "[server] client_" + to_string(id) + " joined.\n";
            relay_all(notify, client_fd);
        }

        // --- Admin stdin ---
        if (FD_ISSET(STDIN_FILENO, &readfds)) {
            string cmd;
            if (!getline(cin, cmd) || cmd == "/exit") {
                string bye = "[server] Server shutting down. Goodbye.\n";
                relay_all(bye);
                running = false;
                continue;
            }
            if (cmd == "/list") {
                cout << client_list_str();
            } else {
                cout << "    Admin commands: /list, /exit\n";
            }
        }

        // --- Client messages ---
        // Collect fds to disconnect after the iteration to avoid invalidating the map
        vector<int> to_disconnect;

        for (auto& [fd, c] : clients) {
            if (!FD_ISSET(fd, &readfds)) continue;

            char    buf[BUF_SIZE] = {};
            ssize_t n = recv(fd, buf, sizeof(buf) - 1, 0);
            if (n <= 0) {
                to_disconnect.push_back(fd);
                continue;
            }

            string msg(buf, n);
            while (!msg.empty() && (msg.back() == '\n' || msg.back() == '\r'))
                msg.pop_back();

            if (route_message(fd, msg))
                to_disconnect.push_back(fd);
        }

        for (int fd : to_disconnect)
            disconnect_client(fd);
    }

    for (auto& [fd, c] : clients)
        close(fd);
    close(server_fd);
    cout << "[*] Server shut down.\n";
    return 0;
}
