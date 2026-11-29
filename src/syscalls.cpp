#include "syscalls.h"
#include "obfuscate.h"
#include <cstring>
#include <vector>
#include <optional>

// Global SSN storage. Zero = unresolved → wrappers fall back to Win32.
uint32_t g_ssn_NtReadVirtualMemory      = 0;
uint32_t g_ssn_NtOpenProcess            = 0;
uint32_t g_ssn_NtClose                  = 0;
uint32_t g_ssn_NtDuplicateObject        = 0;
uint32_t g_ssn_NtSetInformationThread   = 0;
uint32_t g_ssn_NtQuerySystemInformation = 0;

namespace syscall {

namespace {

// Stub prologue bytes: mov r10, rcx; mov eax, SSN; syscall
constexpr uint8_t STUB_PROLOGUE[] = { 0x4C, 0x8B, 0xD1, 0xB8 };
constexpr uint8_t STUB_SYSCALL[]  = { 0x0F, 0x05 };

bool isIntactStub(const uint8_t* p) {
    return std::memcmp(p, STUB_PROLOGUE, 4) == 0
        && std::memcmp(p + 8, STUB_SYSCALL, 2) == 0;
}

uint32_t extractSSN(const uint8_t* p) {
    uint32_t ssn = 0;
    std::memcpy(&ssn, p + 4, 4);
    return ssn;
}

// Halo's Gate: if the stub at funcAddr is hooked, walk neighbors (stride 0x20)
// until an intact stub is found, then back-calculate the SSN from distance.
struct NeighborHint { uint32_t ssn; };

std::optional<NeighborHint> findNeighborStub(uint8_t* funcAddr,
                                              uint8_t* textStart,
                                              uint8_t* textEnd) {
    const size_t STRIDE = 0x20;
    for (int dir = -1; dir <= 1; dir += 2) {
        uint8_t* p = funcAddr;
        for (int step = 0; step < 40; ++step) {
            if (dir < 0) {
                if (p - STRIDE < textStart) break;
                p -= STRIDE;
            } else {
                if (p + STRIDE > textEnd) break;
                p += STRIDE;
            }
            if (isIntactStub(p)) {
                const uint32_t nbrSSN = extractSSN(p);
                const intptr_t offset = (intptr_t)funcAddr - (intptr_t)p;
                const intptr_t ssnDelta = offset / (intptr_t)STRIDE;
                const intptr_t target = (intptr_t)nbrSSN + ssnDelta;
                if (target >= 0 && target <= 0x2000) {
                    return NeighborHint{ (uint32_t)target };
                }
            }
        }
    }
    return std::nullopt;
}

} // anon

uint32_t findSSN(const char* funcName) {
    HMODULE ntdll = GetModuleHandleW(XSW(L"ntdll.dll").c_str());
    if (!ntdll) return 0;

    uint8_t* fn = (uint8_t*)GetProcAddress(ntdll, funcName);
    if (!fn) return 0;

    if (isIntactStub(fn)) return extractSSN(fn);

    // Locate .text range to bound the neighbor scan.
    auto* dos = (IMAGE_DOS_HEADER*)ntdll;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;
    auto* nt = (IMAGE_NT_HEADERS*)((uint8_t*)ntdll + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;

    auto* sect = IMAGE_FIRST_SECTION(nt);
    uint8_t* textStart = nullptr;
    uint8_t* textEnd   = nullptr;
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        if (std::memcmp(sect[i].Name, ".text", 5) == 0) {
            textStart = (uint8_t*)ntdll + sect[i].VirtualAddress;
            textEnd   = textStart + sect[i].Misc.VirtualSize;
            break;
        }
    }
    if (!textStart) return 0;

    auto hint = findNeighborStub(fn, textStart, textEnd);
    return hint ? hint->ssn : 0;
}

bool init() {
    g_ssn_NtReadVirtualMemory      = findSSN("NtReadVirtualMemory");
    g_ssn_NtOpenProcess            = findSSN("NtOpenProcess");
    g_ssn_NtClose                  = findSSN("NtClose");
    g_ssn_NtDuplicateObject        = findSSN("NtDuplicateObject");
    g_ssn_NtSetInformationThread   = findSSN("NtSetInformationThread");
    g_ssn_NtQuerySystemInformation = findSSN("NtQuerySystemInformation");

    // Critical: without these, no memory access and no handle acquisition.
    return g_ssn_NtReadVirtualMemory != 0 && g_ssn_NtOpenProcess != 0;
}

HANDLE openProcess(DWORD pid, ACCESS_MASK mask) {
    if (!g_ssn_NtOpenProcess) {
        return OpenProcess(mask, FALSE, pid);
    }
    struct { PVOID UniqueProcess; PVOID UniqueThread; } oi{
        (PVOID)(ULONG_PTR)pid, nullptr
    };
    HANDLE h = nullptr;
    NTSTATUS st = NtOpenProcessStub(&h, mask, nullptr, &oi);
    return NT_SUCCESS(st) ? h : nullptr;
}

bool readMemory(HANDLE h, uintptr_t address, void* buf, size_t size) {
    if (!h || !address || !buf || !size) return false;
    if (!g_ssn_NtReadVirtualMemory) {
        SIZE_T got = 0;
        return ReadProcessMemory(h, (LPCVOID)address, buf, size, &got) && got == size;
    }
    SIZE_T got = 0;
    NTSTATUS st = NtReadVirtualMemoryStub(h, (PVOID)address, buf, size, &got);
    return NT_SUCCESS(st) && got == size;
}

bool closeHandle(HANDLE h) {
    if (!h) return false;
    if (!g_ssn_NtClose) return CloseHandle(h) != 0;
    return NT_SUCCESS(NtCloseStub(h));
}

bool duplicateHandle(HANDLE src, HANDLE dst, HANDLE srcH, HANDLE* dstH,
                     ACCESS_MASK access, bool inherit) {
    if (!g_ssn_NtDuplicateObject) {
        return DuplicateHandle(src, srcH, dst, dstH, access,
                               inherit ? TRUE : FALSE, 0) != 0;
    }
    const ULONG flags = inherit ? 2 : 0;
    return NT_SUCCESS(NtDuplicateObjectStub(src, srcH, dst, dstH, access, 0, flags));
}

bool hideThreadFromDebugger(HANDLE thread) {
    if (!g_ssn_NtSetInformationThread) return false;
    ULONG hide = 1;
    constexpr ULONG ThreadHideFromDebugger = 0x11;
    return NT_SUCCESS(NtSetInformationThreadStub(
        thread, ThreadHideFromDebugger, &hide, sizeof(hide)));
}

} // namespace syscall
