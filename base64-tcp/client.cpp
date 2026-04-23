#include <iostream>
#include <string>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include "base64.hpp"

#define MSG_LEN 1024

using namespace std;
using namespace base64;

enum MsgType { MSG_REGULAR = 1, MSG_ACK = 2, MSG_CLOSE = 3 };

struct Message {
    int  type;
    char body[MSG_LEN];
};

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

    int sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_fd < 0) { perror("socket"); return 1; }

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr   = *(struct in_addr*)host->h_addr;
    server_addr.sin_port   = htons(port);

    if (connect(sock_fd, (sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("connect");
        return 1;
    }

    cout << "[+] Connected to " << server_ip << ":" << port << "\n";
    cout << "    Messages are Base64-encoded before transmission.\n";
    cout << "    Type '/exit' to quit.\n";
    cout << string(50, '-') << "\n";

    long bytes_sent = 0, bytes_recv = 0;
    struct timeval t_start, t_end;
    gettimeofday(&t_start, nullptr);

    while (true) {
        cout << "> ";
        string input;
        if (!getline(cin, input)) break;

        Message msg{};

        if (input == "/exit") {
            msg.type = MSG_CLOSE;
            strncpy(msg.body, to_base64("/exit").c_str(), MSG_LEN - 1);
            send(sock_fd, &msg, sizeof(msg), 0);
            cout << "[*] Session closed.\n";
            break;
        }

        if (input.empty()) continue;

        msg.type = MSG_REGULAR;
        strncpy(msg.body, to_base64(input).c_str(), MSG_LEN - 1);
        bytes_sent += send(sock_fd, &msg, sizeof(msg), 0);

        Message reply{};
        ssize_t n = recv(sock_fd, &reply, sizeof(reply), 0);
        if (n <= 0) {
            cout << "[-] Server disconnected.\n";
            break;
        }
        bytes_recv += n;

        cout << "    Server: " << from_base64(reply.body) << "\n";
    }

    gettimeofday(&t_end, nullptr);
    close(sock_fd);

    cout << string(50, '-') << "\n";
    cout << "  Bytes sent    : " << bytes_sent << "\n";
    cout << "  Bytes received: " << bytes_recv << "\n";
    cout << "  Session time  : " << (t_end.tv_sec - t_start.tv_sec) << "s\n";

    return 0;
}
