#include "SharedMemory.h"
#include <cassert>
#ifndef _WIN32
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <new>
#include <stdexcept>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
constexpr unsigned int magic = 0x434E5954u;
constexpr unsigned int version = 2u;

std::runtime_error error(const char* call) {
    return std::runtime_error(std::string(call) + ": " + std::strerror(errno));
}
}

SharedMemory::SharedMemory(const std::string& name, bool create) : name_(name), owner_(create) {
    fd_ = shm_open(name_.c_str(), create ? O_CREAT | O_EXCL | O_RDWR : O_RDWR, 0600);
    if (fd_ < 0) throw error("shm_open");

    try {
        if (create && ftruncate(fd_, sizeof(SharedRegion)) < 0) throw error("ftruncate");
        struct stat status {};
        if (fstat(fd_, &status) < 0) throw error("fstat");
        if (status.st_size != static_cast<off_t>(sizeof(SharedRegion)))
            throw std::runtime_error("Shared-memory size mismatch");

        void* view = mmap(nullptr, sizeof(SharedRegion), PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
        if (view == MAP_FAILED) throw error("mmap");
        region_ = static_cast<SharedRegion*>(view);
        if (create) {
            ::new (region_) SharedRegion{};
            region_->magic = magic;
            region_->version = version;
        } else if (region_->magic != magic || region_->version != version) {
            throw std::runtime_error("Shared-memory header is incompatible or still initializing");
        }
    } catch (...) {
        if (region_) munmap(region_, sizeof(SharedRegion));
        close(fd_);
        if (owner_) shm_unlink(name_.c_str());
        throw;
    }
}

SharedMemory::~SharedMemory() {
    munmap(region_, sizeof(SharedRegion));
    close(fd_);
    if (owner_) shm_unlink(name_.c_str());
}
#endif

void SharedMemory::put(const Message& message) {
    assert(region_->count >= 0 && region_->count < MAX_MESSAGES);
    region_->entries[region_->tail] = message;
    region_->tail = (region_->tail + 1) % MAX_MESSAGES;
    ++region_->count;
    if (region_->count > region_->peak) region_->peak = region_->count;
    ++region_->total_sent;
}

Message SharedMemory::take() {
    assert(region_->count > 0 && region_->count <= MAX_MESSAGES);
    const auto result = region_->entries[region_->head];
    region_->head = (region_->head + 1) % MAX_MESSAGES;
    --region_->count;
    return result;
}
