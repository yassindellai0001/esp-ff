#include "resolver.h"
#include "patterns_ff.h"
#include "offsets.h"
#include "sdk.h"
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstring>
#include <cstdint>
#include <string>

std::optional<uintptr_t> OffsetResolver::resolveRef(const char* pattern,
                                                     uint32_t dispOffset,
                                                     uint32_t instrLen) const {
    const auto compiled = PatternScanner::compile(pattern);
    if (compiled.empty()) return std::nullopt;
    const auto match = scanner_.find(compiled);
    if (!match) return std::nullopt;
    return PatternScanner::resolveRip(mem_, *match, dispOffset, instrLen);
}

std::optional<uintptr_t> OffsetResolver::findInitBaseByChain(const Memory& mem,
                                                              uintptr_t base,
                                                              size_t size) {
    const size_t CHUNK = 2 * 1024 * 1024;
    std::vector<uint8_t> buf(CHUNK);

    for (size_t off = 0; off < size; off += CHUNK) {
        size_t remain = size - off;
        size_t avail = (remain < CHUNK) ? remain : CHUNK;

        if (!mem.readRaw(base + off, buf.data(), avail)) continue;

        for (size_t i = 0; i + 8 <= avail; i += 😎 {
            uintptr_t candidate = 0;
            std::memcpy(&candidate, &buf[i], sizeof(uintptr_t));

            if (candidate < 0x10000ULL || candidate >= 0x7FFFFFFFFFFFULL
                || (candidate & 0x7ULL) != 0) continue;

            uintptr_t staticClass = mem.readValid<uintptr_t>(candidate + offsets::StaticClass);
            if (staticClass == 0) continue;

            uintptr_t match = mem.readValid<uintptr_t>(staticClass + offsets::CurrentMatch);
            if (match == 0) continue;

            uintptr_t lp = mem.readValid<uintptr_t>(match + offsets::LocalPlayer);
            if (lp == 0) continue;

            uint8_t isDead = mem.readValid<uint8_t>(lp + offsets::Player_IsDead);
            if (isDead != 0) continue;

            uintptr_t namePtr = mem.readValid<uintptr_t>(lp + offsets::Player_Name);
            std::string name = readIl2CppString(mem, namePtr);
            if (name.empty() || name.length() > 30) continue;

            uintptr_t avatarMgr = mem.readValid<uintptr_t>(lp + offsets::AvatarManager);
            if (avatarMgr == 0) continue;

            return base + off + i;
        }
    }
    return std::nullopt;
}

std::optional<RuntimeOffsets> OffsetResolver::resolve() {
    RuntimeOffsets rt{};

    const auto initB = resolveRef(patterns_ff::INIT_BASE_REF, 3, 7);
    if (initB) {
        rt.initBasePtr = *initB;
        rt.resolved = true;
        return rt;
    }

    size_t max_scan = size_;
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
