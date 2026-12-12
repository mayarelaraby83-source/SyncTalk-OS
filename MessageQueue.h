#pragma once
#include "SharedMemory.h"
#include <mqueue.h>
#include <string>

class MessageQueue {
public:
    MessageQueue(const std::string& name, bool create);
    ~MessageQueue();
    MessageQueue(const MessageQueue&) = delete;
    MessageQueue& operator=(const MessageQueue&) = delete;

    bool send(const Message& value, int timeoutMs = 2000);
    bool receive(Message& value, int timeoutMs = -1);
    mqd_t descriptor() const { return mq_; }

private:
    std::string name_;
    mqd_t mq_;
    bool owner_;
};
