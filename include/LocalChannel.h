#pragma once
#include "SharedMemory.h"
#include "SemaphoreManager.h"
#include <optional>
#ifndef _WIN32
#include "MessageQueue.h"
#endif

struct RingSnapshot {
    int used;
    unsigned long long produced;
    int head;
    int tail;
    int peak;
};

class LocalChannel {
public:
    LocalChannel(const std::string& token, bool host);
    bool send(const Message& value);
    std::optional<Message> receive();
    std::optional<RingSnapshot> outgoingSnapshot();
    std::optional<RingSnapshot> incomingSnapshot();
#ifdef _WIN32
    void* notificationHandle() const { return incoming_.notice.handle; }
#else
    int notificationDescriptor() const { return incoming_.notices.descriptor(); }
    void drainNotifications();
#endif

private:
#ifdef _WIN32
    struct WakeEvent {
        WakeEvent(const std::string& name, bool create);
        ~WakeEvent();
        void signal() const;
        void* handle;
    };
#endif
    struct Ring {
        Ring(const std::string& name, bool create)
            : memory(name + "_mem", create), sems(name, MAX_MESSAGES, create)
#ifdef _WIN32
            , notice(name + "_event", create)
#else
            , notices(name + "_mq", create)
#endif
        {}
        SharedMemory memory;
        SemaphoreManager sems;
#ifdef _WIN32
        WakeEvent notice;
#else
        MessageQueue notices;
#endif
    };
    static std::optional<RingSnapshot> snapshot(Ring& ring);
    Ring hostToGuest_;
    Ring guestToHost_;
    Ring& outgoing_;
    Ring& incoming_;
};
