#include "LocalChannel.h"
#include <chrono>
#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#else
#include <poll.h>
#endif

namespace {
template <typename Operation>
void retry(Operation operation) {
    using namespace std::chrono_literals;
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    while (!operation()) {
        if (std::chrono::steady_clock::now() >= deadline) throw std::runtime_error("IPC timed out");
        std::this_thread::sleep_for(1ms);
    }
}

Message value(int index) {
    Message result{"tester", ""};
    std::snprintf(result.text, sizeof result.text, "message-%03d", index);
    return result;
}

void verify(LocalChannel& channel, int index) {
    std::optional<Message> message;
    retry([&] { return (message = channel.receive()).has_value(); });
    if (std::string(message->text) != value(index).text) throw std::runtime_error("FIFO mismatch");
}
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const bool host = std::string(argv[1]) == "host";
    try {
        LocalChannel channel(argv[2], host);
        if (host) {
            for (int i = 0; i < MAX_MESSAGES; ++i)
                if (!channel.send(value(i))) throw std::runtime_error("Ring filled early");
            if (channel.send(value(MAX_MESSAGES))) throw std::runtime_error("Full ring accepted an extra frame");
            const auto stats = channel.outgoingSnapshot();
            if (!stats || stats->used != MAX_MESSAGES || stats->produced != MAX_MESSAGES || stats->head != 0 || stats->tail != 0 || stats->peak != MAX_MESSAGES)
                throw std::runtime_error("Incorrect ring snapshot");
            std::cout << "ready" << std::endl;
            for (int i = MAX_MESSAGES; i < 80; ++i) retry([&] { return channel.send(value(i)); });
            for (int i = 0; i < 40; ++i) verify(channel, 100 + i);
            const auto finalStats = channel.outgoingSnapshot();
            if (!finalStats || finalStats->peak != MAX_MESSAGES || finalStats->used != 0 || finalStats->produced != 80 || finalStats->head != 80 % MAX_MESSAGES || finalStats->tail != 80 % MAX_MESSAGES)
                throw std::runtime_error("Incorrect drained ring snapshot");
        } else {
            const auto incoming = channel.incomingSnapshot();
            if (!incoming || incoming->used != MAX_MESSAGES || incoming->peak != MAX_MESSAGES) throw std::runtime_error("Incoming snapshot mismatch");
#ifdef _WIN32
            if (WaitForSingleObject(channel.notificationHandle(), 0) != WAIT_OBJECT_0)
                throw std::runtime_error("Win32 event was not signaled after publishing");
            if (WaitForSingleObject(channel.notificationHandle(), 0) != WAIT_TIMEOUT)
                throw std::runtime_error("Win32 event did not auto-reset");
#else
            pollfd notification{channel.notificationDescriptor(), POLLIN, 0};
            if (poll(&notification, 1, 0) != 1 || !(notification.revents & POLLIN))
                throw std::runtime_error("A pending POSIX queue notification did not wake the receiver");
            channel.drainNotifications();
            if (poll(&notification, 1, 0) != 0)
                throw std::runtime_error("POSIX queue notifications remained after draining");
#endif
            for (int i = 0; i < 80; ++i) verify(channel, i);
            for (int i = 0; i < 40; ++i) retry([&] { return channel.send(value(100 + i)); });
        }
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
