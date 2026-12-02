#include <cstdint>
#include <cstddef>
#include <vector>
#include <cstring>
#include <string>
#include <optional>

#include "resolver.h"
#include "patterns_ff.h"
#include "offsets.h"
#include "sdk.h"

std::optional<std::uintptr_t> OffsetResolver::resolveRef(const char* pattern, std::uint32_t dispOffset, std::uint32_t instrLen) const {
    const auto compiled = PatternScanner::compile(pattern);
    if (compiled.empty()) return std::nullopt;

    const auto match = scanner_.find(compiled);
    if (!match) return std::nullopt;

    return PatternScanner::resolveRip(mem_, *match, dispOffset, instrLen);
}

std::optional<std::uintptr_t> OffsetResolver::findInitBaseByChain(const Memory& mem, std::uintptr_t base, std::size_t size) {
    const std::size_t CHUNK_SIZE = 2097152;
    std::vector<std::uint8_t> buffer(CHUNK_SIZE);

    for (std::size_t offset = 0; offset < size; offset += CHUNK_SIZE) {
        std::size_t remaining = size - offset;
        std::size_t read_size = (remaining < CHUNK_SIZE) ? remaining : CHUNK_SIZE;
        
        if (!mem.readRaw(base + offset, buffer.data(), read_size)) {
            continue;
        }

        for (std::size_t i = 0; i + 8 <= read_size; i += 8 {
            std::uint64_t candidate64 = 0;
            std::memcpy(&candidate64, &buffer[i], sizeof(std::uint64_t));
            
            if (candidate64 < 0x10000ULL || candidate64 >= 0x7FFFFFFFFFFFULL) {
                continue;
            }
            if ((candidate64 & 7) != 0) {
                continue;
            }

            std::uintptr_t candidate = static_cast<std::uintptr_t>(candidate64);

            std::uintptr_t staticClass = mem.readValid<std::uintptr_t>(candidate + offsets::StaticClass);
            if (staticClass == 0) {
                continue;
            }

            std::uintptr_t match = mem.readValid<std::uintptr_t>(staticClass + offsets::CurrentMatch);
            if (match == 0) {
                continue;
            }

            std::uintptr_t lp = mem.readValid<std::uintptr_t>(match + offsets::LocalPlayer);
            if (lp == 0) {
                continue;
            }

            std::uint8_t isDead = mem.readValid<std::uint8_t>(lp + offsets::Player_IsDead);
            if (isDead != 0) {
                continue;
            }

            std::uintptr_t namePtr = mem.readValid<std::uintptr_t>(lp + offsets::Player_Name);
            std::string name = readIl2CppString(mem, namePtr);
            if (name.empty() || name.length() > 30) {
                continue;
            }

            std::uintptr_t avatarMgr = mem.readValid<std::uintptr_t>(lp + offsets::AvatarManager);
            if (avatarMgr == 0) {
                continue;
            }

            return base + offset + i;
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

    std::size_t max_scan = scanner_.size(); 
    if (max_scan > 62914560) { 
        max_scan = 62914560;
    }
    
    const auto chainBase = findInitBaseByChain(mem_, scanner_.base(), max_scan);
    if (chainBase) {
        rt.initBasePtr = *chainBase;
        rt.resolved = true;
        return rt;
    }

    return std::nullopt;
}
