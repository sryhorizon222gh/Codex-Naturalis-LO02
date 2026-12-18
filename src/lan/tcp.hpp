#pragma once

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#else
#include <sys/socket.h>
#endif

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace canopy::lan {

#ifdef _WIN32
using NativeSocket = SOCKET;
inline constexpr NativeSocket kInvalidSocket = INVALID_SOCKET;
#else
using NativeSocket = int;
inline constexpr NativeSocket kInvalidSocket = -1;
#endif

class NetInit {
public:
    NetInit();
    ~NetInit();
    NetInit(const NetInit&) = delete;
    NetInit& operator=(const NetInit&) = delete;
};

using Winsock = NetInit;

class Socket {
public:
    Socket() noexcept = default;
    explicit Socket(NativeSocket socket);
    ~Socket();
    Socket(Socket&& other) noexcept;
    Socket& operator=(Socket&& other) noexcept;
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;

    NativeSocket get() const noexcept { return socket_; }
    bool valid() const noexcept { return socket_ != kInvalidSocket; }
    void close() noexcept;

private:
    NativeSocket socket_ = kInvalidSocket;
};

Socket listenTcp(int port);
int listeningPort(const Socket& listener);
Socket acceptTcp(const Socket& listener);
Socket connectTcp(const std::string& host, int port);
bool setNonBlocking(const Socket& socket, bool enabled);
bool sendLine(const Socket& socket, std::string line);
bool selectReadable(const std::vector<NativeSocket>& sockets, int timeoutMs,
                    std::vector<NativeSocket>& ready);
std::string localIpv4Hint();

enum class RecvStatus { Ok, WouldBlock, Closed };

class LineReader {
public:
    RecvStatus tryReceive(const Socket& socket);
    bool receive(const Socket& socket);
    std::optional<std::string> take(std::size_t maxSize);
    std::optional<std::string> read(const Socket& socket, std::size_t maxSize);
    void clear() { pending_.clear(); }

private:
    std::string pending_;
};

}  // namespace canopy::lan
