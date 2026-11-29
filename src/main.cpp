#include <Windows.h>
#include <imgui.h>
#include <thread>
#include <chrono>

#include "offsets.h"
#include "obfuscate.h"
#include "apiresolver.h"
#include "syscalls.h"
#include "kernel_stealth.h"
#include "memory.h"
#include "esp.h"
#include "aimbot.h"
#include "overlay.h"
#include "input_inject.h"
#include "stealth.h"
#include "dwm_hide.h"

namespace {

// Emulator window class — change if using a different emulator:
//   BlueStacks 5: "BlueStacksApp"
//   LDPlayer 9:   "LDPlayerMainFrame"
//   MEmu:         "Qt5156QWindowIcon"
constexpr const wchar_t* EMULATOR_CLASS = L"BlueStacksApp";

volatile bool g_running = true;

DWORD WINAPI workerThread(LPVOID) {
    // 1. Resolve syscalls before anything else uses kernel paths.
    if (!syscall::init()) {
        OutputDebugStringA("[ESP] syscall init failed\n");
        MessageBoxW(nullptr,
                    L"syscall init failed",
                    L"ESP", MB_ICONERROR);
        return 1;
    }
    api::init();

    // 2. Stealth: hide thread from debugger, patch ETW.
    kstealth::hideCurrentThread();
    uint8_t etwOrig[3] = {};
    kstealth::patchEtw(etwOrig);

    // 3. Attach to game process.
    Memory mem;
    if (!mem.attach(XSW(offsets::PROCESS_NAME))) {
        OutputDebugStringA("[ESP] process not found\n");
        MessageBoxW(nullptr,
                    L"Game process not found. Start Free Fire in emulator first.",
                    L"ESP", MB_ICONERROR);
        kstealth::restoreEtw(etwOrig);
        return 1;
    }

    // 4. Create overlay window.
    Overlay overlay;
    if (!overlay.init(EMULATOR_CLASS)) {
        OutputDebugStringA("[ESP] overlay init failed\n");
        MessageBoxW(nullptr,
                    L"Overlay init failed. Emulator window not found.",
                    L"ESP", MB_ICONERROR);
        mem.detach();
        kstealth::restoreEtw(etwOrig);
        return 1;
    }

    // 5. Resolve offsets and build ESP.
    Esp esp(mem);
    if (!esp.init()) {
        OutputDebugStringA("[ESP] offset resolution failed\n");
        MessageBoxW(nullptr,
                    L"Offset resolution failed. Check DebugView for details.",
                    L"ESP", MB_ICONERROR);
        overlay.shutdown();
        mem.detach();
        kstealth::restoreEtw(etwOrig);
        return 1;
    }

    // 6. Aimbot + live config.
    Aimbot    aim(mem);
    AimConfig aimCfg{};
    input_inject::setMethod(input_inject::Method::SendInput);

    // 7. Main loop.
    while (g_running && !(GetAsyncKeyState(VK_END) & 0x8000)) {
        overlay.beginFrame();

        // Refresh game state.
        esp.update();

        // ALT held → aim at nearest enemy in FOV.
        aim.setHotkeyState((GetAsyncKeyState(VK_MENU) & 0x8000) != 0);
        aim.tick(esp.entities(), esp.viewMatrix(), esp.localTeam(),
                 overlay.width(), overlay.height(),
                 overlay.hwnd());

        // Draw ESP.
        esp.render(overlay.width(), overlay.height());

        // Small tuning menu.
        ImGui::SetNextWindowPos(ImVec2(12, 12), ImGuiCond_Once);
        ImGui::SetNextWindowSize(ImVec2(260, 220), ImGuiCond_Once);
        if (ImGui::Begin("config", nullptr,
                         ImGuiWindowFlags_NoResize
                         | ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("entities: %zu", esp.entities().size());
            ImGui::Separator();

            ImGui::Checkbox("aim", &aimCfg.enabled);
            ImGui::SliderInt("fov (px)", &aimCfg.fovRadiusPx, 30, 400);
            ImGui::SliderFloat("smooth", &aimCfg.smooth, 1.f, 20.f);
            ImGui::SliderFloat("max step", &aimCfg.maxStepPx, 1.f, 30.f);
            ImGui::SliderInt("jitter", &aimCfg.jitterPx, 0, 8);
            ImGui::Checkbox("target knocked", &aimCfg.targetKnocked);

            ImGui::Separator();
            int m = static_cast<int>(input_inject::method());
            if (ImGui::Combo("input method", &m,
                             "SendInput\0MouseEvent\0PostMessage\0")) {
                input_inject::setMethod(static_cast<input_inject::Method>(m));
            }

            ImGui::Separator();
            ImGui::TextDisabled("END = exit");

            aim.setConfig(aimCfg);
        }
        ImGui::End();

        overlay.endFrame();

        // Frame pacing with 1ms jitter around 2ms base.
        const int sleepMs = stealth::jitter(2, 1);
        std::this_thread::sleep_for(std::chrono::milliseconds(sleepMs));
    }

    // 8. Cleanup.
    overlay.shutdown();
    mem.detach();
    kstealth::restoreEtw(etwOrig);
    return 0;
}

} // anon

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    HANDLE t = CreateThread(nullptr, 0, workerThread, nullptr, 0, nullptr);
    if (!t) return 1;
    WaitForSingleObject(t, INFINITE);
    CloseHandle(t);
    return 0;
}
