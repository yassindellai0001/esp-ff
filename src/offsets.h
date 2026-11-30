#pragma once
#include <cstdint>
#include <string>

namespace offsets {

// Process / module names
inline constexpr wchar_t PROCESS_NAME[] = L"HD-Player.exe";
inline constexpr wchar_t GAME_MODULE[]  = L"libil2cpp.so";

// === BASE (from Offsets (1).hpp) ===
inline constexpr uintptr_t Il2Cpp       = 0x0;   // filled at runtime
inline constexpr uintptr_t UnityCpp     = 0x0;   // filled at runtime
inline constexpr uintptr_t InitBase     = 0xA33ED84;
inline constexpr uintptr_t StaticClass  = 0x5C;

// === MATCH ===
inline constexpr uintptr_t CurrentMatch     = 0x50;
inline constexpr uintptr_t MatchStatus      = 0x8C;
inline constexpr uintptr_t LocalPlayer      = 0x94;
inline constexpr uintptr_t DictionaryEntities = 0x68;

// === PLAYER ===
inline constexpr uintptr_t Player_IsDead      = 0x50;
inline constexpr uintptr_t Player_Name        = 0x31C;
inline constexpr uintptr_t OriginalName       = 0x320;
inline constexpr uintptr_t Player_Data        = 0x48;
inline constexpr uintptr_t Player_PhysXData   = 0x14E8;

// Entity field offsets (used by validators and ESP)
inline constexpr uintptr_t ENT_HEALTH         = 0x5C;
inline constexpr uintptr_t ENT_MAX_HEALTH     = 0x60;
inline constexpr uintptr_t ENT_TEAM_ID        = 0x4C;
inline constexpr uintptr_t ENT_POSITION       = 0x88;
inline constexpr uintptr_t ENT_HEAD_POSITION  = 0x94;
inline constexpr uintptr_t ENT_NAME_PTR       = 0xA8;
inline constexpr uintptr_t ENT_IS_DEAD        = 0xC0;
inline constexpr uintptr_t ENT_IS_KNOCKED     = 0xC1;

// Avatar data offsets (named instead of magic numbers)
inline constexpr uintptr_t Avatar_Data        = 0x14;
inline constexpr uintptr_t Avatar_Data_IsTeam = 0x59;

// === CAMERA ===
inline constexpr uintptr_t FollowCamera     = 0x494;
inline constexpr uintptr_t Camera           = 0x18;
inline constexpr uintptr_t MainCameraTransform = 0x28C;
inline constexpr uintptr_t ViewMatrix       = 0xE8;

// === AVATAR ===
inline constexpr uintptr_t AvatarManager    = 0x504;
inline constexpr uintptr_t Avatar           = 0xA8;

// === TRANSFORM (documented chain in Offsets (1).hpp) ===
// TransformNode + TransformNode_Transform(0x8) -> Transform
// Transform + Transform_Access(0x8) -> Access
// Access + Transform_Data(0x20) -> Data
// Data + Transform_WorldPos(0x60) -> worldPos (Vector3)
inline constexpr uintptr_t TransformNode_Transform = 0x8;
inline constexpr uintptr_t Transform_Access        = 0x8;
inline constexpr uintptr_t Transform_Data          = 0x20;
inline constexpr uintptr_t Transform_WorldPos      = 0x60;

// === BONES (from Offsets (1).hpp) ===
inline constexpr uintptr_t Bone_Head   = 0x49C;
inline constexpr uintptr_t Bone_Hip    = 0x4A0;
inline constexpr uintptr_t Bone_Neck   = 0x4A4;
inline constexpr uintptr_t Bone_Spine  = 0x4A8;

// === DICTIONARY / ENTITY LIST ===
inline constexpr uintptr_t ENT_STRIDE        = 0x18;
inline constexpr int MAX_ENTITIES            = 200;

// il2cpp Dictionary internal layout (used by fetchEntities)
inline constexpr uintptr_t DICT_ENTRIES      = 0x18; // _entries array pointer
inline constexpr uintptr_t DICT_COUNT        = 0x20; // _count
inline constexpr uintptr_t DICT_ENTRY_HASH   = 0x00; // int32 hashCode
inline constexpr uintptr_t DICT_ENTRY_VALUE  = 0x10; // TValue pointer

// il2cpp System.String layout (used by readIl2CppString)
inline constexpr uintptr_t NAME_STRING_LEN   = 0x10; // int32 length
inline constexpr uintptr_t NAME_STRING_CHARS = 0x14; // UTF-16 chars

} // namespace offsets
