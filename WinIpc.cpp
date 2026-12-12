#include "LocalChannel.h"
#include "SemaphoreManager.h"
#include <windows.h>
#include <new>
#include <stdexcept>

namespace {
constexpr unsigned int magic = 0x434E5954u;
constexpr unsigned int version = 2u;

std::runtime_error windowsError(const std::string& action, DWORD code) {
    return std::runtime_error(action + " (Windows error " + std::to_string(code) + ")");
}

HANDLE openSemaphore(const std::string& name, LONG initial, LONG maximum, bool create) {
    const std::string key = "Local\\SyncTalk" + name;
    HANDLE handle = create ? CreateSemaphoreA(nullptr, initial, maximum, key.c_str())
                           : OpenSemaphoreA(SYNCHRONIZE | SEMAPHORE_MODIFY_STATE, FALSE, key.c_str());
    const auto error = GetLastError();
    if (!handle) throw windowsError("Open semaphore " + name, error);
    if (create && error == ERROR_ALREADY_EXISTS) {
        CloseHandle(handle);
        throw windowsError("Create semaphore " + name, error);
    }
    return handle;
}

bool waitFor(HANDLE handle, int timeout) {
    const auto code = WaitForSingleObject(handle, timeout < 0 ? INFINITE : static_cast<DWORD>(timeout));
    return code == WAIT_OBJECT_0;
}
}

SharedMemory::SharedMemory(const std::string& name, bool create)
    : name_(name), region_(nullptr), owner_(create) {
    const std::string key = "Local\\SyncTalk" + name;
    mapping_ = create ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                           0, sizeof(SharedRegion), key.c_str())
                      : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, key.c_str());
    const auto status = GetLastError();
    if (!mapping_) throw windowsError("Open shared memory " + name, status);
    if (create && status == ERROR_ALREADY_EXISTS) {
        CloseHandle(mapping_);
        throw windowsError("Create shared memory " + name, status);
    }
    region_ = static_cast<SharedRegion*>(MapViewOfFile(mapping_, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedRegion)));
    if (!region_) {
        const auto error = GetLastError();
        CloseHandle(mapping_);
        throw windowsError("Map shared memory " + name, error);
    }
    if (create) {
        ::new (region_) SharedRegion{};
        region_->magic = magic;
        region_->version = version;
    } else if (region_->magic != magic || region_->version != version) {
        UnmapViewOfFile(region_);
        CloseHandle(mapping_);
        throw std::runtime_error("Shared memory layout mismatch");
    }
}

SharedMemory::~SharedMemory() {
    UnmapViewOfFile(region_);
    CloseHandle(mapping_);
}

SemaphoreManager::SemaphoreManager(const std::string& prefix, int capacity, bool create) {
    try {
        empty_ = openSemaphore(prefix + "_empty", capacity, capacity, create);
        full_ = openSemaphore(prefix + "_full", 0, capacity, create);
        mutex_ = openSemaphore(prefix + "_mutex", 1, 1, create);
    } catch (...) {
        if (empty_) CloseHandle(empty_);
        if (full_) CloseHandle(full_);
        throw;
    }
}

SemaphoreManager::~SemaphoreManager() {
    CloseHandle(empty_);
    CloseHandle(full_);
    CloseHandle(mutex_);
}

bool SemaphoreManager::waitEmpty(int ms) { return waitFor(empty_, ms); }
bool SemaphoreManager::waitFull(int ms) { return waitFor(full_, ms); }
bool SemaphoreManager::lock(int ms) { return waitFor(mutex_, ms); }
void SemaphoreManager::postEmpty() { ReleaseSemaphore(empty_, 1, nullptr); }
void SemaphoreManager::postFull() { ReleaseSemaphore(full_, 1, nullptr); }
void SemaphoreManager::unlock() { ReleaseSemaphore(mutex_, 1, nullptr); }


LocalChannel::WakeEvent::WakeEvent(const std::string& name, bool create) {
    const std::string key = "Local\\SyncTalk" + name;
    handle = create ? CreateEventA(nullptr, FALSE, FALSE, key.c_str())
                    : OpenEventA(SYNCHRONIZE | EVENT_MODIFY_STATE, FALSE, key.c_str());
    const auto status = GetLastError();
    if (!handle) throw windowsError("Open IPC notification event", status);
    if (create && status == ERROR_ALREADY_EXISTS) {
        CloseHandle(handle);
        throw windowsError("Create IPC notification event", status);
    }
}

LocalChannel::WakeEvent::~WakeEvent() { CloseHandle(handle); }
void LocalChannel::WakeEvent::signal() const { SetEvent(handle); }
