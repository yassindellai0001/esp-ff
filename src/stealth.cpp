#include "stealth.h"
#include "apiresolver.h"
#include <random>

namespace stealth {

std::wstring randomClass() {
    // Charset excludes look-alikes (0/O, 1/l) — doesn't matter for
    // detection, but keeps logs readable.
    static const wchar_t cs[] =
        L"abcdefghijkmnopqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789";

    std::wstring out;
    out.reserve(14);
    out.push_back(L'C');  // Windows window class prefix convention

    ULONGLONG seed = GetTickCount64()
                   ^ ((ULONGLONG)GetCurrentProcessId() << 32)
                   ^ ((ULONGLONG)GetCurrentThreadId() << 16);

    // xorshift-style PRNG — fast, no CRT dependency, good enough for names.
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
    // Initial acquisition uses our NtOpenProcess stub (or Win32 fallback).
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
    if (p < 0x10000ULL)                return false;   // low memory
    if (p >= 0x7FFFFFFFFFFFULL)        return false;   // kernel space
    if (p & 0x3ULL)                    return false;   // 4-byte aligned
    return true;
}

int jitter(int base, int amplitude) {
    if (amplitude <= 0) return base;
    // thread_local: no contention across threads, no allocation.
    static thread_local std::mt19937 rng{
        (uint32_t)GetTickCount64() ^ (uint32_t)GetCurrentThreadId()
    };
    std::uniform_int_distribution<int> d(-amplitude, amplitude);
    return base + d(rng);
}

} // namespace stealth
