# Network Programming Suite

A collection of four socket-programming projects written in C/C++, covering TCP/UDP communication, concurrent server design, application-layer protocols, and peer-to-peer messaging.

---

## Modules

| Module | Protocol | Concurrency | Key concept |
|---|---|---|---|
| `base64-tcp` | TCP | Multi-client via `fork()` | Application-layer encoding |
| `chat-server` | TCP | Multi-client via threads | Server-side broadcast |
| `calculator` | TCP + UDP | Sequential per-client | Protocol comparison |
| `p2p-chat` | TCP | Multi-client via `select()` | Client-controlled routing |

---

## Module 1 — Base64 TCP

Clients encode messages in Base64 before sending. The server decodes them, prints both forms, and sends a Base64-encoded acknowledgment. Multiple clients are handled concurrently using `fork()`.

**Message protocol**

```
struct Message {
    int  type;          // 1=regular, 2=ack, 3=close
    char body[1024];    // Base64-encoded payload
}
```

**Build**

```bash
cd base64-tcp
make
```

**Run**

```bash
# Terminal 1
./server 9000

# Terminal 2
./client 127.0.0.1 9000
```

**Example session**

```
[+] Connected to 127.0.0.1:9000
> Hello, world!
    Server: ACK: Hello, world!
> /exit
[*] Session closed.
--------------------------------------------------
  Bytes sent    : 368
  Bytes received: 376
  Session time  : 4s
```

---

## Module 2 — Chat Server

A multi-client broadcast chat server. Each client gets a dedicated thread on the server. Messages sent by one client are broadcast to all other connected clients with a timestamp.

**Build**

```bash
cd chat-server
make
```

**Run**

```bash
# Terminal 1 (server)
./server 9001

# Terminal 2 (client A)
./client 127.0.0.1 9001

# Terminal 3 (client B)
./client 127.0.0.1 9001
```

**Example session (client)**

```
[+] Connected to 127.0.0.1:9001
    Type a message and press Enter. Type '/exit' to quit.
--------------------------------------------------
[10:45:02] 127.0.0.1:52341 joined the chat.
> hey everyone
[10:45:09] 127.0.0.1:52342: hello!
> /exit
[*] Session ended.
```

---

## Module 3 — Network Calculator

A calculator client and server implemented in both TCP and UDP. The user interface is identical for both. The server evaluates arithmetic expressions and returns the result.

**Supported operators:** `+`  `-`  `*`  `/`  `^`  
**Supports:** floats, negative numbers

**Build**

```bash
cd calculator
make
```

**Run — TCP**

```bash
# Terminal 1
./server_tcp 9002

# Terminal 2
./client_tcp 127.0.0.1 9002
```

**Run — UDP**

```bash
# Terminal 1
./server_udp 9003

# Terminal 2
./client_udp 127.0.0.1 9003
```

**Example session**

```
[+] TCP client connected to 127.0.0.1 on port 9002
    Format  : <number> <op> <number>   e.g.  3.5 * -4
    Operators: + - * / ^
    Quit    : type 'exit'
--------------------------------------------------
> 3.5 * -4
    = -14
> 2 ^ 10
    = 1024
> 10 / 3
    = 3.333
> exit
[*] Session closed.
```

---

## Module 4 — P2P Chat

A peer-to-peer style chat system where **clients control message routing** — they decide who receives each message. The server acts as a lightweight relay/router, not a broadcaster. This is the key distinction from Module 2:

| | chat-server (Module 2) | p2p-chat (Module 4) |
|---|---|---|
| Who decides routing | Server broadcasts everything | Client chooses: all or specific peer |
| Server role | Active broadcaster | Passive relay only |
| Concurrency model | Thread per client | Single `select()` loop |
| Message modes | Broadcast only | Broadcast + private |

Each client is assigned a numeric ID (`client_1`, `client_2`, …) on connection. Clients use simple slash commands to route messages.

**Client commands**

| Command | Effect |
|---|---|
| `/broadcast <message>` | Relay to all connected clients |
| `/msg <id> <message>` | Private message to `client_<id>` only |
| `/list` | Show currently connected client IDs |
| `/exit` | Graceful disconnect |

**Server admin commands:** `/list`, `/exit` (notifies all clients before shutdown)

**Build**

```bash
cd p2p-chat
make
```

**Run**

```bash
# Terminal 1 — server
./server 9004

# Terminal 2 — client A
./client 127.0.0.1 9004

# Terminal 3 — client B
./client 127.0.0.1 9004

# Terminal 4 — client C
./client 127.0.0.1 9004
```

**Example session (client A, assigned client_1)**

```
[+] Connected to 127.0.0.1:9004
--------------------------------------------------
  /broadcast <message>   — send to all connected clients
  /msg <id> <message>    — private message to client_<id>
  /list                  — show connected clients
  /exit                  — disconnect
--------------------------------------------------
[server] Welcome! You are client_1.
[server] Online: client_1
[server] client_2 joined.
> /list
[server] Online: client_1  client_2  client_3
> /broadcast hello everyone
[broadcast][11:02:14] client_1: hello everyone
> /msg 2 hey, private message for you
> /exit
[*] Session ended.
```

**Example session (client B, assigned client_2)**

```
[server] Welcome! You are client_2.
[broadcast][11:02:14] client_1: hello everyone
[private][11:02:31] client_1: hey, private message for you
```

---

## TCP vs UDP — Behavior Without a Running Server

| Scenario | TCP | UDP |
|---|---|---|
| Client starts without server | `connect()` fails immediately with *Connection refused* | Client starts normally, no error shown |
| Why | TCP requires a three-way handshake; the OS rejects the connection at the kernel level | UDP is connectionless — datagrams are sent into the network with no delivery guarantee |
| What the user sees | Error message and program exits | Client appears to work but `recvfrom()` blocks indefinitely waiting for a reply that never arrives |

This difference reflects TCP's reliability guarantee versus UDP's fire-and-forget model.

---

## Project Structure

```
network-programming-suite/
├── base64-tcp/
│   ├── server.cpp       # concurrent server (fork per client)
│   ├── client.cpp       # Base64 encoding client
│   ├── base64.hpp       # header-only Base64 encode/decode
│   └── Makefile
├── chat-server/
│   ├── server.cpp       # broadcast server (thread per client)
│   ├── client.cpp       # async send/receive client (two threads)
│   └── Makefile
├── calculator/
│   ├── server_tcp.c
│   ├── client_tcp.c
│   ├── server_udp.c
│   ├── client_udp.c
│   └── Makefile
├── p2p-chat/
│   ├── server.cpp       # relay server (select loop, no threads)
│   ├── client.cpp       # async send/receive client (two threads)
│   └── Makefile
└── README.md
```

## Requirements

- GCC / G++ with C11 / C++17 support
- POSIX-compliant OS (Linux / macOS)
- No external libraries beyond the C/C++ standard library
