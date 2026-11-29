#pragma once
#include <cstdint>

// All game-side offsets. Template values from build 1.9x — refresh per patch
// via Il2CppDumper (static) + GameGuardian/ReClass (instance).
//
// Layout dependency: PlayerEntity structs are contiguous in il2cpp heap;
// ENT_* are byte offsets from the entity base address.
//
// PROCESS_NAME / GAME_MODULE are arrays (not pointers) so the XSW macro
// can compute size at compile time.

namespace offsets {

inline constexpr wchar_t PROCESS_NAME[] = L"HD-Player.exe";
inline constexpr wchar_t GAME_MODULE[]  = L"libil2cpp.so";

// Module-relative addresses (resolved at runtime by AutoResolver when
// patterns change). These are fallback values only — the runtime resolver
// overrides them from the cache or pattern scan.
inline constexpr uintptr_t ENTITY_LIST_PTR = 0xAD4F008;
inline constexpr uintptr_t LOCAL_PLAYER_PTR = 0xAD4F010;
inline constexpr uintptr_t VIEW_MATRIX_PTR = 0xAD5B920;

// Entity struct field offsets.
inline constexpr uintptr_t ENT_STRIDE        = 0x18;   // pointer array stride
inline constexpr uintptr_t ENT_HEALTH        = 0x5C;   // float
inline constexpr uintptr_t ENT_MAX_HEALTH    = 0x60;   // float
inline constexpr uintptr_t ENT_TEAM_ID       = 0x4C;   // int32
inline constexpr uintptr_t ENT_POSITION      = 0x88;   // Vec3 (12 bytes)
inline constexpr uintptr_t ENT_HEAD_POSITION = 0x94;   // Vec3 (12 bytes)
inline constexpr uintptr_t ENT_NAME_PTR      = 0xA8;   // il2cpp System.String*
inline constexpr uintptr_t ENT_IS_DEAD       = 0xC0;   // uint8
inline constexpr uintptr_t ENT_IS_KNOCKED    = 0xC1;   // uint8

// il2cpp System.String layout: [0x00..0x0F]=header, [0x10..0x13]=length (int32),
// [0x14..]=UTF-16 chars. We only need length + chars.
inline constexpr uintptr_t NAME_STRING_LEN   = 0x10;
inline constexpr uintptr_t NAME_STRING_CHARS = 0x14;

// Upper bound on entity array slots (match size is 48 players; 128 gives
// headroom for spectator lists and pre-match warmup).
inline constexpr int MAX_ENTITIES = 128;

} // namespace offsets
