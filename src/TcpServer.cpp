#include "TcpServer.h"
#include "SharedMemory.h"
#include <array>
#include <cstring>
#include <deque>
#include <future>
#include <string>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
using Socket = SOCKET;
constexpr Socket invalid = INVALID_SOCKET;
void closeSocket(Socket fd) { closesocket(fd); }
bool nonblocking(Socket fd) {
    u_long enabled = 1;
    return ioctlsocket(fd, FIONBIO, &enabled) == 0;
}
bool retryIO() {
    const auto error = WSAGetLastError();
    return error == WSAEWOULDBLOCK || error == WSAEINTR;
}
constexpr int sendFlags = 0;
#else
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
using Socket = int;
constexpr Socket invalid = -1;
void closeSocket(Socket fd) { close(fd); }
bool nonblocking(Socket fd) {
    return fd < FD_SETSIZE && fcntl(fd, F_SETFL, O_NONBLOCK) == 0;
}
bool retryIO() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }
constexpr int sendFlags = MSG_NOSIGNAL;
#endif

namespace {
constexpr std::size_t maxPeers = 32;
constexpr std::size_t maxPending = 128;
static_assert(sizeof(Message) == 288);

struct Peer {
    Socket fd;
    Message incoming{};
    std::size_t received = 0;
    std::size_t sent = 0;
    std::deque<Message> output;
    std::string name;
    bool closing = false;

    explicit Peer(Socket socket) : fd(socket) {}

    void enqueue(const Message& message) {
        if (output.size() >= maxPending) closing = true;
        if (!closing) output.push_back(message);
    }

    bool readFrame() {
        auto* bytes = reinterpret_cast<char*>(&incoming);
        const auto n = recv(fd, bytes + received, static_cast<int>(sizeof(Message) - received), 0);
        if (n <= 0) {
            closing = n == 0 || !retryIO();
            return false;
        }
        received += static_cast<std::size_t>(n);
        if (received != sizeof(Message)) return false;
        received = 0;
        incoming.sender[USER_SIZE - 1] = '\0';
        incoming.text[TEXT_SIZE - 1] = '\0';
        return true;
    }

    void flush() {
        const auto* bytes = reinterpret_cast<const char*>(&output.front());
        const auto n = send(fd, bytes + sent, static_cast<int>(sizeof(Message) - sent), sendFlags);
        if (n <= 0) {
            closing = n == 0 || !retryIO();
            return;
        }
        sent += static_cast<std::size_t>(n);
        if (sent == sizeof(Message)) {
            output.pop_front();
            sent = 0;
        }
    }
};

void publishRoster(std::vector<Peer>& clients) {
    for (auto& target : clients) {
        if (target.name.empty()) continue;
        target.enqueue(Message{"$roster", ""});
        for (const auto& peer : clients) {
            if (peer.closing || peer.name.empty()) continue;
            Message entry{"$member", ""};
            std::strncpy(entry.text, peer.name.c_str(), TEXT_SIZE - 1);
            target.enqueue(entry);
        }
    }
}
}

TcpServer::~TcpServer() { stop(); }

bool TcpServer::start(std::uint16_t port) {
    stop();
    stopping_ = false;
    forwarded_ = 0;
    std::promise<bool> opened;
    auto result = opened.get_future();
    worker_ = std::thread([this, port, opened = std::move(opened)]() mutable {
#ifdef _WIN32
        WSADATA winsock{};
        if (WSAStartup(MAKEWORD(2, 2), &winsock) != 0) {
            opened.set_value(false);
            return;
        }
        struct Cleanup { ~Cleanup() { WSACleanup(); } } cleanup;
#endif
        const Socket listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (listener == invalid) {
            opened.set_value(false);
            return;
        }
        int enabled = 1;
#ifdef _WIN32
        setsockopt(listener, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&enabled), sizeof(enabled));
#else
        setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled));
#endif
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(port);
        address.sin_addr.s_addr = htonl(INADDR_ANY);
        const bool listening = nonblocking(listener)
            && bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0
            && listen(listener, SOMAXCONN) == 0;
        running_ = listening;
        opened.set_value(listening);
        if (!listening) {
            closeSocket(listener);
            return;
        }

        std::vector<Peer> clients;
        clients.reserve(maxPeers);
        while (!stopping_) {
            fd_set readable, writable;
            FD_ZERO(&readable);
            FD_ZERO(&writable);
            FD_SET(listener, &readable);
            Socket highest = listener;
            for (const auto& peer : clients) {
                FD_SET(peer.fd, &readable);
                if (!peer.output.empty()) FD_SET(peer.fd, &writable);
                if (peer.fd > highest) highest = peer.fd;
            }
            timeval timeout{0, 40000};
#ifdef _WIN32
            const int ready = select(0, &readable, &writable, nullptr, &timeout);
#else
            const int ready = select(highest + 1, &readable, &writable, nullptr, &timeout);
#endif
            if (ready < 0 && !retryIO()) break;
            if (ready <= 0) continue;
            bool rosterChanged = false;
            for (auto& peer : clients) {
                if (peer.closing) continue;
                if (FD_ISSET(peer.fd, &writable)) peer.flush();
                if (peer.closing || !FD_ISSET(peer.fd, &readable) || !peer.readFrame()) continue;
                auto& message = peer.incoming;
                if (std::strcmp(message.sender, "$hello") == 0) {
                    const std::string name(message.text);
                    if (!name.empty() && name.size() < USER_SIZE && name.front() != '$') {
                        peer.name = name;
                        rosterChanged = true;
                    }
                } else if (message.sender[0] && message.sender[0] != '$' && message.text[0]) {
                    if (!peer.name.empty()) {
                        std::memset(message.sender, 0, sizeof(message.sender));
                        std::memcpy(message.sender, peer.name.data(), peer.name.size());
                    }
                    for (auto& target : clients) {
                        if (target.fd != peer.fd) target.enqueue(message);
                    }
                    ++forwarded_;
                }
            }
            for (auto it = clients.begin(); it != clients.end();) {
                if (it->closing) {
                    rosterChanged = rosterChanged || !it->name.empty();
                    closeSocket(it->fd);
                    it = clients.erase(it);
                } else {
                    ++it;
                }
            }
            if (rosterChanged) publishRoster(clients);
            if (FD_ISSET(listener, &readable)) {
                const Socket accepted = accept(listener, nullptr, nullptr);
                if (accepted != invalid) {
                    if (clients.size() < maxPeers && nonblocking(accepted)) clients.emplace_back(accepted);
                    else closeSocket(accepted);
                }
            }
            peers_ = static_cast<unsigned>(clients.size());
        }
        for (const auto& peer : clients) closeSocket(peer.fd);
        closeSocket(listener);
        peers_ = 0;
        running_ = false;
    });
    const bool started = result.get();
    if (!started) stop();
    return started;
}

void TcpServer::stop() {
    stopping_ = true;
    if (worker_.joinable()) worker_.join();
}
