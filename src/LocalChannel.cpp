#include "LocalChannel.h"
#include <algorithm>
#include <stdexcept>

namespace {
std::string prefix(const std::string& token) {
    const auto valid = [](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
    };
    if (token.empty() || token.size() > 40 || !std::all_of(token.begin(), token.end(), valid))
        throw std::invalid_argument("Invalid local session identifier");
    return "/synctalk_" + token;
}
}

LocalChannel::LocalChannel(const std::string& token, bool host)
    : hostToGuest_(prefix(token) + "_out", host),
      guestToHost_(prefix(token) + "_in", host),
      outgoing_(host ? hostToGuest_ : guestToHost_),
      incoming_(host ? guestToHost_ : hostToGuest_) {}

bool LocalChannel::send(const Message& value) {
    auto& ring = outgoing_;
    if (!ring.sems.waitEmpty(0)) return false;
    if (!ring.sems.lock(0)) {
        ring.sems.postEmpty();
        return false;
    }
    ring.memory.put(value);
    ring.sems.postFull();
    ring.sems.unlock();
#ifdef _WIN32
    ring.notice.signal();
#else
    // A full notification queue already has a pending wake-up. The ring owns the data.
    ring.notices.send(value, 0);
#endif
    return true;
}

std::optional<Message> LocalChannel::receive() {
    auto& ring = incoming_;
    if (!ring.sems.waitFull(0)) return std::nullopt;
    if (!ring.sems.lock(0)) {
        ring.sems.postFull();
        return std::nullopt;
    }
    auto value = ring.memory.take();
    ring.sems.postEmpty();
    ring.sems.unlock();
    value.sender[USER_SIZE - 1] = '\0';
    value.text[TEXT_SIZE - 1] = '\0';
    return value;
}

std::optional<RingSnapshot> LocalChannel::outgoingSnapshot() {
    return snapshot(outgoing_);
}

std::optional<RingSnapshot> LocalChannel::incomingSnapshot() { return snapshot(incoming_); }

std::optional<RingSnapshot> LocalChannel::snapshot(Ring& ring) {
    if (!ring.sems.lock(0)) return std::nullopt;
    const RingSnapshot snapshot{ring.memory.count(), ring.memory.totalSent(), ring.memory.head(), ring.memory.tail(), ring.memory.peak()};
    ring.sems.unlock();
    return snapshot;
}

#ifndef _WIN32
void LocalChannel::drainNotifications() {
    Message ignored{};
    for (int i = 0; i < MAX_MESSAGES && incoming_.notices.receive(ignored, 0); ++i) {}
}
#endif
