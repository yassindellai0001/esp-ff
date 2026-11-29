#pragma once
#include <Windows.h>

// Mouse movement injection. Three methods, each with different detection
// surface:
//   - SendInput:    modern, direct. Detected by anti-cheat that watches
//                   raw input stream + input rate.
//   - mouse_event:  legacy. Same detection as SendInput on modern systems.
//   - PostMessage:  sends WM_MOUSEMOVE to the window. Easy to detect if
//                   the target validates mouse message sequences, but
//                   bypasses raw input filtering.
//
// The caller picks. There is no universally "undetected" method in userland.

namespace input_inject {

enum class Method {
    SendInput,
    MouseEvent,
    PostMessage
};

void   setMethod(Method m);
Method method();

// Move the mouse by (dx, dy) relative to current cursor position.
// hwnd is used only for PostMessage; ignored otherwise.
// Returns true if the input was delivered.
bool move(int dx, int dy, HWND hwnd = nullptr);

} // namespace input_inject
