#include "memory.h"
#include "kernel_stealth.h"

bool Memory::attach(const std::wstring& processName) {
    detach();

    // Find PID via Toolhelp snapshot.
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);

    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, processName.c_str()) == 0) {
                pid_ = pe.th32ProcessID;
                found = true;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    if (!found) return false;

    // Path 1: handle steal from a process that already has one.
    // Bypasses OpenProcess / NtOpenProcess ETW events entirely.
    // Only works if another process in our session already has PROCESS_VM_READ
    // on the target (e.g. emulator, overlay managers, benchmarks).
    handle_ = kstealth::stealProcessHandle(pid_, PROCESS_VM_READ);
    if (handle_) return true;

    // Path 2: direct syscall NtOpenProcess stub.
    // Falls back to Win32 OpenProcess inside syscall::openProcess if the
    // SSN was not resolved.
    handle_ = syscall::openProcess(
        pid_,
        PROCESS_VM_READ | PROCESS_QUERY_LIMITED_INFORMATION
    );
    return handle_ != nullptr;
}

void Memory::detach() {
    if (handle_) {
        syscall::closeHandle(handle_);
        handle_ = nullptr;
    }
    pid_ = 0;
}

std::optional<uintptr_t> Memory::moduleBase(const std::wstring& moduleName) const {
    auto info = moduleInfo(moduleName);
    return info ? std::optional<uintptr_t>(info->base) : std::nullopt;
}

std::optional<ModuleInfo> Memory::moduleInfo(const std::wstring& moduleName) const {
    if (!handle_ || !pid_) return std::nullopt;

    HANDLE snap = CreateToolhelp32Snapshot(
        TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid_);
    if (snap == INVALID_HANDLE_VALUE) return std::nullopt;

    MODULEENTRY32W me{};
    me.dwSize = sizeof(me);
    std::optional<ModuleInfo> result;

    if (api::Module32FirstW && api::Module32FirstW(snap, &me)) {
        do {
            if (_wcsicmp(me.szModule, moduleName.c_str()) == 0) {
                result = ModuleInfo{
                    reinterpret_cast<uintptr_t>(me.modBaseAddr),
                    static_cast<size_t>(me.modBaseSize)
                };
                break;
            }
        } while (api::Module32NextW && api::Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return result;
}
