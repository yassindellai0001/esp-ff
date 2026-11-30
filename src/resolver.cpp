#include "resolver.h"
#include "patterns_ff.h"
#include "offsets.h"
#include "sdk.h"
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstring>

std::optional<uintptr_t> OffsetResolver::resolveRef(const char* pattern, uint32_t dispOffset, uint32_t instrLen) const {
    const auto compiled = PatternScanner::compile(pattern);
    if (compiled.empty()) return std::nullopt;
    const auto match = scanner_.find(compiled);
    if (!match) return std::nullopt;
    return PatternScanner::resolveRip(mem_, *match, dispOffset, instrLen);
}

std::optional<uintptr_t> OffsetResolver::findInitBaseByChain(const Memory& mem, uintptr_t base, size_t size) {
    const size_t CHUNK = 2 * 1024 * 1024;
    std::vector<uint8_t> buf(CHUNK);

    // Scan the module .data / .rdata sections
    for (size_t off = 0; off < size; off += CHUNK) {
        size_t remain = size - off;
        size_t avail = (remain < CHUNK) ? remain : CHUNK; // بدل std::min باش ما يتعارضش مع Windows.h
        
        if (!mem.readRaw(base + off, buf.data(), avail)) continue;

        // Iterate 8-byte aligned pointers
        for (size_t i = 0; i + 8 <= avail; i += 😎 {
            uintptr_t candidate = 0;
            std::memcpy(&candidate, &buf[i], sizeof(uintptr_t)); // قراءة آمنة بدل reinterpret_cast
            
            // Plausibility check for userland pointer
            if (candidate < 0x10000 || candidate >= 0x7FFFFFFFFFFFULL || (candidate & 0x7)) continue;

            // Attempt chain: candidate + StaticClass -> + CurrentMatch -> + LocalPlayer
            uintptr_t staticClass = mem.readValid<uintptr_t>(candidate + offsets::StaticClass);
            if (!staticClass) continue;

            uintptr_t match = mem.readValid<uintptr_t>(staticClass + offsets::CurrentMatch);
            if (!match) continue;

            uintptr_t lp = mem.readValid<uintptr_t>(match + offsets::LocalPlayer);
            if (!lp) continue;

            // Validate local player: check if alive
            uint8_t isDead = mem.readValid<uint8_t>(lp + offsets::Player_IsDead);
            if (isDead != 0) continue; // Skip dead

            // Validate name (il2cpp string)
            uintptr_t namePtr = mem.readValid<uintptr_t>(lp + offsets::Player_Name);
            std::string name = readIl2CppString(mem, namePtr);
            if (name.empty() || name.length() > 30) continue;

            // Validate avatar manager exists
            uintptr_t avatarMgr = mem.readValid<uintptr_t>(lp + offsets::AvatarManager);
            if (!avatarMgr) continue;

            // Found the InitBase RVA
            return base + off + i;
        }
    }
    return std::nullopt;
}

std::optional<RuntimeOffsets> OffsetResolver::resolve() {
    RuntimeOffsets rt{};

    // Strategy 1: Pattern match
    const auto initB = resolveRef(patterns_ff::INIT_BASE_REF, 3, 7);
    if (initB) {
        rt.initBasePtr = *initB;
        rt.resolved = true;
        return rt;
    }

    // Strategy 2: Brute-force chain search
    size_t max_scan = size_; // بدل std::min
    if (max_scan > 60 * 1024 * 1024) {
        max_scan = 60 * 1024 * 1024;
    }
    
    const auto chainBase = findInitBaseByChain(mem_, scanner_.base(), max_scan);
    if (chainBase) {
        rt.initBasePtr = *chainBase;
        rt.resolved = true;
        return rt;
    }

    return std::nullopt;
}
