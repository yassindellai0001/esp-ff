#pragma once

namespace patterns_ff {

// Pattern for InitBase. 
// Example: 48 8B 05 ?? ?? ?? ?? (mov rax, [rip+disp32])
// If it fails, update this from IDA/Ghidra for the current version.
inline constexpr const char* INIT_BASE_REF = 
    "48 8B 05 ?? ?? ?? ?? 48 85 C0 74";

// Fallback legacy patterns (can be left empty if using heuristic)
inline constexpr const char* ENTITY_LIST_REF = "00 00 00 00 00 00 00 00";
inline constexpr const char* LOCAL_PLAYER_REF = "00 00 00 00 00 00 00 00";
inline constexpr const char* VIEW_MATRIX_REF = "00 00 00 00 00 00 00 00";

} // namespace patterns_ff
