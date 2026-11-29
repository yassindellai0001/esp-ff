#pragma once
#include <atomic>
#include <cstdint>
#include <vector>

#include "memory.h"
#include "sdk.h"

// Aim assist configuration. Exposed to the menu for live tuning.
struct AimConfig {
    bool  enabled       = true;
    int   fovRadiusPx   = 120;    // pixel radius around crosshair
    float smooth        = 6.0f;   // higher = slower, more human
    float maxStepPx     = 8.0f;   // cap per frame
    int   jitterPx      = 2;      // random misalignment
    bool  targetKnocked = false;  // include knocked players as targets
};

// Aimbot. Selects nearest enemy in FOV, moves cursor by smoothed delta.
// Trigger: external (main loop calls setHotkeyState based on ALT key).
class Aimbot {
public:
    explicit Aimbot(const Memory& mem) : mem_(mem) {}

    void setHotkeyState(bool held)  { hot_.store(held, std::memory_order_relaxed); }
    void setConfig(const AimConfig& c) { cfg_ = c; }
    const AimConfig& config() const { return cfg_; }

    // Called once per frame after Esp::update(). Uses entities + view matrix
    // + local team from the ESP. Returns true if the cursor was moved.
    bool tick(const std::vector<PlayerEntity>& entities,
              const Matrix4x4& vm,
              int32_t localTeam,
              int screenW, int screenH,
              HWND targetWindow = nullptr);

private:
    const Memory& mem_;
    std::atomic<bool> hot_{ false };
    AimConfig cfg_{};
};
