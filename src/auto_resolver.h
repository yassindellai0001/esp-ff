#pragma once
#include <cstdint>
#include <optional>
#include <string>

#include "memory.h"
#include "pattern.h"
#include "resolver.h"
#include "offsets_cache.h"

// Result of an AutoResolver::resolve() call.
// report is a multi-line diagnostic string (what was tried, what
// succeeded, timings). Used by OutputDebugStringA in Esp::init.
struct HealResult {
    RuntimeOffsets offsets;
    bool           usedCache     = false;
    bool           usedPattern   = false;
    bool           usedHeuristic = false;
    std::string    report;
};

// Multi-strategy offset resolver.
//
// Order: cache → pattern → heuristic. First success wins, and the winning
// instruction context is saved to cache for the next run.
//
// Each strategy ends with a validation step (selfheal::validate*). If
// validation fails, the next strategy is tried. If all fail, resolve()
// returns nullopt and the caller should not run ESP.
class AutoResolver {
public:
    AutoResolver(const Memory& mem,
                 uintptr_t moduleBase, size_t moduleSize,
                 const PatternScanner& scanner)
        : mem_(mem), base_(moduleBase), size_(moduleSize), scanner_(scanner) {}

    std::optional<HealResult> resolve();

private:
    struct Target {
        uintptr_t matchVa    = 0;   // VA of instruction start
        uintptr_t resolvedVa = 0;   // VA of the target
        uint32_t  dispOffset = 0;
        uint32_t  instrLen   = 0;
    };

    std::optional<Target> tryCache(const CachedTarget& cached,
                                    uint32_t dispOff, uint32_t instrLen,
                                    std::string& log);

    std::optional<Target> tryPattern(const char* idaPattern,
                                     uint32_t dispOff, uint32_t instrLen,
                                     std::string& log);

    std::optional<Target> scanHeuristic(const char* label,
                                         std::optional<uintptr_t>(*validator)(
                                             const Memory&, uintptr_t, int&, std::string&),
                                         std::string& log);

    void captureTarget(const Target& t, CachedTarget& out);

    const Memory&         mem_;
    uintptr_t             base_;
    size_t                size_;
    const PatternScanner& scanner_;
};
