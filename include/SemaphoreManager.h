#pragma once
#include <string>
#ifndef _WIN32
#include <semaphore.h>
#endif

class SemaphoreManager {
public:
    SemaphoreManager(const std::string& prefix, int capacity, bool create);
    ~SemaphoreManager();
    SemaphoreManager(const SemaphoreManager&) = delete;
    SemaphoreManager& operator=(const SemaphoreManager&) = delete;

    // Negative waits indefinitely. Zero tries once. Positive values are milliseconds.
    bool waitEmpty(int timeoutMs = -1);
    bool waitFull(int timeoutMs = -1);
    bool lock(int timeoutMs = -1);
    void postEmpty();
    void postFull();
    void unlock();

private:
#ifdef _WIN32
    void* empty_ = nullptr;
    void* full_ = nullptr;
    void* mutex_ = nullptr;
#else
    void closeSemaphore(sem_t* handle, const char* suffix) const;
    std::string prefix_;
    bool owner_;
    sem_t* empty_ = SEM_FAILED;
    sem_t* full_ = SEM_FAILED;
    sem_t* mutex_ = SEM_FAILED;
#endif
};
