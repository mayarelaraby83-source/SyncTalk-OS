#include "MessageQueue.h"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <stdexcept>

namespace {
long queueDepthLimit() {
    long limit = 10;
    if (std::FILE* file = std::fopen("/proc/sys/fs/mqueue/msg_max", "r")) {
        long detected = 0;
        if (std::fscanf(file, "%ld", &detected) == 1 && detected > 0) limit = detected;
        std::fclose(file);
    }
    return limit;
}

bool makeDeadline(timespec& deadline, int timeoutMs) {
    if (clock_gettime(CLOCK_REALTIME, &deadline) != 0) return false;
    const long nanos = deadline.tv_nsec + (timeoutMs % 1000) * 1000000L;
    deadline.tv_sec += timeoutMs / 1000 + nanos / 1000000000L;
    deadline.tv_nsec = nanos % 1000000000L;
    return true;
}
}

MessageQueue::MessageQueue(const std::string& name, bool create)
    : name_(name), mq_(-1), owner_(create) {
    if (create) {
        mq_attr attributes{};
        attributes.mq_maxmsg = std::min(16L, queueDepthLimit());
        attributes.mq_msgsize = sizeof(Message);
        mq_ = mq_open(name_.c_str(), O_CREAT | O_EXCL | O_RDWR, 0600, &attributes);
    } else {
        mq_ = mq_open(name_.c_str(), O_RDWR);
    }
    if (mq_ == static_cast<mqd_t>(-1))
        throw std::runtime_error("mq_open " + name + ": " + std::strerror(errno));

    mq_attr actual{};
    if (mq_getattr(mq_, &actual) != 0 || actual.mq_msgsize != static_cast<long>(sizeof(Message))) {
        mq_close(mq_);
        if (owner_) mq_unlink(name_.c_str());
        throw std::runtime_error("Message queue attributes or message size are incompatible");
    }
}

MessageQueue::~MessageQueue() {
    mq_close(mq_);
    if (owner_) mq_unlink(name_.c_str());
}

bool MessageQueue::send(const Message& value, int timeoutMs) {
    timespec deadline{};
    if (timeoutMs >= 0 && !makeDeadline(deadline, timeoutMs)) return false;
    const auto* data = reinterpret_cast<const char*>(&value);
    int result;
    do {
        result = timeoutMs < 0 ? mq_send(mq_, data, sizeof value, 0)
                               : mq_timedsend(mq_, data, sizeof value, 0, &deadline);
    } while (result == -1 && errno == EINTR);
    return result == 0;
}

bool MessageQueue::receive(Message& value, int timeoutMs) {
    timespec deadline{};
    if (timeoutMs >= 0 && !makeDeadline(deadline, timeoutMs)) return false;
    auto* data = reinterpret_cast<char*>(&value);
    ssize_t result;
    do {
        result = timeoutMs < 0 ? mq_receive(mq_, data, sizeof value, nullptr)
                               : mq_timedreceive(mq_, data, sizeof value, nullptr, &deadline);
    } while (result == -1 && errno == EINTR);
    return result == static_cast<ssize_t>(sizeof value);
}
