#pragma once
#include <Windows.h>
#include <cstdint>
#include <string>
#include <vector>
#include <optional>

#include "memory.h"

// IDA-style byte pattern. Example: "48 8B 05 ?? ?? ?? ?? 48 85 C9"
//   - two hex digits = exact byte
//   - "??" or "?"     = wildcard (any byte)
//   - whitespace      = ignored
// Stored as two parallel vectors: bytes (candidate values) + mask
// (1 = must match, 0 = wildcard).
struct CompiledPattern {
    std::vector<uint8_t> bytes;
    std::vector<uint8_t> mask;
    size_t size() const { return bytes.size(); }
    bool   empty() const { return bytes.empty(); }
};

// Scans a memory region for a compiled pattern. Designed for module-sized
// regions (libil2cpp.so is 20-80 MB) — uses chunked reads with overlap so
// the pattern never straddles a chunk boundary undetected.
class PatternScanner {
public:
    PatternScanner(const Memory& mem, uintptr_t moduleBase, size_t moduleSize);

    // Parse IDA-style string. Returns empty CompiledPattern on parse failure.
    static CompiledPattern compile(const char* idaPattern);

    // Scan the whole module region. Returns absolute VA of the first match
    // (instruction start, not the resolved target). nullopt on no match.
    std::optional<uintptr_t> find(const CompiledPattern& pat) const;

    // Convenience: compile + find in one call.
    std::optional<uintptr_t> findString(const char* idaPattern) const;

    // Resolve a RIP-relative disp32 into an absolute address.
    //   match      = VA of the instruction start (e.g. "48 8B 05 ...")
    //   dispOffset = byte offset of disp32 within the instruction (e.g. 3)
    //   instrLen   = total instruction length in bytes (e.g. 7)
    // target = match + instrLen + (int32_t)disp32
    static std::optional<uintptr_t> resolveRip(const Memory& mem,
                                               uintptr_t match,
                                               uint32_t dispOffset,
                                               uint32_t instrLen);

private:
    const Memory& mem_;
    uintptr_t     base_;
    size_t        size_;
};
