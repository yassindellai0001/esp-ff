#pragma once

// IDA-style byte patterns for Free Fire-specific offsets.
//
// Each pattern is anchored to a reference instruction (mov reg, [rip+X])
// with the disp32 wildcarded. The resolver then reads the real disp32 at
// runtime and computes the target address.
//
// ⚠️ Patterns are TEMPLATE values from a prior patch. On a new patch,
// refresh them via Il2CppDumper + IDA:
//   1. Dump libil2cpp.so via Il2CppDumper.
//   2. Load in IDA with the generated script.py to name functions.
//   3. Find Player::Update / GameManager::Update / Camera::Update.
//   4. Copy 8-16 opcode bytes from around the global reference.
//   5. Wildcard the disp32 (4 bytes) so it survives patch.
//   6. Paste here.
//
// Field offsets (ENT_HEALTH etc.) are NOT here — they live in offsets.h
// and change less frequently. If a field offset breaks, dump.cs will show
// the new value immediately.

namespace patterns_ff {

// mov rax, [rip+entityList] ; mov rcx, [rax+off] ; test rcx, rcx
// 48 8B 05 <disp32> 48 8B 88 <off32> 48 85 C9
inline constexpr const char* ENTITY_LIST_REF =
    "48 8B 05 ?? ?? ?? ?? 48 8B 88 ?? ?? ?? ?? 48 85 C9";

// mov rbx, [rip+localPlayer] ; test rbx, rbx
// 48 8B 1D <disp32> 48 85 DB
inline constexpr const char* LOCAL_PLAYER_REF =
    "48 8B 1D ?? ?? ?? ?? 48 85 DB";

// movdqu xmm0, [rip+viewMatrix] ; movdqu xmm1, [rip+viewMatrix+16]
// F3 0F 6F 05 <disp32> F3 0F 6F 0D <disp32>
inline constexpr const char* VIEW_MATRIX_REF =
    "F3 0F 6F 05 ?? ?? ?? ?? F3 0F 6F 0D";

} // namespace patterns_ff
