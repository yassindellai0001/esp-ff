#pragma once
#include <Windows.h>
#include <cstdint>
#include <string>
#include <vector>
#include <optional>
#include "memory.h"

struct CompiledPattern {
    std::vector<uint8_t> bytes;
    std::vector<uint8_t> mask;
    size_t size() const { return bytes.size(); }
    bool   empty() const { return bytes.empty(); }
};

class PatternScanner {
public:
    PatternScanner(const Memory& mem, uintptr_t moduleBase, size_t moduleSize)
        : mem_(mem), base_(moduleBase), size_(moduleSize) {}

    static CompiledPattern compile(const char* idaPattern);
    std::optional<uintptr_t> find(const CompiledPattern& pat) const;
    std::optional<uintptr_t> findString(const char* idaPattern) const;
    
    static std::optional<uintptr_t> resolveRip(const Memory& mem, uintptr_t match, uint32_t dispOffset, uint32_t instrLen);

    uintptr_t base() const { return base_; }
    size_t size() const { return size_; }

private:
    const Memory& mem_;
    uintptr_t     base_;
    size_t        size_;
};
