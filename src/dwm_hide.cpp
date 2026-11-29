#include "dwm_hide.h"
#include "stealth.h"
#include <dwmapi.h>

#pragma comment(lib, "dwmapi.lib")

namespace dwmhide {

bool excludeFromCapture(HWND hwnd) {
    if (!hwnd) return false;

    // WDA_EXCLUDEFROMCAPTURE = 0x11 (Win10 2004+).
    // The window remains visible on-screen but is excluded from all
    // capture APIs (BitBlt, PrintWindow, DXGI Desktop Duplication, etc.).
    if (SetWindowDisplayAffinity(hwnd, 0x11)) return true;

    // WDA_MONITOR = 0x01 (older builds). Window is blacked out in captures.
    return SetWindowDisplayAffinity(hwnd, 0x01) != 0;
}

std::wstring hardenWindow(HWND hwnd) {
    if (!hwnd) return {};

    SetWindowTextW(hwnd, L"");

    // Generate a new random class name. Note: SetClassLongPtr on the ATOM
    // doesn't actually rename a class after creation — classes are registered
    // once. This is informational: the caller should use this name when
    // creating the window class in the first place (Overlay::init does).
    return stealth::randomClass();
}

bool apply(HWND hwnd, std::wstring& outClassName) {
    if (!hwnd) return false;
    outClassName = hardenWindow(hwnd);
    return excludeFromCapture(hwnd);
}

} // namespace dwmhide
