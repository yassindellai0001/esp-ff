#include "overlay.h"
#include "stealth.h"
#include "dwm_hide.h"

#include <dwmapi.h>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>

#pragma comment(lib, "dwmapi.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
    HWND, UINT, WPARAM, LPARAM);

LRESULT CALLBACK Overlay::wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp)) return true;
    if (msg == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void Overlay::findTargetRect(RECT& out) const {
    HWND t = target_;
    if (!t || !IsWindow(t)) {
        t = FindWindowW(targetClass_.empty() ? nullptr : targetClass_.c_str(), nullptr);
        if (!t) t = GetForegroundWindow();
    }

    GetClientRect(t, &out);
    POINT tl{ out.left, out.top };
    ClientToScreen(t, &tl);
    out.left   = tl.x;
    out.top    = tl.y;
    out.right  = tl.x + (out.right - out.left);
    out.bottom = tl.y + (out.bottom - out.top);
}

bool Overlay::init(const std::wstring& targetWindowClass) {
    targetClass_ = targetWindowClass;
    target_ = FindWindowW(targetClass_.empty() ? nullptr : targetClass_.c_str(), nullptr);
    if (!target_) target_ = GetForegroundWindow();
    if (!target_) return false;

    RECT r{};
    findTargetRect(r);
    width_  = r.right - r.left;
    height_ = r.bottom - r.top;
    if (width_ <= 0 || height_ <= 0) return false;

    // Register window class with a random name — no FindWindow signature.
    const std::wstring clsName = stealth::randomClass();

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = wndProc;
    wc.hInstance     = GetModuleHandleW(nullptr);
    wc.hCursor       = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
    wc.lpszClassName = clsName.c_str();
    if (!RegisterClassExW(&wc)) return false;

    hwnd_ = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED
        | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        wc.lpszClassName, L"", WS_POPUP,
        r.left, r.top, width_, height_,
        nullptr, nullptr, wc.hInstance, nullptr);
    if (!hwnd_) return false;

    // Per-pixel alpha via DWM.
    SetLayeredWindowAttributes(hwnd_, 0, 255, LWA_ALPHA);
    MARGINS margins = { -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(hwnd_, &margins);

    ShowWindow(hwnd_, SW_SHOW);

    // Harden: exclude from capture, clear title.
    std::wstring ignoredClass;
    dwmhide::apply(hwnd_, ignoredClass);

    // D3D11 swap chain.
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount                        = 2;
    sd.BufferDesc.Width                   = width_;
    sd.BufferDesc.Height                  = height_;
    sd.BufferDesc.Format                  = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator   = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags                              = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage                        = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow                       = hwnd_;
    sd.SampleDesc.Count                   = 1;
    sd.Windowed                           = TRUE;
    sd.SwapEffect                         = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL fl{};
    const D3D_FEATURE_LEVEL levels[] = {
        D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0
    };
    if (FAILED(D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
            levels, 2, D3D11_SDK_VERSION, &sd,
            &swap_, &device_, &fl, &context_))) {
        return false;
    }

    ID3D11Texture2D* back = nullptr;
    swap_->GetBuffer(0, IID_PPV_ARGS(&back));
    if (back) {
        device_->CreateRenderTargetView(back, nullptr, &rtv_);
        back->Release();
    }

    // ImGui.
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;   // don't write imgui.ini
    ImGui::StyleColorsDark();

    ImGui_ImplWin32_Init(hwnd_);
    ImGui_ImplDX11_Init(device_, context_);
    return true;
}

void Overlay::shutdown() {
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    if (rtv_)    { rtv_->Release();    rtv_    = nullptr; }
    if (swap_)   { swap_->Release();   swap_   = nullptr; }
    if (context_){ context_->Release();context_= nullptr; }
    if (device_) { device_->Release(); device_ = nullptr; }
    if (hwnd_)   { DestroyWindow(hwnd_); hwnd_ = nullptr; }
}

void Overlay::beginFrame() {
    MSG msg{};
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    // Sync with target window (with 1px jitter to break perfect attach).
    RECT r{};
    findTargetRect(r);
    const int jx = stealth::jitter(0, 1);
    const int jy = stealth::jitter(0, 1);
    SetWindowPos(hwnd_, HWND_TOPMOST,
                 r.left + jx, r.top + jy,
                 r.right - r.left, r.bottom - r.top,
                 SWP_NOACTIVATE);

    width_  = r.right - r.left;
    height_ = r.bottom - r.top;

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
}

void Overlay::endFrame() {
    ImGui::Render();

    const float clear[4] = { 0.f, 0.f, 0.f, 0.f };
    context_->OMSetRenderTargets(1, &rtv_, nullptr);
    context_->ClearRenderTargetView(rtv_, clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    swap_->Present(0, 0);
}
