#include "SemaphoreManager.h"
#include <cerrno>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <stdexcept>

namespace {
sem_t* openSemaphore(const std::string& name, unsigned initial, bool create) {
    auto* semaphore = create ? sem_open(name.c_str(), O_CREAT | O_EXCL, 0600, initial)
                             : sem_open(name.c_str(), 0);
    if (semaphore == SEM_FAILED)
        throw std::runtime_error("sem_open " + name + ": " + std::strerror(errno));
    return semaphore;
}

bool waitFor(sem_t* semaphore, int timeoutMs) {
    timespec deadline{};
    if (timeoutMs > 0) {
        if (clock_gettime(CLOCK_REALTIME, &deadline) != 0) return false;
        const long nanos = deadline.tv_nsec + (timeoutMs % 1000) * 1000000L;
        deadline.tv_sec += timeoutMs / 1000 + nanos / 1000000000L;
        deadline.tv_nsec = nanos % 1000000000L;
    }

    int result;
    do {
        if (timeoutMs < 0) result = sem_wait(semaphore);
        else if (timeoutMs == 0) result = sem_trywait(semaphore);
        else result = sem_timedwait(semaphore, &deadline);
    } while (result == -1 && errno == EINTR);
    return result == 0;
}
}

SemaphoreManager::SemaphoreManager(const std::string& prefix, int capacity, bool create)
    : prefix_(prefix), owner_(create) {
    if (capacity <= 0) throw std::invalid_argument("Ring capacity must be positive");
    try {
        empty_ = openSemaphore(prefix_ + "_empty", static_cast<unsigned>(capacity), create);
        full_ = openSemaphore(prefix_ + "_full", 0, create);
        mutex_ = openSemaphore(prefix_ + "_mutex", 1, create);
    } catch (...) {
        closeSemaphore(empty_, "_empty");
        closeSemaphore(full_, "_full");
        throw;
    }
}

void SemaphoreManager::closeSemaphore(sem_t* handle, const char* suffix) const {
    if (handle == SEM_FAILED) return;
    sem_close(handle);
    if (owner_) sem_unlink((prefix_ + suffix).c_str());
}

SemaphoreManager::~SemaphoreManager() {
    closeSemaphore(empty_, "_empty");
    closeSemaphore(full_, "_full");
    closeSemaphore(mutex_, "_mutex");
}

bool SemaphoreManager::waitEmpty(int ms) { return waitFor(empty_, ms); }
bool SemaphoreManager::waitFull(int ms) { return waitFor(full_, ms); }
bool SemaphoreManager::lock(int ms) { return waitFor(mutex_, ms); }
void SemaphoreManager::postEmpty() { sem_post(empty_); }
void SemaphoreManager::postFull() { sem_post(full_); }
void SemaphoreManager::unlock() { sem_post(mutex_); }
