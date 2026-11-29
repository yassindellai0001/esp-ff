#include "pattern.h"
#include <algorithm>
#include <cstring>

PatternScanner::PatternScanner(const Memory& mem, uintptr_t moduleBase, size_t moduleSize)
    : mem_(mem), base_(moduleBase), size_(moduleSize) {}

CompiledPattern PatternScanner::compile(const char* idaPattern) {
    CompiledPattern out;
    if (!idaPattern) return out;

    const std::string s(idaPattern);
    size_t i = 0;

    auto isHex = [](char c) {
        return (c >= '0' && c <= '9')
            || (c >= 'a' && c <= 'f')
            || (c >= 'A' && c <= 'F');
    };
    auto hexVal = [](char c) -> uint8_t {
        if (c >= '0' && c <= '9') return static_cast<uint8_t>(c - '0');
        if (c >= 'a' && c <= 'f') return static_cast<uint8_t>(c - 'a' + 10);
        return static_cast<uint8_t>(c - 'A' + 10);
    };

    while (i < s.size()) {
        // skip whitespace
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
        if (i >= s.size()) break;

        if (s[i] == '?') {
            // wildcard: '?' or '??'
            out.bytes.push_back(0);
            out.mask.push_back(0);
            ++i;
            if (i < s.size() && s[i] == '?') ++i;
        } else if (isHex(s[i])) {
            const uint8_t hi = hexVal(s[i++]);
            uint8_t lo = 0;
            if (i < s.size() && isHex(s[i])) lo = hexVal(s[i++]);
            out.bytes.push_back(static_cast<uint8_t>((hi << 4) | lo));
            out.mask.push_back(1);
        } else {
            // unexpected char: skip
            ++i;
        }
    }
    return out;
}

std::optional<uintptr_t> PatternScanner::find(const CompiledPattern& pat) const {
    const size_t patLen = pat.size();
    if (patLen == 0 || patLen > size_) return std::nullopt;

    // Chunked read: 2 MB + (patLen-1) overlap. Overlap ensures a pattern
    // spanning two chunks is still found in the second chunk's read.
    const size_t CHUNK   = 2 * 1024 * 1024;
    const size_t overlap = patLen - 1;
    const size_t readLen = CHUNK + overlap;

    std::vector<uint8_t> buf(readLen);

    for (size_t off = 0; off < size_; off += CHUNK) {
        const size_t avail = std::min(readLen, size_ - off);
        if (avail < patLen) break;
        if (!mem_.readRaw(base_ + off, buf.data(), avail)) continue;

        const size_t limit = avail - patLen + 1;
        for (size_t i = 0; i < limit; ++i) {
            bool ok = true;
            for (size_t j = 0; j < patLen; ++j) {
                if (pat.mask[j] && buf[i + j] != pat.bytes[j]) {
                    ok = false;
                    break;
                }
            }
            if (ok) return base_ + off + i;
        }
    }
    return std::nullopt;
}

std::optional<uintptr_t> PatternScanner::findString(const char* idaPattern) const {
    return find(compile(idaPattern));
}

std::optional<uintptr_t> PatternScanner::resolveRip(const Memory& mem,
                                                     uintptr_t match,
                                                     uint32_t dispOffset,
                                                     uint32_t instrLen) {
    if (match == 0) return std::nullopt;

    // Read disp32 (signed little-endian) from the instruction.
    const int32_t disp = mem.read<int32_t>(match + dispOffset);

    // target = instruction_end + disp32
    // The x64 RIP-relative scheme: the target is relative to the next
    // instruction's address, which is (match + instrLen).
    const intptr_t target = static_cast<intptr_t>(match)
                          + static_cast<intptr_t>(instrLen)
                          + static_cast<intptr_t>(disp);

    if (target <= 0) return std::nullopt;
    return static_cast<uintptr_t>(target);
}
