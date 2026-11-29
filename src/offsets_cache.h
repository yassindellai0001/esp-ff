#pragma once
#include <cstdint>
#include <string>

// Binary cache format for resolved offsets.
//
// Stored per-run in %APPDATA%\esp_ff\cache.bin. Contains the *instruction
// context* (not the resolved pointer) so that on a new run, if the module
// changed slightly, we can fuzzy-find the instruction again and re-resolve
// the RIP-relative reference.
//
// Format version: bump on layout change. Load rejects mismatched magic or
// version, falling through to pattern/heuristic resolution.

struct CachedTarget {
    uintptr_t matchRva     = 0;   // RVA of instruction start
    uintptr_t lastResolved = 0;   // last known-good resolved RVA (informational)
    uint32_t  dispOffset   = 0;   // byte offset of disp32 within instruction
    uint32_t  instrLen     = 0;   // total instruction length in bytes
    uint32_t  contextSize  = 0;   // how many bytes of context[] are valid
    uint8_t   context[32]  = {};  // instruction bytes (wildcards = original byte)
    uint8_t   mask[32]     = {};  // 1 = exact match, 0 = wildcard (disp32)
};

struct OffsetCache {
    uint32_t     magic         = 0x45535043;  // "ESPC"
    uint32_t     formatVersion = 1;
    uint64_t     moduleSize    = 0;           // module size proxy for version
    CachedTarget entityList;
    CachedTarget localPlayer;
    CachedTarget viewMatrix;
};

class CacheStore {
public:
    // %APPDATA%\esp_ff\cache.bin (falls back to "cache.bin" if shell fails)
    static std::wstring defaultPath();

    // Load from disk. Returns false if file missing, magic wrong, or
    // version mismatch — all handled silently (cache is optional).
    static bool load(const std::wstring& path, OffsetCache& out);

    // Write to disk, truncating. Returns false on IO error.
    static bool save(const std::wstring& path, const OffsetCache& in);
};
