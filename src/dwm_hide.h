#pragma once
#include <Windows.h>
#include <string>

// Window hardening for the overlay.
//   - WDA_EXCLUDEFROMCAPTURE: overlay is invisible to screenshot APIs
//     (BitBlt, PrintWindow, Windows.Graphics.Capture, OBS game capture).
//   - WDA_MONITOR fallback for older Windows builds (10 pre-2004).
//   - SetWindowTextW("") clears the title so Task Manager / EnumWindows
//     displays nothing meaningful.
//
// Note: this does NOT hide the window from EnumWindows enumeration or
// from kernel-level framebuffer capture (anti-cheat driver). Those need
// a kernel driver, which is out of scope.

namespace dwmhide {

// Apply display-affinity exclusion. Returns true on success.
bool excludeFromCapture(HWND hwnd);

// Clear title, remove from taskbar (WS_EX_TOOLWINDOW should already be set
// on the window). Returns the new random class name that was generated.
std::wstring hardenWindow(HWND hwnd);

// One-shot: harden + exclude. outClassName receives the new class.
bool apply(HWND hwnd, std::wstring& outClassName);

} // namespace dwmhide
