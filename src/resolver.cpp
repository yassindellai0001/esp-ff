#include "resolver.h"
#include "patterns_ff.h"

std::optional<uintptr_t> OffsetResolver::resolveRef(const char* pattern,
                                                     uint32_t dispOffset,
                                                     uint32_t instrLen) const {
    const auto compiled = PatternScanner::compile(pattern);
    if (compiled.empty()) return std::nullopt;

    const auto match = scanner_.find(compiled);
    if (!match) return std::nullopt;

    return PatternScanner::resolveRip(mem_, *match, dispOffset, instrLen);
}

std::optional<RuntimeOffsets> OffsetResolver::resolve() {
    RuntimeOffsets rt{};

    // ENTITY_LIST_REF: "mov rax, [rip+disp32]" → 3 opcode + 4 disp = 7 bytes.
    // The reference resolves to the address of the global pointer variable.
    const auto ent = resolveRef(patterns_ff::ENTITY_LIST_REF, 3, 7);
    if (!ent) return std::nullopt;
    rt.entityListPtr = *ent;

    // LOCAL_PLAYER_REF: "mov rbx, [rip+disp32]" → same layout as entity list.
    const auto lp = resolveRef(patterns_ff::LOCAL_PLAYER_REF, 3, 7);
    if (!lp) return std::nullopt;
    rt.localPlayerPtr = *lp;

    // VIEW_MATRIX_REF: "movdqu xmm0, [rip+disp32]" → 4 opcode + 4 disp = 8 bytes.
    // The reference resolves to the matrix data itself (not a pointer to it).
    const auto vm = resolveRef(patterns_ff::VIEW_MATRIX_REF, 4, 8);
    if (!vm) return std::nullopt;
    rt.viewMatrixPtr = *vm;

    rt.resolved = true;
    return rt;
}
