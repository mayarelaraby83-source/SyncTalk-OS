#include "MessageQueue.h"
#include "SemaphoreManager.h"
#include "SharedMemory.h"
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

namespace {
constexpr int totalMessages = 40;
constexpr int timeoutMs = 5000;

struct Resources {
    Resources(const std::string& prefix, bool owner)
        : memory(prefix + "_mem", owner),
          sync(prefix, MAX_MESSAGES, owner),
          queue(prefix + "_mq", owner) {}
    SharedMemory memory;
    SemaphoreManager sync;
    MessageQueue queue;
};

Message sample(int number) {
    Message message{"Mayar", ""};
    std::snprintf(message.text, sizeof(message.text), "message number %d", number);
    return message;
}

int produce(const std::string& prefix) {
    Resources resources(prefix, true);
    for (int i = 1; i <= totalMessages; ++i) {
        const auto message = sample(i);
        if (!resources.sync.waitEmpty(timeoutMs)) throw std::runtime_error("Ring stayed full");
        if (!resources.sync.lock(timeoutMs)) {
            resources.sync.postEmpty();
            throw std::runtime_error("Producer could not acquire the ring lock");
        }
        resources.memory.put(message);
        resources.sync.postFull();
        resources.sync.unlock();
        if (!resources.queue.send(message, timeoutMs))
            throw std::runtime_error("Could not notify the consumer");
    }
    std::cout << "Producer sent " << totalMessages << " frames\n";
    return 0;
}

int consume(const std::string& prefix) {
    std::unique_ptr<Resources> resources;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (!resources) {
        try {
            resources = std::make_unique<Resources>(prefix, false);
        } catch (const std::runtime_error&) {
            if (std::chrono::steady_clock::now() >= deadline) throw;
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
    }

    for (int i = 1; i <= totalMessages; ++i) {
        Message notified{};
        if (!resources->queue.receive(notified, timeoutMs))
            throw std::runtime_error("Timed out waiting for a queue notification");
        if (!resources->sync.waitFull(timeoutMs)) throw std::runtime_error("Ring stayed empty");
        if (!resources->sync.lock(timeoutMs)) {
            resources->sync.postFull();
            throw std::runtime_error("Consumer could not acquire the ring lock");
        }
        const auto taken = resources->memory.take();
        resources->sync.postEmpty();
        resources->sync.unlock();
        const auto expected = sample(i);
        if (std::memcmp(&taken, &expected, sizeof(Message)) != 0
            || std::memcmp(&notified, &expected, sizeof(Message)) != 0)
            throw std::runtime_error("Queue payload or ring FIFO mismatch");
    }
    std::cout << "Consumer verified " << totalMessages << " frames\n";
    return 0;
}

int runRole(const std::string& prefix, bool producer) {
    try {
        return producer ? produce(prefix) : consume(prefix);
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
}

int main(int argc, char** argv) {
    if (argc == 2) {
        const std::string role = argv[1];
        if (role == "producer" || role == "consumer")
            return runRole("/synctalk_demo_" + std::to_string(getuid()), role == "producer");
    }
    if (argc != 1) {
        std::cerr << "Usage: ipc_demo [producer|consumer]\n";
        return 2;
    }

    const std::string prefix = "/synctalk_demo_" + std::to_string(getuid()) + "_" + std::to_string(getpid());
    const auto child = fork();
    if (child < 0) {
        std::perror("fork");
        return 1;
    }
    if (child == 0) {
        const int result = runRole(prefix, false);
        std::cout.flush();
        _exit(result);
    }

    const int producer = runRole(prefix, true);
    int status = 0;
    pid_t waited;
    do { waited = waitpid(child, &status, 0); } while (waited == -1 && errno == EINTR);
    return producer == 0 && waited == child && WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : 1;
}
