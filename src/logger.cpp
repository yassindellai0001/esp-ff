#include "logger.h"
#include <Windows.h>
#include <shlobj.h>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace logger {

namespace {
std::ofstream g_logFile;
std::mutex    g_logMutex;
Level         g_minLevel = Level::Info;

std::string levelToString(Level l) {
    switch (l) {
        case Level::Info:  return "[INFO]";
        case Level::Warn:  return "[WARN]";
        case Level::Error: return "[ERROR]";
        case Level::Debug: return "[DEBUG]";
    }
    return "[UNKNOWN]";
}

std::string timestamp() {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;

    std::ostringstream oss;
    oss << std::put_time(std::localtime(&time), "%H:%M:%S");
    oss << "." << std::setfill('0') << std::setw(3) << ms.count();
    return oss.str();
}

std::wstring getLogPath() {
    wchar_t appdata[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, appdata))) {
        std::wstring dir = std::wstring(appdata) + L"\\esp_ff";
        CreateDirectoryW(dir.c_str(), nullptr);
        return dir + L"\\esp.log";
    }
    return L"esp.log";
}
} // anonymous namespace

bool init(Level minLevel) {
    g_minLevel = minLevel;
    g_logFile.open(getLogPath(), std::ios::app);
    return g_logFile.is_open();
}

void log(Level level, const std::string& message) {
    if (static_cast<int>(level) < static_cast<int>(g_minLevel))
        return;

    std::lock_guard<std::mutex> lock(g_logMutex);

    std::string line = "[" + timestamp() + "] " + levelToString(level) + " " + message + "\n";

    if (g_logFile.is_open()) {
        g_logFile << line;
        g_logFile.flush();
    }

    std::wstring wline(line.begin(), line.end());
    OutputDebugStringW(wline.c_str());
}

} // namespace logger
