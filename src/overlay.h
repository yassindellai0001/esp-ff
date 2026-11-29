#pragma once
#include <Windows.h>
#include <d3d11.h>
#include <string>

// Transparent overlay window that sits on top of the emulator.
//
//   - WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW
//     → visible, click-through, no taskbar entry, always-on-top
//   - DWM composition (DwmExtendFrameIntoClientArea) → true per-pixel alpha
//   - Random window class → no FindWindow/EnumWindows signature
//   - SetWindowDisplayAffinity → invisible to screenshot APIs
//   - Per-frame position sync → follows the emulator window
//   - Small jitter on position → breaks "perfect attach" signature
class Overlay {
public:
    Overlay() = default;
    Overlay(const Overlay&) = delete;
    Overlay& operator=(const Overlay&) = delete;
    ~Overlay() { shutdown(); }

    // Create window + D3D11 device + ImGui context. Returns false on failure.
    // targetWindowClass: e.g. L"BlueStacksApp". If empty, use foreground window.
    bool init(const std::wstring& targetWindowClass);

    // Tear down in reverse order. Safe to call multiple times.
    void shutdown();

    // Pump Win32 messages, begin ImGui frame, sync position with target.
    void beginFrame();

    // Render ImGui draw data, present swap chain.
    void endFrame();

    HWND   hwnd()   const { return hwnd_; }
    int    width()  const { return width_; }
    int    height() const { return height_; }
    ID3D11Device*        device()  const { return device_; }
    ID3D11DeviceContext* context() const { return context_; }

private:
    static LRESULT CALLBACK wndProc(HWND, UINT, WPARAM, LPARAM);
    void findTargetRect(RECT& out) const;

    HWND                  hwnd_     = nullptr;
    HWND                  target_   = nullptr;
    int                   width_    = 0;
    int                   height_   = 0;

    ID3D11Device*         device_   = nullptr;
    ID3D11DeviceContext*  context_  = nullptr;
    IDXGISwapChain*       swap_     = nullptr;
    ID3D11RenderTargetView* rtv_    = nullptr;

    std::wstring          targetClass_;
};
