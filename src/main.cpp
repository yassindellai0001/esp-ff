#include <Windows.h>
#include <imgui.h>
#include <thread>
#include <chrono>
#include <iostream>
#include <string>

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
#include "logger.h"
#include "config.h"

namespace {

constexpr const wchar_t* EMULATOR_CLASS = L"BlueStacksApp";

volatile bool g_running = true;

int g_consecutiveFailures = 0;
constexpr int MAX_CONSECUTIVE_FAILURES = 10;

// C2712 Fix: عزل دالة الـ SEH (خاصة بحماية الكود من الـ Crashes)
// هادي الدالة ما فيها حتى كائن C++ باش MSVC يقبل الـ __try
static bool SafeEspUpdate(Esp* esp) {
    __try {
        esp->update();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

DWORD WINAPI workerThread(LPVOID) {
    logger::init(logger::Level::Info);
    LOG_INFO("=== ESP starting ===");

    if (!config::load(config::g_cfg)) {
        LOG_WARN("No config file found, using defaults");
    }
    LOG_INFO("Config loaded");

    if (config::g_cfg.stealth.antiDebug) {
        if (stealth::isDebuggerPresent()) {
            LOG_ERROR("Debugger detected! Exiting for safety.");
            MessageBoxW(nullptr, L"Debugger detected. Exiting.", L"ESP", MB_ICONWARNING);
            return 1;
        }
        if (stealth::isAnalysisEnvironment()) {
            LOG_ERROR("Analysis environment detected! Exiting for safety.");
            MessageBoxW(nullptr, L"Analysis environment detected. Exiting.", L"ESP", MB_ICONWARNING);
            return 1;
        }
        if (stealth::checkTimingAntiDebug()) {
            LOG_WARN("Timing anomaly detected — possible debugger single-step.");
        }
    }

    if (config::g_cfg.stealth.pebHide) {
        if (stealth::hideModuleFromPEB()) {
            LOG_INFO("Module hidden from PEB.");
        } else {
            LOG_WARN("Failed to hide module from PEB.");
        }
    }

    if (!syscall::init()) {
        LOG_ERROR("syscall init failed");
        MessageBoxW(nullptr, L"syscall init failed", L"ESP", MB_ICONERROR);
        return 1;
    }
    LOG_INFO("Syscalls initialized");
    api::init();

    if (config::g_cfg.stealth.threadHide) {
        kstealth::hideCurrentThread();
        LOG_INFO("Thread hidden from debugger.");
    }

    uint8_t etwOrig[3] = {};
    if (config::g_cfg.stealth.etwPatch) {
        if (kstealth::patchEtw(etwOrig)) {
            LOG_INFO("ETW patched.");
        } else {
            LOG_WARN("ETW patch failed.");
        }
    }

    stealth::installExceptionHandler();
    LOG_INFO("Exception handler installed.");

    Memory mem;
    if (!mem.attach(XSW(offsets::PROCESS_NAME))) {
        LOG_ERROR("Process not found: HD-Player.exe");
        MessageBoxW(nullptr,
                    L"Game process not found. Start Free Fire in emulator first.",
                    L"ESP", MB_ICONERROR);
        kstealth::restoreEtw(etwOrig);
        stealth::uninstallExceptionHandler();
        return 1;
    }
    LOG_INFO("Attached to game process (PID=" + std::to_string(mem.pid()) + ")");

    Overlay overlay;
    if (!overlay.init(EMULATOR_CLASS)) {
        LOG_ERROR("Overlay init failed");
        MessageBoxW(nullptr,
                    L"Overlay init failed. Emulator window not found.",
                    L"ESP", MB_ICONERROR);
        mem.detach();
        kstealth::restoreEtw(etwOrig);
        stealth::uninstallExceptionHandler();
        return 1;
    }
    LOG_INFO("Overlay created.");

    Esp esp(mem);
    if (!esp.init()) {
        LOG_ERROR("Offset resolution failed");
        MessageBoxW(nullptr,
                    L"Offset resolution failed. Check DebugView for details.",
                    L"ESP", MB_ICONERROR);
        overlay.shutdown();
        mem.detach();
        kstealth::restoreEtw(etwOrig);
        stealth::uninstallExceptionHandler();
        return 1;
    }
    LOG_INFO("ESP initialized. Offsets resolved.");

    Aimbot    aim(mem);
    AimConfig aimCfg;
    aimCfg.enabled       = config::g_cfg.aimbot.enabled;
    aimCfg.fovRadiusPx   = config::g_cfg.aimbot.fovRadiusPx;
    aimCfg.smooth        = config::g_cfg.aimbot.smooth;
    aimCfg.maxStepPx     = config::g_cfg.aimbot.maxStepPx;
    aimCfg.jitterPx      = config::g_cfg.aimbot.jitterPx;
    aimCfg.targetKnocked = config::g_cfg.aimbot.targetKnocked;
    input_inject::setMethod(input_inject::Method::SendInput);

    while (g_running && !(GetAsyncKeyState(VK_END) & 0x8000)) {
        overlay.beginFrame();

        // C2712 Fix: استدعاء الدالة المعزولة
        bool updateOk = SafeEspUpdate(&esp);
        if (!updateOk) {
            LOG_WARN("Exception during esp.update() — offset may be stale.");
        }

        if (updateOk) {
            g_consecutiveFailures = 0;

            if (esp.entities().empty() && esp.localPlayer() != 0) {
                LOG_WARN("Entity list empty — attempting re-resolve.");
                if (!esp.init()) {
                    LOG_ERROR("Re-resolve failed.");
                }
            }

            if (config::g_cfg.aimbot.enabled) {
                aim.setHotkeyState((GetAsyncKeyState(VK_MENU) & 0x8000) != 0);
                aim.setConfig(aimCfg);
                aim.tick(esp.entities(), esp.viewMatrix(), esp.localTeam(),
                         overlay.width(), overlay.height(),
                         overlay.hwnd());
            }

            if (config::g_cfg.esp.enabled) {
                esp.render(overlay.width(), overlay.height());
            }
        } else {
            g_consecutiveFailures++;
            LOG_WARN("Update failed (" + std::to_string(g_consecutiveFailures) + "/" + std::to_string(MAX_CONSECUTIVE_FAILURES) + ")");

            if (g_consecutiveFailures >= MAX_CONSECUTIVE_FAILURES) {
                LOG_ERROR("Too many consecutive failures — attempting re-resolve.");
                g_consecutiveFailures = 0;
                if (!esp.init()) {
                    LOG_ERROR("Re-resolve failed — will retry next frame.");
                }
            }
        }

        ImGui::SetNextWindowPos(ImVec2(12, 12), ImGuiCond_Once);
        ImGui::SetNextWindowSize(ImVec2(280, 260), ImGuiCond_Once);
        if (ImGui::Begin("config", nullptr,
                         ImGuiWindowFlags_NoResize
                         | ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("entities: %zu", esp.entities().size());
            ImGui::Text("failures: %d/%d", g_consecutiveFailures, MAX_CONSECUTIVE_FAILURES);
            ImGui::Separator();

            ImGui::Checkbox("ESP", &config::g_cfg.esp.enabled);
            ImGui::SameLine();
            ImGui::Checkbox("Aimbot", &aimCfg.enabled);

            ImGui::SliderInt("FOV", &aimCfg.fovRadiusPx, 30, 400);
            ImGui::SliderFloat("Smooth", &aimCfg.smooth, 1.f, 20.f);
            ImGui::SliderFloat("Max Step", &aimCfg.maxStepPx, 1.f, 30.f);
            ImGui::SliderInt("Jitter", &aimCfg.jitterPx, 0, 8);
            ImGui::Checkbox("Target Knocked", &aimCfg.targetKnocked);

            ImGui::Separator();
            ImGui::Checkbox("ETW Patch", &config::g_cfg.stealth.etwPatch);
            ImGui::Checkbox("Thread Hide", &config::g_cfg.stealth.threadHide);
            ImGui::Checkbox("PEB Hide", &config::g_cfg.stealth.pebHide);

            ImGui::Separator();
            ImGui::TextDisabled("END = exit | Config saved to APPDATA");

            aim.setConfig(aimCfg);

            config::g_cfg.aimbot.enabled       = aimCfg.enabled;
            config::g_cfg.aimbot.fovRadiusPx   = aimCfg.fovRadiusPx;
            config::g_cfg.aimbot.smooth        = aimCfg.smooth;
            config::g_cfg.aimbot.maxStepPx     = aimCfg.maxStepPx;
            config::g_cfg.aimbot.jitterPx      = aimCfg.jitterPx;
            config::g_cfg.aimbot.targetKnocked = aimCfg.targetKnocked;
        }
        ImGui::End();

        overlay.endFrame();

        stealth::sleepJitter(2, 1);
    }

    config::save(config::g_cfg);
    LOG_INFO("Config saved.");

    overlay.shutdown();
    mem.detach();
    kstealth::restoreEtw(etwOrig);
    stealth::uninstallExceptionHandler();
    LOG_INFO("=== ESP stopped ===");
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
