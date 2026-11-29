#include "auto_resolver.h"
#include "selfheal.h"
#include "patterns_ff.h"
#include <algorithm>
#include <cstring>
#include <sstream>
#include <vector>

namespace {

std::string hexStr(uintptr_t v) {
    std::ostringstream s;
    s << std::hex << v;
    return s.str();
}

// Validator adapters — uniform signature for function-pointer passing.
std::optional<uintptr_t> validateEnt(const Memory& m, uintptr_t a,
                                      int& s, std::string& r) {
    return selfheal::validateEntityList(m, a, s, r)
         ? std::optional<uintptr_t>(a) : std::nullopt;
}
std::optional<uintptr_t> validateLp(const Memory& m, uintptr_t a,
                                     int& s, std::string& r) {
    return selfheal::validateLocalPlayer(m, a, s, r)
         ? std::optional<uintptr_t>(a) : std::nullopt;
}
std::optional<uintptr_t> validateVm(const Memory& m, uintptr_t a,
                                     int& s, std::string& r) {
    return selfheal::validateViewMatrix(m, a, s, r)
         ? std::optional<uintptr_t>(a) : std::nullopt;
}

} // anon

// -------- Strategy 1: cache --------
std::optional<AutoResolver::Target>
AutoResolver::tryCache(const CachedTarget& cached,
                        uint32_t dispOff, uint32_t instrLen,
                        std::string& log) {
    if (cached.contextSize == 0) {
        log += "  cache: empty\n";
        return std::nullopt;
    }

    auto hit = selfheal::fuzzyFind(mem_, base_, size_,
                                    cached.context, cached.mask,
                                    cached.contextSize, 2);
    if (!hit) {
        log += "  cache: miss\n";
        return std::nullopt;
    }

    auto resolved = PatternScanner::resolveRip(mem_, *hit, dispOff, instrLen);
    if (!resolved) {
        log += "  cache: rip-resolve failed\n";
        return std::nullopt;
    }

    log += "  cache: hit rva=0x" + hexStr(*hit - base_) + "\n";
    return Target{ *hit, *resolved, dispOff, instrLen };
}

// -------- Strategy 2: static pattern --------
std::optional<AutoResolver::Target>
AutoResolver::tryPattern(const char* idaPattern,
                          uint32_t dispOff, uint32_t instrLen,
                          std::string& log) {
    const auto compiled = PatternScanner::compile(idaPattern);
    if (compiled.empty()) {
        log += "  pattern: compile failed\n";
        return std::nullopt;
    }

    const auto match = scanner_.find(compiled);
    if (!match) {
        log += "  pattern: miss\n";
        return std::nullopt;
    }

    auto resolved = PatternScanner::resolveRip(mem_, *match, dispOff, instrLen);
    if (!resolved) {
        log += "  pattern: rip-resolve failed\n";
        return std::nullopt;
    }

    log += "  pattern: hit rva=0x" + hexStr(*match - base_) + "\n";
    return Target{ *match, *resolved, dispOff, instrLen };
}

// -------- Strategy 3: heuristic scan --------
// Scan module for RIP-relative load opcodes, resolve each, validate,
// pick highest score. Single pass — candidates collected first, then
// validated. O(n) instead of the old O(n²) rescan.
std::optional<AutoResolver::Target>
AutoResolver::scanHeuristic(const char* label,
                              std::optional<uintptr_t>(*validator)(
                                  const Memory&, uintptr_t, int&, std::string&),
                              std::string& log) {
    // mov reg64, [rip+disp32] : 48 8B <modrm> <disp32>
    //   modrm values for reg=[rax,rbx,rcx,rdx,rsi,rdi,rbp,rsp]: 05,0D,15,1D,25,2D,35,3D
    // movdqu xmm, [rip+disp32] : F3 0F 6F <modrm> <disp32>
    //   modrm values 04,05,06,07
    static const uint8_t regLoad[8] = {0x05,0x0D,0x15,0x1D,0x25,0x2D,0x35,0x3D};
    static const uint8_t xmmModrm[4] = {0x04,0x05,0x06,0x07};

    struct Candidate {
        uintptr_t matchVa;
        uintptr_t resolvedVa;
        uint32_t  dispOff;
        uint32_t  instrLen;
    };

    const size_t CHUNK   = 1 * 1024 * 1024;
    const size_t OVERLAP = 16;
    const size_t readLen = CHUNK + OVERLAP;
    std::vector<uint8_t> buf(readLen);
    std::vector<Candidate> candidates;
    candidates.reserve(4096);

    // Pass 1: collect all RIP-relative candidates.
    for (size_t off = 0; off < size_; off += CHUNK) {
        const size_t avail = std::min(readLen, size_ - off);
        if (avail < 16) break;
        if (!mem_.readRaw(base_ + off, buf.data(), avail)) continue;

        for (size_t i = 0; i + 8 <= avail; ++i) {
            uint32_t dOff = 0, iLen = 0;
            bool isCandidate = false;

            if (buf[i] == 0x48 && buf[i+1] == 0x8B) {
                for (uint8_t r : regLoad) {
                    if (buf[i+2] == r) { isCandidate = true; break; }
                }
                dOff = 3; iLen = 7;
            } else if (buf[i] == 0xF3 && buf[i+1] == 0x0F
                    && (buf[i+2] == 0x6F || buf[i+2] == 0x7E)) {
                for (uint8_t m : xmmModrm) {
                    if (buf[i+3] == m) { isCandidate = true; break; }
                }
                dOff = 4; iLen = 8;
            }
            if (!isCandidate) continue;

            const int32_t disp = mem_.read<int32_t>(base_ + off + i + dOff);
            const intptr_t target = static_cast<intptr_t>(base_ + off + i)
                                  + static_cast<intptr_t>(iLen)
                                  + static_cast<intptr_t>(disp);
            if (target <= 0) continue;

            candidates.push_back(Candidate{
                base_ + off + i,
                static_cast<uintptr_t>(target),
                dOff, iLen
            });
        }
    }

    // Pass 2: validate each candidate, pick highest score.
    uintptr_t bestScore = 0;
    const Candidate* best = nullptr;

    for (const auto& c : candidates) {
        int score = 0;
        std::string reason;
        if (validator(mem_, c.resolvedVa, score, reason)) {
            if (static_cast<uintptr_t>(score) > bestScore) {
                bestScore = static_cast<uintptr_t>(score);
                best = &c;
            }
        }
    }

    if (!best) {
        log += "  heuristic " + std::string(label) + ": miss ("
             + std::to_string(candidates.size()) + " candidates)\n";
        return std::nullopt;
    }

    log += "  heuristic " + std::string(label) + ": hit rva=0x"
         + hexStr(best->matchVa - base_)
         + " score=" + std::to_string(bestScore) + "\n";
    return Target{ best->matchVa, best->resolvedVa, best->dispOff, best->instrLen };
}

// -------- Capture context for caching --------
void AutoResolver::captureTarget(const Target& t, CachedTarget& out) {
    out.matchRva     = t.matchVa - base_;
    out.lastResolved = t.resolvedVa - base_;
    out.dispOffset   = t.dispOffset;
    out.instrLen     = t.instrLen;

    // Context = instruction bytes + a few trailing bytes for anchoring.
    // Total capped at 32 (sizeof CachedTarget::context).
    const uint32_t want = t.instrLen + 8;
    out.contextSize = (want > 32) ? 32 : want;

    std::memset(out.context, 0, sizeof(out.context));
    std::memset(out.mask,    0, sizeof(out.mask));

    if (mem_.readRaw(t.matchVa, out.context, out.contextSize)) {
        std::memset(out.mask, 1, out.contextSize);
        // Wildcard the disp32 — it changes every patch.
        for (uint32_t k = 0; k < 4 && t.dispOffset + k < out.contextSize; ++k) {
            out.mask[t.dispOffset + k] = 0;
        }
    } else {
        out.contextSize = 0;  // read failed → no usable cache
    }
}

// -------- Orchestration --------
std::optional<HealResult> AutoResolver::resolve() {
    HealResult result;
    OffsetCache cache{};
    const auto cachePath = CacheStore::defaultPath();
    const bool cacheLoaded = CacheStore::load(cachePath, cache);

    const uint64_t sizeProxy = static_cast<uint64_t>(size_);
    const bool cacheVersionOk = cacheLoaded && (cache.moduleSize == sizeProxy);

    // -------- Strategy 1: cache --------
    if (cacheVersionOk) {
        std::string log = "[strategy=cache]\n";
        auto ent = tryCache(cache.entityList, 3, 7, log);
        auto lp  = tryCache(cache.localPlayer, 3, 7, log);
        auto vm  = tryCache(cache.viewMatrix, 4, 8, log);

        if (ent && lp && vm) {
            int s = 0;
            std::string why;
            if (selfheal::validateEntityList(mem_, ent->resolvedVa, s, why)
             && selfheal::validateLocalPlayer(mem_, lp->resolvedVa, s, why)
             && selfheal::validateViewMatrix(mem_, vm->resolvedVa, s, why)) {
                result.offsets      = { ent->resolvedVa, lp->resolvedVa, vm->resolvedVa, true };
                result.usedCache    = true;
                result.report       = log + "  cache validated.\n";
                return result;
            }
            log += "  cache: validation failed\n";
        }
        result.report += log;
    } else {
        result.report += cacheLoaded
            ? "[strategy=cache] skipped (module size changed)\n"
            : "[strategy=cache] skipped (no cache)\n";
    }

    // -------- Strategy 2: static pattern --------
    {
        std::string log = "[strategy=pattern]\n";
        auto ent = tryPattern(patterns_ff::ENTITY_LIST_REF, 3, 7, log);
        auto lp  = tryPattern(patterns_ff::LOCAL_PLAYER_REF, 3, 7, log);
        auto vm  = tryPattern(patterns_ff::VIEW_MATRIX_REF, 4, 8, log);

        if (ent && lp && vm) {
            int s = 0;
            std::string why;
            if (selfheal::validateEntityList(mem_, ent->resolvedVa, s, why)
             && selfheal::validateLocalPlayer(mem_, lp->resolvedVa, s, why)
             && selfheal::validateViewMatrix(mem_, vm->resolvedVa, s, why)) {
                result.offsets       = { ent->resolvedVa, lp->resolvedVa, vm->resolvedVa, true };
                result.usedPattern   = true;
                result.report       += log + "  pattern validated, cache refreshed.\n";

                cache.magic         = 0x45535043;
                cache.formatVersion = 1;
                cache.moduleSize    = sizeProxy;
                captureTarget(*ent, cache.entityList);
                captureTarget(*lp,  cache.localPlayer);
                captureTarget(*vm,  cache.viewMatrix);
                CacheStore::save(cachePath, cache);
                return result;
            }
            log += "  pattern: validation failed\n";
        }
        result.report += log;
    }

    // -------- Strategy 3: heuristic scan --------
    {
        std::string log = "[strategy=heuristic]\n";
        auto ent = scanHeuristic("entityList", validateEnt, log);
        auto lp  = scanHeuristic("localPlayer", validateLp, log);
        auto vm  = scanHeuristic("viewMatrix", validateVm, log);

        if (ent && lp && vm) {
            result.offsets        = { ent->resolvedVa, lp->resolvedVa, vm->resolvedVa, true };
            result.usedHeuristic  = true;
            result.report        += log + "  heuristic validated, cache seeded.\n";

            cache.magic         = 0x45535043;
            cache.formatVersion = 1;
            cache.moduleSize    = sizeProxy;
            captureTarget(*ent, cache.entityList);
            captureTarget(*lp,  cache.localPlayer);
            captureTarget(*vm,  cache.viewMatrix);
            CacheStore::save(cachePath, cache);
            return result;
        }
        result.report += log;
    }

    return std::nullopt;
}
