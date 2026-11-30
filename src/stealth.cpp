#include "stealth.h"
#include "apiresolver.h"
#include "obfuscate.h"
#include <intrin.h>
#include <random>
#include <psapi.h>

#pragma comment(lib, "psapi.lib")

namespace stealth {

std::wstring randomClass() {
    static const wchar_t cs[] =
        L"abcdefghijkmnopqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789";

    std::wstring out;
    out.reserve(14);
    out.push_back(L'C');

    ULONGLONG seed = GetTickCount64()
                   ^ ((ULONGLONG)GetCurrentProcessId() << 32)
                   ^ ((ULONGLONG)GetCurrentThreadId() << 16);

    for (int i = 0; i < 13; ++i) {
        seed ^= seed << 13;
        seed ^= seed >> 7;
        seed ^= seed << 17;
        out.push_back(cs[(seed >> 33) % (sizeof(cs) / sizeof(cs[0]) - 1)]);
    }
    return out;
}

void HandleRotator::init(DWORD pid, DWORD mask) {
    pid_        = pid;
    mask_       = mask;
    cur_        = api::OpenProcess
                ? api::OpenProcess(mask_, FALSE, pid_)
                : nullptr;
    lastRotate_ = GetTickCount64();
}

HANDLE HandleRotator::get() {
    if (GetTickCount64() - lastRotate_ > ROTATE_MS) {
        if (cur_) CloseHandle(cur_);
        cur_        = api::OpenProcess
                    ? api::OpenProcess(mask_, FALSE, pid_)
                    : nullptr;
        lastRotate_ = GetTickCount64();
    }
    return cur_;
}

void HandleRotator::shutdown() {
    if (cur_) CloseHandle(cur_);
    cur_        = nullptr;
    pid_        = 0;
    lastRotate_ = 0;
}

bool plausiblePtr(uintptr_t p) {
    if (p < 0x10000ULL)                return false;
    if (p >= 0x7FFFFFFFFFFFULL)        return false;
    if (p & 0x3ULL)                    return false;
    return true;
}

int jitter(int base, int amplitude) {
    if (amplitude <= 0) return base;
    static thread_local std::mt19937 rng{
        (uint32_t)GetTickCount64() ^ (uint32_t)GetCurrentThreadId()
    };
    std::uniform_int_distribution<int> d(-amplitude, amplitude);
    return base + d(rng);
}

void sleepJitter(int baseMs, int amplitudeMs) {
    std::this_thread::sleep_for(std::chrono::milliseconds(
        jitter(baseMs, amplitudeMs)));
}

bool isDebuggerPresent() {
    if (::IsDebuggerPresent()) return true;

    PVOID peb = nullptr;
#ifdef _M_X64
    peb = reinterpret_cast<PVOID>(__readgsqword(0x60));
#else
    peb = reinterpret_cast<PVOID>(__readfsdword(0x30));
#endif
    if (peb) {
        uint32_t ntGlobalFlag = *reinterpret_cast<uint32_t*>(reinterpret_cast<uintptr_t>(peb) + 0xBC);
        if (ntGlobalFlag != 0) return true;

        uint8_t beingDebugged = *reinterpret_cast<uint8_t*>(reinterpret_cast<uintptr_t>(peb) + 0x2);
        if (beingDebugged != 0) return true;
    }

    return false;
}

bool isAnalysisEnvironment() {
    const wchar_t* suspiciousDrivers[] = {
        L"VBoxGuest.sys",
        L"VBoxMouse.sys",
        L"VBoxSF.sys",
        L"VBoxVideo.sys",
        L"vmtoolsd.exe",
        L"vmwaretray.exe",
        L"vmwareuser.exe",
        L"VBoxService.exe",
        L"VBoxTray.exe",
        L"xenservice.exe",
        L"qemu-ga.exe",
    };

    for (const auto* drv : suspiciousDrivers) {
        if (GetFileAttributesW(drv) != INVALID_FILE_ATTRIBUTES)
            return true;
    }

    wchar_t username[MAX_PATH] = {};
    DWORD usernameLen = MAX_PATH;
    if (GetUserNameW(username, &usernameLen)) {
        const wchar_t* suspiciousUsers[] = {
            L"sandbox", L"virus", L"malware", L"test", L"user", L"admin",
            L"sandboxuser", L"analysis", L"cuckoo", L"joe", L"recon"
        };
        for (const auto* sus : suspiciousUsers) {
            if (_wcsicmp(username, sus) == 0)
                return true;
        }
    }

    SYSTEM_INFO si = {};
    GetNativeSystemInfo(&si);
    if (si.dwNumberOfProcessors <= 2) {
    }

    return false;
}

bool checkTimingAntiDebug() {
    uint64_t start = __rdtsc();
    __cpuid(0);
    uint64_t mid = __rdtsc();
    __cpuid(0);
    uint64_t end = __rdtsc();

    uint64_t delta1 = mid - start;
    uint64_t delta2 = end - mid;

    constexpr uint64_t THRESHOLD = 10000;
    if (delta1 > THRESHOLD || delta2 > THRESHOLD)
        return true;

    return false;
}

namespace {

LONG WINAPI stealthExceptionHandler(EXCEPTION_POINTERS* exc) {
    if (exc->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION) {
        return EXCEPTION_EXECUTE_HANDLER;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

LPVOID g_exceptionHandlerCookie = nullptr;

} // anonymous namespace

bool hideModuleFromPEB() {
    PVOID peb = nullptr;
#ifdef _M_X64
    peb = reinterpret_cast<PVOID>(__readgsqword(0x60));
#else
    peb = reinterpret_cast<PVOID>(__readfsdword(0x30));
#endif
    if (!peb) return false;

    uintptr_t ldrOffset = 0;
#ifdef _M_X64
    ldrOffset = 0x18;
#else
    ldrOffset = 0x0C;
#endif

    uintptr_t ldr = *reinterpret_cast<uintptr_t*>(reinterpret_cast<uintptr_t>(peb) + ldrOffset);
    if (!ldr) return false;

    uintptr_t listOffset = 0;
#ifdef _M_X64
    listOffset = 0x10;
#else
    listOffset = 0x0C;
#endif

    uintptr_t listHead = ldr + listOffset;
    uintptr_t current = *reinterpret_cast<uintptr_t*>(listHead);

    HMODULE ourModule = GetModuleHandleW(nullptr);
    wchar_t ourName[MAX_PATH] = {};
    GetModuleFileNameW(ourModule, ourName, MAX_PATH);

    while (current != listHead) {
        uintptr_t entryStart = current;

        uintptr_t namePtrOffset = 0;
#ifdef _M_X64
        namePtrOffset = 0x60;
#else
        namePtrOffset = 0x2C;
#endif

        uintptr_t namePtr = *reinterpret_cast<uintptr_t*>(entryStart + namePtrOffset);
        if (namePtr) {
            wchar_t modName[MAX_PATH] = {};
            SIZE_T read = 0;
            if (ReadProcessMemory(GetCurrentProcess(),
                                  reinterpret_cast<LPCVOID>(namePtr),
                                  modName,
                                  sizeof(modName),
                                  &read)) {
                if (_wcsicmp(modName, ourName) == 0) {
                    uintptr_t flink = *reinterpret_cast<uintptr_t*>(entryStart);
                    uintptr_t blink = *reinterpret_cast<uintptr_t*>(entryStart + sizeof(uintptr_t));

                    *reinterpret_cast<uintptr_t*>(blink) = flink;
                    *reinterpret_cast<uintptr_t*>(flink + sizeof(uintptr_t)) = blink;

                    uintptr_t memListOffset = 0;
#ifdef _M_X64
                    memListOffset = 0x10;
#else
                    memListOffset = 0x08;
#endif
                    uintptr_t memFlink = *reinterpret_cast<uintptr_t*>(entryStart + memListOffset);
                    uintptr_t memBlink = *reinterpret_cast<uintptr_t*>(entryStart + memListOffset + sizeof(uintptr_t));
                    *reinterpret_cast<uintptr_t*>(memBlink) = memFlink;
                    *reinterpret_cast<uintptr_t*>(memFlink + sizeof(uintptr_t)) = memBlink;

                    return true;
                }
            }
        }

        current = *reinterpret_cast<uintptr_t*>(current);
        if (current == listHead) break;
    }
    return false;
}

LONG installExceptionHandler() {
    g_exceptionHandlerCookie = AddVectoredExceptionHandler(1, stealthExceptionHandler);
    return (g_exceptionHandlerCookie != nullptr) ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH;
}

void uninstallExceptionHandler() {
    if (g_exceptionHandlerCookie) {
        RemoveVectoredExceptionHandler(g_exceptionHandlerCookie);
        g_exceptionHandlerCookie = nullptr;
    }
}

bool randomizeCodeProtection(void* codeStart, size_t codeSize) {
    DWORD oldProtect = 0;
    if (!VirtualProtect(codeStart, codeSize, PAGE_EXECUTE_READWRITE, &oldProtect))
        return false;
    volatile uint8_t* p = static_cast<volatile uint8_t*>(codeStart);
    for (size_t i = 0; i < codeSize; i += 4096)
        p[i] = p[i];
    VirtualProtect(codeStart, codeSize, oldProtect, &oldProtect);
    return true;
}

uint64_t getTickPrecise() {
    return __rdtsc();
}

} // namespace stealth
