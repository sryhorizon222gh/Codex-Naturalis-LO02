#include "lan/tcp.hpp"

#ifdef _WIN32
#include <mstcpip.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/time.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace canopy::lan {
namespace {

int lastError()
{
#ifdef _WIN32
    return WSAGetLastError();
#else
    return errno;
#endif
}

bool isWouldBlock(int code)
{
#ifdef _WIN32
    return code == WSAEWOULDBLOCK;
#else
    return code == EAGAIN || code == EWOULDBLOCK;
#endif
}

std::runtime_error socketError(const std::string& operation)
{
    return std::runtime_error(operation + " (socket error " + std::to_string(lastError()) + ").");
}

void closeNative(NativeSocket s) noexcept
{
    if (s == kInvalidSocket) return;
#ifdef _WIN32
    closesocket(s);
#else
    ::close(s);
#endif
}

void configurePeer(const Socket& socket)
{
#ifdef _WIN32
    const DWORD sendTimeout = 2000;
    setsockopt(socket.get(), SOL_SOCKET, SO_SNDTIMEO,
               reinterpret_cast<const char*>(&sendTimeout), sizeof(sendTimeout));
    const BOOL noDelay = TRUE;
    setsockopt(socket.get(), IPPROTO_TCP, TCP_NODELAY,
               reinterpret_cast<const char*>(&noDelay), sizeof(noDelay));
    tcp_keepalive keepalive{1, 15000, 3000};
    DWORD returned = 0;
    WSAIoctl(socket.get(), SIO_KEEPALIVE_VALS, &keepalive, sizeof(keepalive),
             nullptr, 0, &returned, nullptr, nullptr);
#else
    timeval sendTimeout{2, 0};
    setsockopt(socket.get(), SOL_SOCKET, SO_SNDTIMEO, &sendTimeout, sizeof(sendTimeout));
    const int noDelay = 1;
    setsockopt(socket.get(), IPPROTO_TCP, TCP_NODELAY, &noDelay, sizeof(noDelay));
    const int keep = 1;
    setsockopt(socket.get(), SOL_SOCKET, SO_KEEPALIVE, &keep, sizeof(keep));
#endif
}

}  // namespace

NetInit::NetInit()
{
#ifdef _WIN32
    WSADATA data{};
    const int status = WSAStartup(MAKEWORD(2, 2), &data);
    if (status != 0) {
        throw std::runtime_error("Cannot start Winsock (error " + std::to_string(status) + ").");
    }
#endif
}

NetInit::~NetInit()
{
#ifdef _WIN32
    WSACleanup();
#endif
}

Socket::Socket(NativeSocket socket) : socket_(socket)
{
    if (socket_ == kInvalidSocket) {
        throw socketError("Cannot open a TCP socket");
    }
}

Socket::~Socket()
{
    close();
}

Socket::Socket(Socket&& other) noexcept : socket_(std::exchange(other.socket_, kInvalidSocket))
{
}

Socket& Socket::operator=(Socket&& other) noexcept
{
    if (this != &other) {
        close();
        socket_ = std::exchange(other.socket_, kInvalidSocket);
    }
    return *this;
}

void Socket::close() noexcept
{
    closeNative(socket_);
    socket_ = kInvalidSocket;
}

Socket listenTcp(int port)
{
    Socket listener(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
#ifdef _WIN32
    const BOOL exclusive = TRUE;
    setsockopt(listener.get(), SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
               reinterpret_cast<const char*>(&exclusive), sizeof(exclusive));
#else
    const int reuse = 1;
    setsockopt(listener.get(), SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(static_cast<unsigned short>(port));
    if (::bind(listener.get(), reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
        throw socketError("Cannot bind TCP port " + std::to_string(port));
    }
    if (::listen(listener.get(), SOMAXCONN) != 0) {
        throw socketError("Cannot listen for TCP connections");
    }
    return listener;
}

int listeningPort(const Socket& listener)
{
    sockaddr_in address{};
    socklen_t length = sizeof(address);
    if (::getsockname(listener.get(), reinterpret_cast<sockaddr*>(&address), &length) != 0) {
        throw socketError("Cannot read the listening port");
    }
    return ntohs(address.sin_port);
}

Socket acceptTcp(const Socket& listener)
{
    Socket peer(::accept(listener.get(), nullptr, nullptr));
    configurePeer(peer);
    return peer;
}

Socket connectTcp(const std::string& host, int port)
{
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(port));
    if (::inet_pton(AF_INET, host.c_str(), &address.sin_addr) != 1) {
        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        addrinfo* res = nullptr;
        const std::string portStr = std::to_string(port);
        if (::getaddrinfo(host.c_str(), portStr.c_str(), &hints, &res) != 0 || !res) {
            throw std::runtime_error("Cannot resolve server address: " + host);
        }
        address = *reinterpret_cast<const sockaddr_in*>(res->ai_addr);
        ::freeaddrinfo(res);
    }
    Socket peer(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    if (::connect(peer.get(), reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
        throw socketError("Cannot connect to " + host + ":" + std::to_string(port));
    }
    configurePeer(peer);
    return peer;
}

bool setNonBlocking(const Socket& socket, bool enabled)
{
    if (!socket.valid()) return false;
#ifdef _WIN32
    u_long mode = enabled ? 1 : 0;
    return ::ioctlsocket(socket.get(), FIONBIO, &mode) == 0;
#else
    const int flags = ::fcntl(socket.get(), F_GETFL, 0);
    if (flags < 0) return false;
    return ::fcntl(socket.get(), F_SETFL, enabled ? (flags | O_NONBLOCK) : (flags & ~O_NONBLOCK)) == 0;
#endif
}

bool sendLine(const Socket& socket, std::string line)
{
    if (!socket.valid()) return false;
    line += '\n';
    std::size_t offset = 0;
    while (offset < line.size()) {
#ifdef MSG_NOSIGNAL
        constexpr int flags = MSG_NOSIGNAL;
#else
        constexpr int flags = 0;
#endif
        const auto sent = ::send(socket.get(), line.data() + offset,
                                 static_cast<int>(line.size() - offset), flags);
        if (sent > 0) {
            offset += static_cast<std::size_t>(sent);
            continue;
        }
        if (sent < 0 && isWouldBlock(lastError())) {
            continue;
        }
        return false;
    }
    return true;
}

bool selectReadable(const std::vector<NativeSocket>& sockets, int timeoutMs,
                    std::vector<NativeSocket>& ready)
{
    ready.clear();
    if (sockets.empty()) return true;
    fd_set set;
    FD_ZERO(&set);
    NativeSocket maxFd = 0;
    for (NativeSocket s : sockets) {
        if (s == kInvalidSocket) continue;
        FD_SET(s, &set);
        if (s > maxFd) maxFd = s;
    }
    timeval tv{};
    tv.tv_sec = timeoutMs / 1000;
    tv.tv_usec = (timeoutMs % 1000) * 1000;
#ifdef _WIN32
    const int nfds = 0;
#else
    const int nfds = maxFd + 1;
#endif
    const int rc = ::select(nfds, &set, nullptr, nullptr, &tv);
    if (rc < 0) {
#ifndef _WIN32
        if (errno == EINTR) return true;
#endif
        return false;
    }
    if (rc == 0) return true;
    for (NativeSocket s : sockets) {
        if (s != kInvalidSocket && FD_ISSET(s, &set)) ready.push_back(s);
    }
    return true;
}

std::string localIpv4Hint()
{
    try {
        NetInit init;
        Socket probe(::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP));
        sockaddr_in remote{};
        remote.sin_family = AF_INET;
        remote.sin_port = htons(53);
        ::inet_pton(AF_INET, "8.8.8.8", &remote.sin_addr);
        if (::connect(probe.get(), reinterpret_cast<const sockaddr*>(&remote), sizeof(remote)) == 0) {
            sockaddr_in local{};
            socklen_t len = sizeof(local);
            if (::getsockname(probe.get(), reinterpret_cast<sockaddr*>(&local), &len) == 0) {
                char buf[INET_ADDRSTRLEN]{};
                if (::inet_ntop(AF_INET, &local.sin_addr, buf, sizeof(buf))) {
                    std::string ip(buf);
                    if (ip != "0.0.0.0") return ip;
                }
            }
        }
    } catch (...) {
    }
    return "127.0.0.1";
}

RecvStatus LineReader::tryReceive(const Socket& socket)
{
    char chunk[4096];
    const auto count = ::recv(socket.get(), chunk, sizeof(chunk), 0);
    if (count > 0) {
        pending_.append(chunk, static_cast<std::size_t>(count));
        return RecvStatus::Ok;
    }
    if (count < 0 && isWouldBlock(lastError())) {
        return RecvStatus::WouldBlock;
    }
    return RecvStatus::Closed;
}

bool LineReader::receive(const Socket& socket)
{
    return tryReceive(socket) == RecvStatus::Ok;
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
        if (tryReceive(socket) != RecvStatus::Ok) {
            return std::nullopt;
        }
    }
}

}  // namespace canopy::lan
