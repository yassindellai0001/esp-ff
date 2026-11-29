#pragma once
#include <cstdint>
#include <optional>

#include "memory.h"
#include "pattern.h"

// RuntimeOffsets: the fully-resolved addresses that the ESP engine uses.
// These are NOT RVAs — they're absolute VAs pointing at the *pointer
// variable* (entityListPtr, localPlayerPtr) or the matrix data directly
// (viewMatrixPtr), depending on the target.
struct RuntimeOffsets {
    uintptr_t entityListPtr  = 0;   // VA of the global pointer variable
    uintptr_t localPlayerPtr = 0;   // VA of the global pointer variable
    uintptr_t viewMatrixPtr  = 0;   // VA of the matrix data itself
    bool      resolved       = false;
};

// Resolve RuntimeOffsets from static patterns. Simple, single-strategy
// resolver. The auto_resolver (batch 😎 wraps this with cache + heuristic
// + validation, but this raw resolver is still useful for diagnostics and
// as one strategy in the pipeline.
class OffsetResolver {
public:
    OffsetResolver(const Memory& mem, const PatternScanner& scanner)
        : mem_(mem), scanner_(scanner) {}

    // Try to resolve all three targets. Returns nullopt if any pattern fails.
    std::optional<RuntimeOffsets> resolve();

private:
    // Compile + find + resolveRip in one step. Returns absolute VA of
    // the target pointed to by the reference instruction.
    std::optional<uintptr_t> resolveRef(const char* pattern,
                                         uint32_t dispOffset,
                                         uint32_t instrLen) const;

    const Memory&         mem_;
    const PatternScanner& scanner_;
};
