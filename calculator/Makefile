CC     = gcc
CFLAGS = -Wall -Wextra -std=c11

all: server_tcp client_tcp server_udp client_udp

server_tcp: server_tcp.c
	$(CC) $(CFLAGS) -o server_tcp server_tcp.c -lm

client_tcp: client_tcp.c
	$(CC) $(CFLAGS) -o client_tcp client_tcp.c

server_udp: server_udp.c
	$(CC) $(CFLAGS) -o server_udp server_udp.c -lm

client_udp: client_udp.c
	$(CC) $(CFLAGS) -o client_udp client_udp.c

clean:
	rm -f server_tcp client_tcp server_udp client_udp
