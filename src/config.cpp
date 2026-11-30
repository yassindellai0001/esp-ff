#include "config.h"
#include <Windows.h>
#include <shlobj.h>
#include <fstream>
#include <sstream>
#include <iostream>

namespace config {

Config g_cfg{};

namespace {
std::wstring getConfigPath() {
    wchar_t appdata[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, appdata))) {
        const std::wstring dir = std::wstring(appdata) + L"\\esp_ff";
        CreateDirectoryW(dir.c_str(), nullptr);
        return dir + L"\\config.ini";
    }
    return L"config.ini";
}

std::string trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

bool toBool(const std::string& s) {
    std::string t = trim(s);
    return t == "1" || t == "true" || t == "True" || t == "TRUE" || t == "yes";
}

int toInt(const std::string& s) {
    try { return std::stoi(trim(s)); } catch (...) { return 0; }
}

float toFloat(const std::string& s) {
    try { return std::stof(trim(s)); } catch (...) { return 0.f; }
}
} // namespace

bool load(Config& out) {
    std::ifstream f(getConfigPath());
    if (!f.is_open()) return false;

    std::string section;
    std::string line;
    while (std::getline(f, line)) {
        line = trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;

        if (line[0] == '[' && line.back() == ']') {
            section = line.substr(1, line.size() - 2);
            continue;
        }

        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;

        std::string key = trim(line.substr(0, eq));
        std::string val = trim(line.substr(eq + 1));

        if (section == "Aimbot") {
            if (key == "enabled") out.aimbot.enabled = toBool(val);
            else if (key == "fovRadiusPx") out.aimbot.fovRadiusPx = toInt(val);
            else if (key == "smooth") out.aimbot.smooth = toFloat(val);
            else if (key == "maxStepPx") out.aimbot.maxStepPx = toFloat(val);
            else if (key == "jitterPx") out.aimbot.jitterPx = toInt(val);
            else if (key == "targetKnocked") out.aimbot.targetKnocked = toBool(val);
        } else if (section == "Esp") {
            if (key == "enabled") out.esp.enabled = toBool(val);
            else if (key == "showBox") out.esp.showBox = toBool(val);
            else if (key == "showHealth") out.esp.showHealth = toBool(val);
            else if (key == "showName") out.esp.showName = toBool(val);
            else if (key == "showDistance") out.esp.showDistance = toBool(val);
            else if (key == "showSnapline") out.esp.showSnapline = toBool(val);
            else if (key == "showSkeleton") out.esp.showSkeleton = toBool(val);
            else if (key == "maxDistance") out.esp.maxDistance = toFloat(val);
        } else if (section == "Stealth") {
            if (key == "etwPatch") out.stealth.etwPatch = toBool(val);
            else if (key == "threadHide") out.stealth.threadHide = toBool(val);
            else if (key == "pebHide") out.stealth.pebHide = toBool(val);
            else if (key == "handleRotation") out.stealth.handleRotation = toBool(val);
            else if (key == "antiDebug") out.stealth.antiDebug = toBool(val);
            else if (key == "timingCheck") out.stealth.timingCheck = toBool(val);
        } else if (section == "Overlay") {
            if (key == "showMenu") out.overlay.showMenu = toBool(val);
            else if (key == "menuX") out.overlay.menuX = toInt(val);
            else if (key == "menuY") out.overlay.menuY = toInt(val);
            else if (key == "menuW") out.overlay.menuW = toInt(val);
            else if (key == "menuH") out.overlay.menuH = toInt(val);
        } else if (section == "Offsets") {
            if (key == "initBaseFallback") {
                try { out.offsets.initBaseFallback = std::stoull(val, nullptr, 16); } catch (...) {}
            }
        }
    }
    return true;
}

bool save(const Config& cfg) {
    std::ofstream f(getConfigPath(), std::ios::trunc);
    if (!f.is_open()) return false;

    f << "; ESP Free Fire Configuration\n\n";

    f << "[Aimbot]\n";
    f << "enabled=" << (cfg.aimbot.enabled ? "1" : "0") << "\n";
    f << "fovRadiusPx=" << cfg.aimbot.fovRadiusPx << "\n";
    f << "smooth=" << cfg.aimbot.smooth << "\n";
    f << "maxStepPx=" << cfg.aimbot.maxStepPx << "\n";
    f << "jitterPx=" << cfg.aimbot.jitterPx << "\n";
    f << "targetKnocked=" << (cfg.aimbot.targetKnocked ? "1" : "0") << "\n\n";

    f << "[Esp]\n";
    f << "enabled=" << (cfg.esp.enabled ? "1" : "0") << "\n";
    f << "showBox=" << (cfg.esp.showBox ? "1" : "0") << "\n";
    f << "showHealth=" << (cfg.esp.showHealth ? "1" : "0") << "\n";
    f << "showName=" << (cfg.esp.showName ? "1" : "0") << "\n";
    f << "showDistance=" << (cfg.esp.showDistance ? "1" : "0") << "\n";
    f << "showSnapline=" << (cfg.esp.showSnapline ? "1" : "0") << "\n";
    f << "showSkeleton=" << (cfg.esp.showSkeleton ? "1" : "0") << "\n";
    f << "maxDistance=" << cfg.esp.maxDistance << "\n\n";

    f << "[Stealth]\n";
    f << "etwPatch=" << (cfg.stealth.etwPatch ? "1" : "0") << "\n";
    f << "threadHide=" << (cfg.stealth.threadHide ? "1" : "0") << "\n";
    f << "pebHide=" << (cfg.stealth.pebHide ? "1" : "0") << "\n";
    f << "handleRotation=" << (cfg.stealth.handleRotation ? "1" : "0") << "\n";
    f << "antiDebug=" << (cfg.stealth.antiDebug ? "1" : "0") << "\n";
    f << "timingCheck=" << (cfg.stealth.timingCheck ? "1" : "0") << "\n\n";

    f << "[Overlay]\n";
    f << "showMenu=" << (cfg.overlay.showMenu ? "1" : "0") << "\n";
    f << "menuX=" << cfg.overlay.menuX << "\n";
    f << "menuY=" << cfg.overlay.menuY << "\n";
    f << "menuW=" << cfg.overlay.menuW << "\n";
    f << "menuH=" << cfg.overlay.menuH << "\n\n";

    f << "[Offsets]\n";
    f << "initBaseFallback=" << std::hex << cfg.offsets.initBaseFallback << "\n";

    return f.good();
}

} // namespace config
