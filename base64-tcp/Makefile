CXX      = g++
CXXFLAGS = -Wall -Wextra -std=c++17

all: server client

server: server.cpp base64.hpp
	$(CXX) $(CXXFLAGS) -o server server.cpp

client: client.cpp base64.hpp
	$(CXX) $(CXXFLAGS) -o client client.cpp

clean:
	rm -f server client
