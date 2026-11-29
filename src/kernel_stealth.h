#pragma once
#include <Windows.h>
#include <cstdint>

// Userland stealth primitives that operate at the kernel boundary:
//   - ETW provider patch (kills EtwEventWrite for our process)
//   - Thread hiding (NtSetInformationThread with ThreadHideFromDebugger)
//   - Handle stealing (duplicate from a source process that already has one)
//
// All operate without a kernel driver. They defeat userland telemetry and
// debugger attach, but NOT kernel ETW providers or kernel debuggers — those
// require a signed .sys, which is out of scope.

namespace kstealth {

// Patch EtwEventWrite to xor eax,eax; ret. Saves original 3 bytes for
// restore. Returns false if ntdll or the export is missing.
bool patchEtw(uint8_t orig[3]);

// Restore EtwEventWrite from saved bytes.
void restoreEtw(const uint8_t orig[3]);

// Hide the current thread from userland debuggers via NtSetInformationThread
// (ThreadHideFromDebugger = 0x11). Uses direct syscall stub if available,
// falls back to Win32 NtSetInformationThread.
bool hideCurrentThread();

// Hide an arbitrary thread handle.
bool hideThread(HANDLE thread);

// Try to acquire a PROCESS_VM_READ handle to targetPid by duplicating from
// another process in our session that already holds one. This bypasses the
// NtOpenProcess ETW event — no new open, just a duplicate.
//
// Returns nullptr if no source process found (falls through to NtOpenProcess).
HANDLE stealProcessHandle(DWORD targetPid, ACCESS_MASK mask);

// Combine: patch ETW + hide current thread. Called once at startup.
bool applyAll(HANDLE workerThread);

} // namespace kstealth
