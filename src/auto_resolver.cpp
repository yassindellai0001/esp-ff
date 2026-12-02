#include "auto_resolver.h"
#include "selfheal.h"
#include "patterns_ff.h"
#include "resolver.h"
#include <algorithm>
#include <cstring>
#include <sstream>
#include <vector>
#include <optional>
#include <cstdint>

namespace {

std::string hexStr(uintptr_t v) {
    std::ostringstream s;
    s << std::hex << v;
    return s.str();
}

std::optional<uintptr_t> validateEnt(const Memory& m, uintptr_t a, int& s, std::string& r) {
    return selfheal::validateEntityList(m, a, s, r) ? std::optional<uintptr_t>(a) : std::nullopt;
}
std::optional<uintptr_t> validateLp(const Memory& m, uintptr_t a, int& s, std::string& r) {
    return selfheal::validateLocalPlayer(m, a, s, r) ? std::optional<uintptr_t>(a) : std::nullopt;
}
std::optional<uintptr_t> validateVm(const Memory& m, uintptr_t a, int& s, std::string& r) {
    return selfheal::validateViewMatrix(m, a, s, r) ? std::optional<uintptr_t>(a) : std::nullopt;
}

} // anon

std::optional<AutoResolver::Target> AutoResolver::tryCache(const CachedTarget& cached, uint32_t dispOff, uint32_t instrLen, std::string& log) {
    if (cached.contextSize == 0) {
        log += "  cache: empty\n";
        return std::nullopt;
    }

    auto hit = selfheal::fuzzyFind(mem_, base_, size_, cached.context, cached.mask, cached.contextSize, 2);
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

std::optional<AutoResolver::Target> AutoResolver::tryPattern(const char* idaPattern, uint32_t dispOff, uint32_t instrLen, std::string& log) {
    if (!idaPattern || idaPattern[0] == '\0') {
        log += "  pattern: empty (skipped)\n";
        return std::nullopt;
    }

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

std::optional<AutoResolver::Target> AutoResolver::scanHeuristic(const char* label, std::optional<uintptr_t>(*validator)(const Memory&, uintptr_t, int&, std::string&), std::string& log) {
    static const uint8_t regLoad[8] = {0x05,0x0D,0x15,0x1D,0x25,0x2D,0x35,0x3D};
    static const uint8_t xmmModrm[4] = {0x04,0x05,0x06,0x07};
    
    struct Candidate {
        uintptr_t matchVa;
        uintptr_t resolvedVa;
        uint32_t  dispOff;
        uint32_t  instrLen;
    };

    const size_t CHUNK = 1048576;
    const size_t OVERLAP = 16;
    const size_t readLen = CHUNK + OVERLAP;
    
    std::vector<uint8_t> buf(readLen);
    std::vector<Candidate> candidates;
    candidates.reserve(4096);

    for (size_t off = 0; off < size_; off += CHUNK) {
        size_t remain = size_ - off;
        size_t avail = (remain < readLen) ? remain : readLen;
        
        if (avail < 16) break;
        if (!mem_.readRaw(base_ + off, buf.data(), avail)) continue;

        for (size_t i = 0; i + 8 <= avail; ++i) {
            uint32_t dOff = 0;
            uint32_t iLen = 0;
            bool isCandidate = false;

            if (buf[i] == 0x48 && buf[i+1] == 0x8B) {
                for (uint8_t r : regLoad) {
                    if (buf[i+2] == r) {
                        isCandidate = true;
                        break;
                    }
                }
                dOff = 3;
                iLen = 7;
            } else if (buf[i] == 0xF3 && buf[i+1] == 0x0F && (buf[i+2] == 0x6F || buf[i+2] == 0x7E)) {
                for (uint8_t m : xmmModrm) {
                    if (buf[i+3] == m) {
                        isCandidate = true;
                        break;
                    }
                }
                dOff = 4;
                iLen = 8;
            }
            
            if (!isCandidate) continue;

            const int32_t disp = mem_.read<int32_t>(base_ + off + i + dOff);
            const intptr_t target = static_cast<intptr_t>(base_ + off + i) + static_cast<intptr_t>(iLen) + static_cast<intptr_t>(disp);
            
            if (target <= 0) continue;

            candidates.push_back(Candidate{ base_ + off + i, static_cast<uintptr_t>(target), dOff, iLen });
        }
    }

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
        log += "  heuristic " + std::string(label) + ": miss (" + std::to_string(candidates.size()) + " candidates)\n";
        return std::nullopt;
    }

    log += "  heuristic " + std::string(label) + ": hit rva=0x" + hexStr(best->matchVa - base_) + " score=" + std::to_string(bestScore) + "\n";
    return Target{ best->matchVa, best->resolvedVa, best->dispOff, best->instrLen };
}

void AutoResolver::captureTarget(const Target& t, CachedTarget& out) {
    out.matchRva = t.matchVa - base_;
    out.lastResolved = t.resolvedVa - base_;
    out.dispOffset = t.dispOffset;
    out.instrLen = t.instrLen;

    const uint32_t want = t.instrLen + 8;
    out.contextSize = (want > 32) ? 32 : want;

    std::memset(out.context, 0, sizeof(out.context));
    std::memset(out.mask, 0, sizeof(out.mask));

    if (mem_.readRaw(t.matchVa, out.context, out.contextSize)) {
        std::memset(out.mask, 1, out.contextSize);
        for (uint32_t k = 0; k < 4 && t.dispOffset + k < out.contextSize; ++k) {
            out.mask[t.dispOffset + k] = 0;
        }
    } else {
        out.contextSize = 0;
    }
}

HealResult AutoResolver::resolve() {
    HealResult result;
    OffsetCache cache{};
    const auto cachePath = CacheStore::defaultPath();
    const bool cacheLoaded = CacheStore::load(cachePath, cache);

    const uint64_t sizeProxy = static_cast<uint64_t>(size_);
    const bool cacheVersionOk = cacheLoaded && (cache.moduleSize == sizeProxy);

    if (cacheVersionOk) {
        std::string log = "[strategy=cache]\n";
        auto initB = tryCache(cache.entityList, 3, 7, log);
        if (initB) {
            result.offsets = { initB->resolvedVa, 0, 0, 0, true };
            result.usedCache = true;
            result.report = log + "  initBase cache validated.\n";
            return result;
        }
        result.report += log;
    } else {
        result.report += cacheLoaded ? "[strategy=cache] skipped (module size changed)\n" : "[strategy=cache] skipped (no cache)\n";
    }

    {
        std::string log = "[strategy=pattern]\n";
        auto initB = tryPattern(patterns_ff::INIT_BASE_REF, 3, 7, log);
        if (initB) {
            result.offsets = { initB->resolvedVa, 0, 0, 0, true };
            result.usedPattern = true;
            result.report += log + "  initBase pattern validated.\n";

            cache.magic = 0x45535043;
            cache.formatVersion = 1;
            cache.moduleSize = sizeProxy;
            captureTarget(*initB, cache.entityList);
            CacheStore::save(cachePath, cache);
            return result;
        }
        result.report += log;
    }

    {
        std::string log = "[strategy=chain-bruteforce]\n";
        
        size_t max_scan = size_;
        if (max_scan > 62914560) {
            max_scan = 62914560;
        }
        
        const auto chainBase = OffsetResolver::findInitBaseByChain(mem_, base_, max_scan);
        if (chainBase) {
            result.offsets = { *chainBase, 0, 0, 0, true };
            result.usedHeuristic = true;
            result.report += log + "  chain-bruteforce: InitBase found at rva=0x" + hexStr(*chainBase - base_) + "\n";
            return result;
        }
        result.report += log + "  chain-bruteforce: miss\n";
    }

    result.offsets.resolved = false;
    result.report += "All strategies failed.\n";
    return result;
}
