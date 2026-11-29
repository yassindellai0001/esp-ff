#include "input_inject.h"
#include "apiresolver.h"
#include <atomic>

namespace input_inject {

namespace {
std::atomic<Method> g_method{ Method::SendInput };
}

void setMethod(Method m) {
    g_method.store(m, std::memory_order_relaxed);
}

Method method() {
    return g_method.load(std::memory_order_relaxed);
}

bool move(int dx, int dy, HWND hwnd) {
    switch (g_method.load(std::memory_order_relaxed)) {
    case Method::SendInput: {
        INPUT in{};
        in.type       = INPUT_MOUSE;
        in.mi.dx      = dx;
        in.mi.dy      = dy;
        in.mi.dwFlags = MOUSEEVENTF_MOVE;
        // dx/dy are relative; MOUSEEVENTF_MOVE without ABSOLUTE = relative delta.
        return api::SendInput && api::SendInput(1, &in, sizeof(INPUT)) == 1;
    }
    case Method::MouseEvent: {
        mouse_event(MOUSEEVENTF_MOVE, dx, dy, 0, 0);
        return true;
    }
    case Method::PostMessage: {
        if (!hwnd) return false;
        // Pack as absolute client coords. The caller may want to use
        // GetCursorPos + ScreenToClient for actual delta semantics —
        // this is a stub that delivers some WM_MOUSEMOVE; a full
        // implementation would track last pos.
        POINT pt{ dx, dy };
        LPARAM lp = MAKELPARAM(pt.x, pt.y);
        return PostMessageW(hwnd, WM_MOUSEMOVE, 0, lp) != 0;
    }
    }
    return false;
}

} // namespace input_inject
