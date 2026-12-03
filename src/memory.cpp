#include "memory.h"
#include "kernel_stealth.h"
#include <vector>

bool Memory::attach(const std::wstring& processName) {
    detach();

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

    handle_ = kstealth::stealProcessHandle(pid_, PROCESS_VM_READ);
    if (handle_) return true;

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

    // 1. محاولة الطريقة العادية (Windows Modules)
    HANDLE snap = CreateToolhelp32Snapshot(
        TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid_);
    if (snap != INVALID_HANDLE_VALUE) {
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
        if (result) return result;
    }

    // 2. طريقة الإيمولاتور: البحث بـ VirtualQueryEx عن ملف ELF
    uintptr_t addr = 0;
    MEMORY_BASIC_INFORMATION mbi;
    uintptr_t best_base = 0;
    size_t best_size = 0;

    while (VirtualQueryEx(handle_, (LPCVOID)addr, &mbi, sizeof(mbi))) {
        if (mbi.State == MEM_COMMIT && 
           (mbi.Protect == PAGE_EXECUTE_READ || mbi.Protect == PAGE_EXECUTE_READWRITE)) {
            
            // التأكد من أن هذا الريجيون هو libil2cpp (يبدأ بـ ELF header)
            uint32_t magic = readValid<uint32_t>((uintptr_t)mbi.BaseAddress);
            if (magic == 0x464C457F) { // \x7F ELF
                if (mbi.RegionSize > best_size) {
                    best_size = mbi.RegionSize;
                    best_base = (uintptr_t)mbi.BaseAddress;
                }
            }
        }
        addr = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
        if (addr < (uintptr_t)mbi.BaseAddress) break; // Overflow check
    }

    if (best_base != 0) {
        return ModuleInfo{ best_base, best_size };
    }

    return std::nullopt;
}
