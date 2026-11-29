#include "resolver.h"
#include "patterns_ff.h"

std::optional<uintptr_t> OffsetResolver::resolveRef(const char* pattern, uint32_t dispOffset, uint32_t instrLen) const {
    const auto compiled = PatternScanner::compile(pattern);
    if (compiled.empty()) return std::nullopt;

    const auto match = scanner_.find(compiled);
    if (!match) return std::nullopt;

    return PatternScanner::resolveRip(mem_, *match, dispOffset, instrLen);
}

std::optional<RuntimeOffsets> OffsetResolver::resolve() {
    RuntimeOffsets rt{};

    // Resolve InitBase dynamically
    const auto initB = resolveRef(patterns_ff::INIT_BASE_REF, 3, 7);
    if (initB) {
        rt.initBasePtr = *initB;
        rt.resolved = true;
        return rt;
    }

    return std::nullopt;
}
