#pragma once
#include <cstdint>
#include <cstddef>
#include <optional>
#include "memory.h"
#include "pattern.h"

struct RuntimeOffsets {
    std::uintptr_t initBasePtr    = 0;
    std::uintptr_t entityListPtr  = 0;
    std::uintptr_t localPlayerPtr = 0;
    std::uintptr_t viewMatrixPtr  = 0;
    bool           resolved       = false;
};

class OffsetResolver {
public:
    OffsetResolver(const Memory& mem, const PatternScanner& scanner)
        : mem_(mem), scanner_(scanner) {}

    std::optional<RuntimeOffsets> resolve();

    static std::optional<std::uintptr_t> findInitBaseByChain(const Memory& mem, std::uintptr_t base, std::size_t size);

private:
    std::optional<std::uintptr_t> resolveRef(const char* pattern, std::uint32_t dispOffset, std::uint32_t instrLen) const;
    
    const Memory&         mem_;
    const PatternScanner& scanner_;
};
