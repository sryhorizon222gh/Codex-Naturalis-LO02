#pragma once

#include <winsock2.h>

#include <cstddef>
#include <optional>
#include <string>

namespace canopy::lan {

class Winsock {
public:
    Winsock();
    ~Winsock();
    Winsock(const Winsock&) = delete;
    Winsock& operator=(const Winsock&) = delete;
};

class Socket {
public:
    explicit Socket(SOCKET socket);
    ~Socket();
    Socket(Socket&& other) noexcept;
    Socket& operator=(Socket&& other) noexcept;
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;

    SOCKET get() const { return socket_; }

private:
    SOCKET socket_;
};

Socket listenTcp(int port);
int listeningPort(const Socket& listener);
Socket acceptTcp(const Socket& listener);
Socket connectTcp(const std::string& host, int port);
bool sendLine(const Socket& socket, std::string line);

class LineReader {
public:
    bool receive(const Socket& socket);
    std::optional<std::string> take(std::size_t maxSize);
    std::optional<std::string> read(const Socket& socket, std::size_t maxSize);

private:
    std::string pending_;
};

}  // namespace canopy::lan
