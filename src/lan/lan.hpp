#pragma once

#include "core/rules.hpp"
#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace canopy {

namespace lan {

inline constexpr int defaultPort = 5555;
inline constexpr int defaultHubPort = 5556;

std::string localIpv4Hint();

class HubServer {
public:
    HubServer();
    ~HubServer();
    HubServer(const HubServer&) = delete;
    HubServer& operator=(const HubServer&) = delete;

    // Starts the server in a background thread. Returns the bound port, or 0 on failure.
    int start(int port, int heartbeatTimeoutSec = 45, std::string* error = nullptr);
    void stop();
    bool isRunning() const noexcept { return running_.load(); }
    int port() const noexcept { return port_.load(); }

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    std::atomic<bool> running_{false};
    std::atomic<int> port_{0};
    std::thread worker_;
};

class HubClient {
public:
    HubClient();
    ~HubClient();
    HubClient(const HubClient&) = delete;
    HubClient& operator=(const HubClient&) = delete;

    bool connectTo(const std::string& host, int port, std::string& error);
    void disconnect();
    bool isConnected() const noexcept;
    bool sendRaw(const std::string& jsonLine);
    bool sendPing();
    std::vector<std::string> poll(bool& disconnected);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace lan

// Legacy single-room LAN server/client (kept compatible with V1.1/V1.2 protocol and tests/lan.py).
int runLanServer(int playerCount, int port, RuleConfig rules);
int runLanClient(const std::string& host, int port);

// V2.0 multi-room hub server/client (Base 102, public boards, reconnect, chat).
int runHubServer(int port, int heartbeatTimeoutSec = 45);
int runHubClient(const std::string& host, int port);

}  // namespace canopy
