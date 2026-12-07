#include <stdint.h>
#include <stddef.h>
#include <vector>
#include <cstring>
#include <string>
#include <optional>

#include "resolver.h"
#include "patterns_ff.h"
#include "offsets.h"
#include "sdk.h"

std::optional<uintptr_t> OffsetResolver::resolveRef(const char* pattern, uint32_t dispOffset, uint32_t instrLen) const {
    const auto compiled = PatternScanner::compile(pattern);
    if (compiled.empty()) return std::nullopt;

    const auto match = scanner_.find(compiled);
    if (!match) return std::nullopt;

    return PatternScanner::resolveRip(mem_, *match, dispOffset, instrLen);
}

std::optional<uintptr_t> OffsetResolver::findInitBaseByChain(const Memory& mem, uintptr_t base, size_t size) {
    uintptr_t addr = base;
    MEMORY_BASIC_INFORMATION mbi;
    
    while (VirtualQueryEx(mem.handle(), (LPCVOID)addr, &mbi, sizeof(mbi))) {
        if (mbi.State == MEM_COMMIT && 
           (mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE))) {
            
            std::vector<uint8_t> buffer(mbi.RegionSize);
            if (mem.readRaw((uintptr_t)mbi.BaseAddress, buffer.data(), buffer.size())) {
                size_t i = 0;
                while (i + 8 <= buffer.size()) {
                    uintptr_t candidate = 0;
                    std::memcpy(&candidate, &buffer[i], sizeof(uintptr_t));
                    i += 8;
                    
                    if (candidate < 0x10000ULL || candidate >= 0x7FFFFFFFFFFFULL) continue;
                    if ((candidate & 7) != 0) continue;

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

                    return (uintptr_t)mbi.BaseAddress + (i - 8);
                }
            }
        }
        addr = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
        if (addr < (uintptr_t)mbi.BaseAddress) break;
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

    size_t max_scan = scanner_.size(); 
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
