#include "lan/tcp.hpp"

#include <mstcpip.h>
#include <ws2tcpip.h>

#include <stdexcept>
#include <utility>

namespace canopy::lan {
namespace {

std::runtime_error socketError(const std::string& operation)
{
    return std::runtime_error(operation + " (Winsock error " +
                              std::to_string(WSAGetLastError()) + ").");
}

void configurePeer(const Socket& socket)
{
    const DWORD sendTimeout = 2000;
    if (setsockopt(socket.get(), SOL_SOCKET, SO_SNDTIMEO,
                   reinterpret_cast<const char*>(&sendTimeout), sizeof(sendTimeout)) != 0) {
        throw socketError("Cannot set the TCP send timeout");
    }
    const BOOL noDelay = TRUE;
    setsockopt(socket.get(), IPPROTO_TCP, TCP_NODELAY,
               reinterpret_cast<const char*>(&noDelay), sizeof(noDelay));
    tcp_keepalive keepalive{1, 15000, 3000};
    DWORD returned = 0;
    WSAIoctl(socket.get(), SIO_KEEPALIVE_VALS, &keepalive, sizeof(keepalive),
             nullptr, 0, &returned, nullptr, nullptr);
}

}  // namespace

Winsock::Winsock()
{
    WSADATA data{};
    const int status = WSAStartup(MAKEWORD(2, 2), &data);
    if (status != 0) {
        throw std::runtime_error("Cannot start Winsock (error " + std::to_string(status) + ").");
    }
}

Winsock::~Winsock()
{
    WSACleanup();
}

Socket::Socket(SOCKET socket) : socket_(socket)
{
    if (socket_ == INVALID_SOCKET) {
        throw socketError("Cannot open a TCP socket");
    }
}

Socket::~Socket()
{
    if (socket_ != INVALID_SOCKET) {
        closesocket(socket_);
    }
}

Socket::Socket(Socket&& other) noexcept : socket_(std::exchange(other.socket_, INVALID_SOCKET))
{
}

Socket& Socket::operator=(Socket&& other) noexcept
{
    if (this != &other) {
        if (socket_ != INVALID_SOCKET) {
            closesocket(socket_);
        }
        socket_ = std::exchange(other.socket_, INVALID_SOCKET);
    }
    return *this;
}

Socket listenTcp(int port)
{
    Socket listener(socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    const BOOL exclusive = TRUE;
    if (setsockopt(listener.get(), SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                   reinterpret_cast<const char*>(&exclusive), sizeof(exclusive)) != 0) {
        throw socketError("Cannot reserve the server address");
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(static_cast<u_short>(port));
    if (bind(listener.get(), reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
        throw socketError("Cannot bind TCP port " + std::to_string(port));
    }
    if (listen(listener.get(), SOMAXCONN) != 0) {
        throw socketError("Cannot listen for TCP connections");
    }
    return listener;
}

int listeningPort(const Socket& listener)
{
    sockaddr_in address{};
    int length = sizeof(address);
    if (getsockname(listener.get(), reinterpret_cast<sockaddr*>(&address), &length) != 0) {
        throw socketError("Cannot read the listening port");
    }
    return ntohs(address.sin_port);
}

Socket acceptTcp(const Socket& listener)
{
    Socket peer(accept(listener.get(), nullptr, nullptr));
    configurePeer(peer);
    return peer;
}

Socket connectTcp(const std::string& host, int port)
{
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<u_short>(port));
    if (inet_pton(AF_INET, host.c_str(), &address.sin_addr) != 1) {
        throw std::runtime_error("Enter the server's IPv4 address, for example 192.168.1.23.");
    }
    Socket peer(socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    if (connect(peer.get(), reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
        throw socketError("Cannot connect to " + host + ":" + std::to_string(port));
    }
    configurePeer(peer);
    return peer;
}

bool sendLine(const Socket& socket, std::string line)
{
    line += '\n';
    std::size_t offset = 0;
    while (offset < line.size()) {
        const int sent = send(socket.get(), line.data() + offset,
                              static_cast<int>(line.size() - offset), 0);
        if (sent <= 0) {
            return false;
        }
        offset += static_cast<std::size_t>(sent);
    }
    return true;
}

bool LineReader::receive(const Socket& socket)
{
    char chunk[4096];
    const int count = recv(socket.get(), chunk, sizeof(chunk), 0);
    if (count <= 0) {
        return false;
    }
    pending_.append(chunk, static_cast<std::size_t>(count));
    return true;
}

std::optional<std::string> LineReader::take(std::size_t maxSize)
{
    const auto end = pending_.find('\n');
    const auto length = end == std::string::npos ? pending_.size() : end;
    if (length > maxSize) {
        throw std::length_error("A TCP message exceeds the size limit.");
    }
    if (end == std::string::npos) {
        return std::nullopt;
    }
    auto line = pending_.substr(0, end);
    pending_.erase(0, end + 1);
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    return line;
}

std::optional<std::string> LineReader::read(const Socket& socket, std::size_t maxSize)
{
    for (;;) {
        if (auto line = take(maxSize)) {
            return line;
        }
        if (!receive(socket)) {
            return std::nullopt;
        }
    }
}

}  // namespace canopy::lan
