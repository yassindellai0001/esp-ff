#pragma once
#include <Windows.h>
#include <winternl.h>
#include <cstdint>
#include <optional>

// Direct syscall stubs. The SSNs (Syscall Service Numbers) are read from
// ntdll at runtime via Halo's Gate, then invoked through our own stubs
// in syscalls.asm. This bypasses userland hooks on Nt* exports because we
// never call ntdll's function body — we jump straight to the syscall
// instruction with the resolved SSN.

extern "C" {
    extern uint32_t g_ssn_NtReadVirtualMemory;
    extern uint32_t g_ssn_NtOpenProcess;
    extern uint32_t g_ssn_NtClose;
    extern uint32_t g_ssn_NtDuplicateObject;
    extern uint32_t g_ssn_NtSetInformationThread;
    extern uint32_t g_ssn_NtQuerySystemInformation;

    NTSTATUS NTAPI NtReadVirtualMemoryStub(HANDLE, PVOID, PVOID, SIZE_T, PSIZE_T);
    NTSTATUS NTAPI NtOpenProcessStub(PHANDLE, ACCESS_MASK, PVOID, PVOID);
    NTSTATUS NTAPI NtCloseStub(HANDLE);
    NTSTATUS NTAPI NtDuplicateObjectStub(HANDLE, HANDLE, HANDLE, PHANDLE,
                                          ACCESS_MASK, ULONG, ULONG);
    NTSTATUS NTAPI NtSetInformationThreadStub(HANDLE, ULONG, PVOID, ULONG);
    NTSTATUS NTAPI NtQuerySystemInformationStub(ULONG, PVOID, ULONG, PULONG);
}

namespace syscall {

// Resolve all SSNs from ntdll. Returns false if any critical SSN fails
// (in which case the wrappers fall back to Win32 API).
bool init();

// Resolve one SSN by function name. Returns 0 on failure.
uint32_t findSSN(const char* funcName);

// High-level wrappers. Each falls back to Win32 if SSN is missing.
HANDLE openProcess(DWORD pid, ACCESS_MASK mask);
bool   readMemory(HANDLE h, uintptr_t address, void* buffer, size_t size);
bool   closeHandle(HANDLE h);
bool   duplicateHandle(HANDLE src, HANDLE dst, HANDLE srcH, HANDLE* dstH,
                       ACCESS_MASK access, bool inherit);
bool   hideThreadFromDebugger(HANDLE thread);

} // namespace syscall
