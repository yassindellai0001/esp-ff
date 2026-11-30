#pragma once
#include <Windows.h>
#include <string>
#include <cstdint>

namespace stealth {

std::wstring randomClass();

class HandleRotator {
public:
    void   init(DWORD pid, DWORD mask);
    HANDLE get();
    void   shutdown();
    HANDLE current() const { return cur_; }

private:
    DWORD     pid_        = 0;
    DWORD     mask_       = 0;
    HANDLE    cur_        = nullptr;
    ULONGLONG lastRotate_ = 0;
    static constexpr ULONGLONG ROTATE_MS = 30000;
};

bool plausiblePtr(uintptr_t p);
int jitter(int base, int amplitude);
void sleepJitter(int baseMs, int amplitudeMs);

bool isDebuggerPresent();
bool isAnalysisEnvironment();
bool checkTimingAntiDebug();
bool hideModuleFromPEB();
LONG installExceptionHandler();
void uninstallExceptionHandler();
bool randomizeCodeProtection(void* codeStart, size_t codeSize);
uint64_t getTickPrecise();

} // namespace stealth
