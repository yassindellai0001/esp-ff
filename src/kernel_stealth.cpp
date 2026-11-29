#include "kernel_stealth.h"
#include "syscalls.h"
#include "obfuscate.h"
#include <vector>
#include <cstring>

namespace kstealth {

bool patchEtw(uint8_t orig[3]) {
    HMODULE ntdll = GetModuleHandleW(XSW(L"ntdll.dll").c_str());
    if (!ntdll) return false;

    auto fn = reinterpret_cast<uint8_t*>(
        GetProcAddress(ntdll, XS("EtwEventWrite").c_str()));
    if (!fn) return false;

    DWORD old = 0;
    if (!VirtualProtect(fn, 3, PAGE_EXECUTE_READWRITE, &old)) return false;

    // Save original 3 bytes (mov r10, rcx / sub rsp, ... / etc.).
    std::memcpy(orig, fn, 3);

    // xor eax, eax ; ret
    //   eax = 0 → STATUS_SUCCESS, caller thinks the event was written.
    fn[0] = 0x31;
    fn[1] = 0xC0;
    fn[2] = 0xC3;

    VirtualProtect(fn, 3, old, &old);
    return true;
}

void restoreEtw(const uint8_t orig[3]) {
    HMODULE ntdll = GetModuleHandleW(XSW(L"ntdll.dll").c_str());
    if (!ntdll) return;

    auto fn = reinterpret_cast<uint8_t*>(
        GetProcAddress(ntdll, XS("EtwEventWrite").c_str()));
    if (!fn) return;

    DWORD old = 0;
    if (VirtualProtect(fn, 3, PAGE_EXECUTE_READWRITE, &old)) {
        std::memcpy(fn, orig, 3);
        VirtualProtect(fn, 3, old, &old);
    }
}

bool hideCurrentThread() {
    // Direct syscall stub if available; fallback to exported NtSetInformationThread.
    if (g_ssn_NtSetInformationThread) {
        ULONG hide = 1;
        constexpr ULONG ThreadHideFromDebugger = 0x11;
        return NT_SUCCESS(NtSetInformationThreadStub(
            GetCurrentThread(), ThreadHideFromDebugger, &hide, sizeof(hide)));
    }

    HMODULE ntdll = GetModuleHandleW(XSW(L"ntdll.dll").c_str());
    if (!ntdll) return false;
    using fn_t = NTSTATUS(NTAPI*)(HANDLE, ULONG, PVOID, ULONG);
    auto fn = reinterpret_cast<fn_t>(
        GetProcAddress(ntdll, XS("NtSetInformationThread").c_str()));
    if (!fn) return false;

    ULONG hide = 1;
    constexpr ULONG ThreadHideFromDebugger = 0x11;
    return NT_SUCCESS(fn(GetCurrentThread(), ThreadHideFromDebugger, &hide, sizeof(hide)));
}

bool hideThread(HANDLE thread) {
    if (!thread) return false;

    if (g_ssn_NtSetInformationThread) {
        ULONG hide = 1;
        constexpr ULONG ThreadHideFromDebugger = 0x11;
        return NT_SUCCESS(NtSetInformationThreadStub(
            thread, ThreadHideFromDebugger, &hide, sizeof(hide)));
    }

    HMODULE ntdll = GetModuleHandleW(XSW(L"ntdll.dll").c_str());
    if (!ntdll) return false;
    using fn_t = NTSTATUS(NTAPI*)(HANDLE, ULONG, PVOID, ULONG);
    auto fn = reinterpret_cast<fn_t>(
        GetProcAddress(ntdll, XS("NtSetInformationThread").c_str()));
    if (!fn) return false;

    ULONG hide = 1;
    constexpr ULONG ThreadHideFromDebugger = 0x11;
    return NT_SUCCESS(fn(thread, ThreadHideFromDebugger, &hide, sizeof(hide)));
}

// Handle steal: query all handles in the system, find one that:
//   - is in another process (not us, not the target)
//   - grants at least mask access to an object whose process is targetPid
//   - we can duplicate (source process allows PROCESS_DUP_HANDLE)
// Then DuplicateHandle it into our process.
//
// The NtDuplicateObject event still fires, but NtOpenProcess does not.
// This is the key difference: NtOpenProcess is the loudest syscall an
// anti-cheat can watch, and we avoid it entirely when a steal succeeds.
HANDLE stealProcessHandle(DWORD targetPid, ACCESS_MASK mask) {
    if (!g_ssn_NtQuerySystemInformation) return nullptr;

    // SystemExtendedHandleInformation = 0x40
    // Structure: { NumberOfHandles, Reserved, HandleEntry[] }
    // HandleEntry on x64: 40 bytes.
    struct HandleEntry {
        PVOID     Object;
        ULONG_PTR ProcessId;
        ULONG_PTR HandleValue;
        ULONG     GrantedAccess;
        USHORT    CreatorBackTraceIndex;
        USHORT    ObjectTypeIndex;
        ULONG     HandleAttributes;
        ULONG     Reserved;
    };
    struct InfoHeader {
        ULONG_PTR NumberOfHandles;
        ULONG_PTR Reserved;
    };

    ULONG size = 1 << 20;
    std::vector<uint8_t> buf;

    NTSTATUS st = 0xC0000004; // STATUS_INFO_LENGTH_MISMATCH
    for (int attempt = 0; attempt < 6 && st == 0xC0000004; ++attempt) {
        buf.resize(size);
        ULONG needed = 0;
        st = NtQuerySystemInformationStub(
            0x40, buf.data(), size, &needed);
        if (st == 0xC0000004) {
            size = (needed > size) ? needed : size * 2;
        }
    }
    if (!NT_SUCCESS(st)) return nullptr;

    const auto* hdr = reinterpret_cast<const InfoHeader*>(buf.data());
    const auto* entries = reinterpret_cast<const HandleEntry*>(
        buf.data() + 2 * sizeof(ULONG_PTR));

    const DWORD myPid = GetCurrentProcessId();

    for (ULONG_PTR i = 0; i < hdr->NumberOfHandles; ++i) {
        const auto& e = entries[i];

        if (e.ProcessId == myPid) continue;                    // skip self
        if (e.ProcessId == (ULONG_PTR)targetPid) continue;     // skip target
        if ((e.GrantedAccess & mask) != mask) continue;        // not enough access

        HANDLE src = syscall::openProcess((DWORD)e.ProcessId, PROCESS_DUP_HANDLE);
        if (!src) continue;

        HANDLE dup = nullptr;
        const bool ok = syscall::duplicateHandle(
            src, GetCurrentProcess(),
            reinterpret_cast<HANDLE>(e.HandleValue),
            &dup, mask, false);
        syscall::closeHandle(src);

        if (ok && dup) return dup;
    }
    return nullptr;
}

bool applyAll(HANDLE workerThread) {
    uint8_t orig[3] = {};
    bool etwOk   = patchEtw(orig);
    bool threadOk = workerThread ? hideThread(workerThread) : false;
    return etwOk && threadOk;
}

} // namespace kstealth
