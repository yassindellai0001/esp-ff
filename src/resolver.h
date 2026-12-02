#pragma once
#include <cstdint>
#include <optional>
#include "memory.h"
#include "pattern.h"

struct RuntimeOffsets {
    uintptr_t initBasePtr    = 0;
    uintptr_t entityListPtr  = 0;
    uintptr_t localPlayerPtr = 0;
    uintptr_t viewMatrixPtr  = 0;
    bool      resolved       = false;
};

class OffsetResolver {
public:
    OffsetResolver(const Memory& mem, const PatternScanner& scanner)
        : mem_(mem), scanner_(scanner) {}

    std::optional<RuntimeOffsets> resolve();

    // Has 3 arguments to match the static call in auto_resolver.cpp
    static std::optional<uintptr_t> findInitBaseByChain(const Memory& mem, uintptr_t base, size_t size);

private:
    std::optional<uintptr_t> resolveRef(const char* pattern, uint32_t dispOffset, uint32_t instrLen) const;
    
    const Memory&         mem_;
    const PatternScanner& scanner_;
};
