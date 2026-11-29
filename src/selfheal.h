#pragma once
#include <cstdint>
#include <optional>
#include <string>

#include "memory.h"

// Validators + fuzzy pattern matching. Used to verify that a resolved
// address actually points to the structure we expect. If validation
// fails, the resolver moves to the next strategy.
//
// Validators return true + populate scoreOut if the address "looks valid".
// Score is used to pick the best candidate when multiple valid ones exist.

namespace selfheal {

// Fuzzy pattern match: like PatternScanner::find, but allows up to
// maxDiff mismatches on non-wildcard bytes. Used for cache-based
// resolution when the binary changed slightly (1-2 bytes drift in
// prologue/epilogue but opcode is the same).
std::optional<uintptr_t> fuzzyFind(const Memory& mem,
                                    uintptr_t base, size_t size,
                                    const uint8_t* bytes,
                                    const uint8_t* mask,
                                    size_t len,
                                    int maxDiff);

// Validate that addr points to an entity-list pointer variable whose
// target contains 2+ plausible player entities. Returns false if empty
// or the target looks like garbage.
bool validateEntityList(const Memory& mem, uintptr_t addr,
                        int& scoreOut, std::string& reason);

// Validate that addr points to a local-player pointer variable whose
// target looks like a live player (health in range, team sane, position
// in map bounds).
bool validateLocalPlayer(const Memory& mem, uintptr_t addr,
                         int& scoreOut, std::string& reason);

// Validate that addr points to a 4x4 view matrix. Checks orthonormality
// of rows 0/1/2 (unit length) and that row 3 is (0,0,0,1) — the standard
// affine form. Wrong matrices fail this test reliably.
bool validateViewMatrix(const Memory& mem, uintptr_t addr,
                        int& scoreOut, std::string& reason);

} // namespace selfheal
