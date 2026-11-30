#pragma once
#include <cstdint>
#include <optional>
#include "memory.h"
#include "pattern.h"

struct RuntimeOffsets {
    uintptr_t initBasePtr    = 0;   // VA of the InitBase pointer
    uintptr_t entityListPtr  = 0;   // Unused for now
    uintptr_t localPlayerPtr = 0;   // Unused for now
    uintptr_t viewMatrixPtr  = 0;   // Unused for now
    bool      resolved       = false;
};

class OffsetResolver {
public:
    OffsetResolver(const Memory& mem, const PatternScanner& scanner)
        : mem_(mem), scanner_(scanner) {}

    std::optional<RuntimeOffsets> resolve();

    // Brute-force search for InitBase using the known chain
    static std::optional<uintptr_t> findInitBaseByChain(const Memory& mem, uintptr_t base, size_t size);

private:
    std::optional<uintptr_t> resolveRef(const char* pattern, uint32_t dispOffset, uint32_t instrLen) const;
    const Memory&         mem_;
    const PatternScanner& scanner_;
};
