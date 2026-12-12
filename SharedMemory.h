#pragma once
#include <string>

constexpr int MAX_MESSAGES = 16;
constexpr int USER_SIZE = 32;
constexpr int TEXT_SIZE = 256;

// Fixed-size TCP frame and shared-memory payload. Sizes include the terminator.
struct Message {
    char sender[USER_SIZE];
    char text[TEXT_SIZE];
};

struct SharedRegion {
    unsigned int magic;
    unsigned int version;
    int head;
    int tail;
    int count;
    int peak;
    unsigned long long total_sent;
    Message entries[MAX_MESSAGES];
};

class SharedMemory {
public:
    SharedMemory(const std::string& name, bool create);
    ~SharedMemory();
    SharedMemory(const SharedMemory&) = delete;
    SharedMemory& operator=(const SharedMemory&) = delete;

    // Ring mutations and snapshots require the associated binary semaphore.
    void put(const Message& message);
    Message take();
    int head() const { return region_->head; }
    int tail() const { return region_->tail; }
    int peak() const { return region_->peak; }
    int count() const { return region_->count; }
    unsigned long long totalSent() const { return region_->total_sent; }

private:
    std::string name_;
#ifdef _WIN32
    void* mapping_ = nullptr;
#else
    int fd_ = -1;
#endif
    SharedRegion* region_ = nullptr;
    bool owner_;
};
