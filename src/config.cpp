#include "config.h"
#include <Windows.h>
#include <shlobj.h>
#include <fstream>
#include <sstream>

namespace config {

Config g_cfg{};

namespace {
std::wstring getIniPath() {
    wchar_t appdata[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, appdata))) {
        std::wstring dir = std::wstring(appdata) + L"\\esp_ff";
        CreateDirectoryW(dir.c_str(), nullptr);
        return dir + L"\\config.ini";
    }
    return L"config.ini";
}

std::string wstrToStr(const std::wstring& ws) {
    int size = WideCharToMultiByte(CP_UTF8, 0, ws.data(), (int)ws.size(), nullptr, 0, nullptr, nullptr);
    std::string s(size, 0);
    WideCharToMultiByte(CP_UTF8, 0, ws.data(), (int)ws.size(), &s[0], size, nullptr, nullptr);
    return s;
}

std::wstring strToWstr(const std::string& s) {
    int size = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring ws(size, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &ws[0], size);
    return ws;
}
} // anonymous namespace

bool load(Config& out) {
    std::wstring path = getIniPath();
    std::wifstream file(path);
    if (!file.is_open()) return false;

    std::wstring section;
    std::wstring line;
    while (std::getline(file, line)) {
        size_t start = line.find_first_not_of(L" \t\r\n");
        if (start == std::wstring::npos) continue;
        line = line.substr(start);
        if (line.empty() || line[0] == L'#' || line[0] == L';') continue;

        if (line[0] == L'[') {
            size_t end = line.find(L']');
            if (end != std::wstring::npos)
                section = line.substr(1, end - 1);
            continue;
        }

        size_t eq = line.find(L'=');
        if (eq == std::wstring::npos) continue;

        std::wstring key = line.substr(0, eq);
        std::wstring val = line.substr(eq + 1);

        size_t ks = key.find_first_not_of(L" \t");
        size_t ke = key.find_last_not_of(L" \t");
        if (ks != std::wstring::npos) key = key.substr(ks, ke - ks + 1);
        size_t vs = val.find_first_not_of(L" \t");
        size_t ve = val.find_last_not_of(L" \t");
        if (vs != std::wstring::npos) val = val.substr(vs, ve - vs + 1);

        std::string sKey = wstrToStr(key);
        std::string sVal = wstrToStr(val);

        if (section == L"Aimbot") {
            if (sKey == "enabled")       out.aimbot.enabled       = (sVal == "1" || sVal == "true");
            else if (sKey == "fov")      out.aimbot.fovRadiusPx   = std::stoi(sVal);
            else if (sKey == "smooth")   out.aimbot.smooth        = std::stof(sVal);
            else if (sKey == "maxStep")  out.aimbot.maxStepPx     = std::stof(sVal);
            else if (sKey == "jitter")   out.aimbot.jitterPx      = std::stoi(sVal);
            else if (sKey == "knocked")  out.aimbot.targetKnocked = (sVal == "1" || sVal == "true");
        } else if (section == L"Esp") {
            if (sKey == "enabled")      out.esp.enabled     = (sVal == "1" || sVal == "true");
            else if (sKey == "box")     out.esp.showBox     = (sVal == "1" || sVal == "true");
            else if (sKey == "health")  out.esp.showHealth  = (sVal == "1" || sVal == "true");
            else if (sKey == "name")    out.esp.showName    = (sVal == "1" || sVal == "true");
            else if (sKey == "snapline")out.esp.showSnapline = (sVal == "1" || sVal == "true");
            else if (sKey == "maxDist") out.esp.maxDistance = std::stof(sVal);
        } else if (section == L"Stealth") {
            if (sKey == "etw")          out.stealth.etwPatch       = (sVal == "1" || sVal == "true");
            else if (sKey == "thread")  out.stealth.threadHide     = (sVal == "1" || sVal == "true");
            else if (sKey == "peb")     out.stealth.pebHide        = (sVal == "1" || sVal == "true");
            else if (sKey == "handle")  out.stealth.handleRotation = (sVal == "1" || sVal == "true");
            else if (sKey == "antidebug")out.stealth.antiDebug     = (sVal == "1" || sVal == "true");
            else if (sKey == "timing")  out.stealth.timingCheck    = (sVal == "1" || sVal == "true");
        } else if (section == L"Offsets") {
            if (sKey == "initBaseFallback") out.offsets.initBaseFallback = std::stoull(sVal, nullptr, 16);
        }
    }
    return true;
}

bool save(const Config& cfg) {
    std::wstring path = getIniPath();
    std::wofstream file(path);
    if (!file.is_open()) return false;

    file << L"[Aimbot]\n";
    file << L"enabled=" << (cfg.aimbot.enabled ? L"1" : L"0") << L"\n";
    file << L"fov=" << cfg.aimbot.fovRadiusPx << L"\n";
    file << L"smooth=" << cfg.aimbot.smooth << L"\n";
    file << L"maxStep=" << cfg.aimbot.maxStepPx << L"\n";
    file << L"jitter=" << cfg.aimbot.jitterPx << L"\n";
    file << L"knocked=" << (cfg.aimbot.targetKnocked ? L"1" : L"0") << L"\n\n";

    file << L"[Esp]\n";
    file << L"enabled=" << (cfg.esp.enabled ? L"1" : L"0") << L"\n";
    file << L"box=" << (cfg.esp.showBox ? L"1" : L"0") << L"\n";
    file << L"health=" << (cfg.esp.showHealth ? L"1" : L"0") << L"\n";
    file << L"name=" << (cfg.esp.showName ? L"1" : L"0") << L"\n";
    file << L"snapline=" << (cfg.esp.showSnapline ? L"1" : L"0") << L"\n";
    file << L"maxDist=" << cfg.esp.maxDistance << L"\n\n";

    file << L"[Stealth]\n";
    file << L"etw=" << (cfg.stealth.etwPatch ? L"1" : L"0") << L"\n";
    file << L"thread=" << (cfg.stealth.threadHide ? L"1" : L"0") << L"\n";
    file << L"peb=" << (cfg.stealth.pebHide ? L"1" : L"0") << L"\n";
    file << L"handle=" << (cfg.stealth.handleRotation ? L"1" : L"0") << L"\n";
    file << L"antidebug=" << (cfg.stealth.antiDebug ? L"1" : L"0") << L"\n";
    file << L"timing=" << (cfg.stealth.timingCheck ? L"1" : L"0") << L"\n\n";

    file << L"[Offsets]\n";
    file << L"initBaseFallback=" << std::hex << cfg.offsets.initBaseFallback << L"\n";

    return file.good();
}

} // namespace config
