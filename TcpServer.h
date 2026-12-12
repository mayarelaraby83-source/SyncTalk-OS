#pragma once
#include <atomic>
#include <cstdint>
#include <thread>

class TcpServer {
public:
    TcpServer() = default;
    ~TcpServer();
    bool start(std::uint16_t port);
    void stop();
    bool running() const { return running_; }
    unsigned peers() const { return peers_; }
    unsigned long long forwarded() const { return forwarded_; }
private:
    std::thread worker_;
    std::atomic<bool> running_{false};
    std::atomic<bool> stopping_{false};
    std::atomic<unsigned> peers_{0};
    std::atomic<unsigned long long> forwarded_{0};
};
