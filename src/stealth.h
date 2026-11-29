#pragma once
#include <Windows.h>
#include <string>
#include <cstdint>

// Small stealth primitives used across the project.
// Nothing here is game-specific — all pure Win32 / math utilities.

namespace stealth {

// Random window class name (14 chars: 'C' + 13 alnum).
// Prevents FindWindowW(L"FF_ESP_OVERLAY") and EnumWindows signatures
// from matching a known ESP tool.
std::wstring randomClass();

// Periodic handle rotator. Closes + reopens the game handle every
// ROTATE_MS. Breaks long-lived handle correlation: an anti-cheat
// snapshotting the handle table twice 60s apart sees two different
// handles, not one persistent one.
class HandleRotator {
public:
    void   init(DWORD pid, DWORD mask);
    HANDLE get();              // rotates if elapsed
    void   shutdown();
    HANDLE current() const { return cur_; }

private:
    DWORD     pid_        = 0;
    DWORD     mask_       = 0;
    HANDLE    cur_        = nullptr;
    ULONGLONG lastRotate_ = 0;
    static constexpr ULONGLONG ROTATE_MS = 30000;
};

// Plausibility check for a pointer read from game memory. Rejects:
//   - null / low (< 64KB)
//   - kernel-space (>= 0x7FFFFFFFFFFF)
//   - misaligned (not 4-byte aligned)
// Returns true if the pointer could be valid userland memory.
bool plausiblePtr(uintptr_t p);

// Random int in [base - amplitude, base + amplitude].
// Used to desynchronize render cadence and aim movement from a
// perfect clock — robotic input is a known detection signal.
int jitter(int base, int amplitude);

} // namespace stealth
