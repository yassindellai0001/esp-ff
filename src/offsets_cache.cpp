#include "offsets_cache.h"
#include <Windows.h>
#include <fstream>
#include <shlobj.h>

#pragma comment(lib, "shell32.lib")

std::wstring CacheStore::defaultPath() {
    wchar_t appdata[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, appdata))) {
        const std::wstring dir = std::wstring(appdata) + L"\\esp_ff";
        CreateDirectoryW(dir.c_str(), nullptr);
        return dir + L"\\cache.bin";
    }
    return L"cache.bin";  // fallback: current working directory
}

bool CacheStore::load(const std::wstring& path, OffsetCache& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;

    f.read(reinterpret_cast<char*>(&out), sizeof(out));
    if (!f.good()) return false;

    if (out.magic != 0x45535043) return false;   // "ESPC"
    if (out.formatVersion != 1) return false;
    return true;
}

bool CacheStore::save(const std::wstring& path, const OffsetCache& in) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return false;

    f.write(reinterpret_cast<const char*>(&in), sizeof(in));
    return f.good();
}
