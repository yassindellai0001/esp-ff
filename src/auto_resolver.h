#pragma once
#include <cstdint>
#include <string>
#include "memory.h"
#include "pattern.h"
#include "resolver.h"
#include "offsets_cache.h"

struct HealResult {
    RuntimeOffsets offsets;
    bool           usedCache     = false;
    bool           usedPattern   = false;
    bool           usedHeuristic = false;
    std::string    report;
};

class AutoResolver {
public:
    AutoResolver(const Memory& mem, uintptr_t moduleBase, size_t moduleSize, const PatternScanner& scanner)
        : mem_(mem), base_(moduleBase), size_(moduleSize), scanner_(scanner) {}

    // دابا كيرجع HealResult دايماً، باش الـ report ما يضيعش
    HealResult resolve();

private:
    struct Target {
        uintptr_t matchVa    = 0;
        uintptr_t resolvedVa = 0;
        uint32_t  dispOffset = 0;
        uint32_t  instrLen   = 0;
    };

    std::optional<Target> tryCache(const CachedTarget& cached, uint32_t dispOff, uint32_t instrLen, std::string& log);
    std::optional<Target> tryPattern(const char* idaPattern, uint32_t dispOff, uint32_t instrLen, std::string& log);
    std::optional<Target> scanHeuristic(const char* label, std::optional<uintptr_t>(*validator)(const Memory&, uintptr_t, int&, std::string&), std::string& log);
    void captureTarget(const Target& t, CachedTarget& out);

    const Memory&         mem_;
    uintptr_t             base_;
    size_t                size_;
    const PatternScanner& scanner_;
};
