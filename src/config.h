#pragma once
#include <cstdint>
#include <string>

namespace config {

struct Aimbot {
    bool  enabled       = true;
    int   fovRadiusPx   = 120;
    float smooth        = 6.0f;
    float maxStepPx     = 8.0f;
    int   jitterPx      = 2;
    bool  targetKnocked = false;
};

struct Esp {
    bool enabled         = true;
    bool showBox         = true;
    bool showHealth      = true;
    bool showName        = true;
    bool showDistance    = true;
    bool showSnapline    = true;
    bool showSkeleton    = true;
    float maxDistance    = 500.0f;
};

struct Stealth {
    bool etwPatch        = true;
    bool threadHide      = true;
    bool pebHide         = true;
    bool handleRotation  = true;
    bool antiDebug       = true;
    bool timingCheck     = true;
};

struct Overlay {
    bool showMenu        = true;
    int  menuX           = 12;
    int  menuY           = 12;
    int  menuW           = 260;
    int  menuH           = 220;
};

struct Offsets {
    uintptr_t initBaseFallback = 0xA33ED84;
};

struct Config {
    Aimbot  aimbot;
    Esp     esp;
    Stealth stealth;
    Overlay overlay;
    Offsets offsets;
};

// Global config instance
extern Config g_cfg;

// Load config from %APPDATA%\esp_ff\config.ini
bool load(Config& out);

// Save config to %APPDATA%\esp_ff\config.ini
bool save(const Config& cfg);

} // namespace config
