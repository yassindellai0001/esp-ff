#pragma once
#include <cstdint>

namespace offsets {

inline constexpr wchar_t PROCESS_NAME[] = L"HD-Player.exe";
inline constexpr wchar_t GAME_MODULE[]  = L"libil2cpp.so";

// === OB55 Pointer Chains ===
// InitBase gets resolved dynamically by AutoResolver, this is just a fallback
inline constexpr uintptr_t INIT_BASE_FALLBACK = 0xA342EFC; 
inline constexpr uintptr_t StaticClass         = 0x5C;
inline constexpr uintptr_t CurrentMatch        = 0x50;
inline constexpr uintptr_t MatchStatus         = 0x8C;
inline constexpr uintptr_t LocalPlayer         = 0x94;
inline constexpr uintptr_t DictionaryEntities  = 0x68;

// === Player Structure ===
inline constexpr uintptr_t Player_IsDead       = 0x50;
inline constexpr uintptr_t Player_Name         = 0x31C;
inline constexpr uintptr_t Player_Data         = 0x48;
inline constexpr uintptr_t AvatarManager       = 0x504;
inline constexpr uintptr_t Avatar              = 0xA8;
inline constexpr uintptr_t Avatar_IsVisible    = 0x95;
inline constexpr uintptr_t Avatar_Data         = 0x14;
inline constexpr uintptr_t Avatar_Data_IsTeam  = 0x59;

// === Camera ===
inline constexpr uintptr_t FollowCamera        = 0x494;
inline constexpr uintptr_t Camera              = 0x18;
inline constexpr uintptr_t ViewMatrix          = 0xE8;

// === Bones (If you want to use them, usually requires transform math) ===
inline constexpr uintptr_t Bone_Head           = 0x49C;
inline constexpr uintptr_t Bone_Breast         = 0x498;
inline constexpr uintptr_t Bone_Hip            = 0x4A0;
inline constexpr uintptr_t Bone_Neck           = 0x4A4;

inline constexpr uintptr_t ENT_STRIDE          = 0x18; // Dictionary Entry Stride
inline constexpr int MAX_ENTITIES              = 200;

} // namespace offsets
