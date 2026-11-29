#pragma once
#include <Windows.h>
#include <TlHelp32.h>
#include <string>
#include <cstdint>
#include <optional>

#include "syscalls.h"
#include "apiresolver.h"
#include "stealth.h"

// ModuleInfo: address range of a loaded DLL in the target process.
// base is the load address; size is the mapping size, used by the
// pattern scanner to bound its search region.
struct ModuleInfo {
    uintptr_t base = 0;
    size_t    size = 0;
};

// Handles everything process-related: attach, read, module enumeration.
// All reads go through syscall::readMemory (NtReadVirtualMemory direct
// syscall), with a Win32 fallback if the SSN could not be resolved.
// Plausibility of the source pointer is checked before every read to
// avoid crashing on garbage (honeypot pointers, stale data).
class Memory {
public:
    Memory() = default;
    Memory(const Memory&) = delete;
    Memory& operator=(const Memory&) = delete;
    ~Memory() { detach(); }

    // Locate process by name, open a read-only handle.
    // Returns false if process is not running or handle acquisition fails.
    bool attach(const std::wstring& processName);

    // Close handle. Safe to call multiple times.
    void detach();

    // Module base address (for pattern scanning). Returns nullopt if
    // module not found or process not attached.
    std::optional<uintptr_t> moduleBase(const std::wstring& moduleName) const;

    // Module base + size. Same conditions as moduleBase().
    std::optional<ModuleInfo> moduleInfo(const std::wstring& moduleName) const;

    // Typed read with pointer validation. Returns T{} on failure.
    // This is the safe default — use it everywhere except hot inner loops
    // where the pointer has already been validated.
    template <typename T>
    T readValid(uintptr_t address) const {
        if (!stealth::plausiblePtr(address)) return T{};
        return read<T>(address);
    }

    // Raw typed read. No plausibility check — caller's responsibility.
    // Returns T{} if the read fails (short read, invalid handle).
    template <typename T>
    T read(uintptr_t address) const {
        T out{};
        if (!handle_) return out;
        if (!syscall::readMemory(handle_, address, &out, sizeof(T))) return T{};
        return out;
    }

    // Bulk read for buffers (matrices, entity arrays, strings).
    // Validates pointer, ensures full read or returns false.
    bool readRaw(uintptr_t address, void* buffer, size_t size) const {
        if (!handle_ || !buffer || !size) return false;
        if (!stealth::plausiblePtr(address)) return false;
        return syscall::readMemory(handle_, address, buffer, size);
    }

    DWORD  pid()    const { return pid_; }
    HANDLE handle() const { return handle_; }
    bool   valid()  const { return handle_ != nullptr; }

private:
    HANDLE handle_ = nullptr;
    DWORD  pid_    = 0;
};
