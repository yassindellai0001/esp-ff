#pragma once
#include <cstdint>
#include <string>
#include "memory.h"
#include "offsets.h"

// Math + game-agnostic SDK types. No engine-specific logic here —
// only Vec3, Matrix4x4, worldToScreen, PlayerEntity, and il2cpp string reader.

struct Vec2 { float x, y; };
struct Vec3 { float x, y, z; };

// Row-major 4x4. Layout matches il2cpp Matrix4x4 (Unity convention).
// worldToScreen uses row 0, 1 for X/Y and row 3 for W clip.
struct Matrix4x4 {
    float m[4][4];
};

// Project world-space point to screen-space pixels.
// Returns false if point is behind camera (clipW <= 0.1) or off-screen.
// Width/height are the overlay's client-area dimensions.
inline bool worldToScreen(const Vec3& world, Vec2& screen,
                          const Matrix4x4& vm, int width, int height) {
    const float clipX = world.x * vm.m[0][0] + world.y * vm.m[1][0]
                      + world.z * vm.m[2][0] + vm.m[3][0];
    const float clipY = world.x * vm.m[0][1] + world.y * vm.m[1][1]
                      + world.z * vm.m[2][1] + vm.m[3][1];
    const float clipW = world.x * vm.m[0][3] + world.y * vm.m[1][3]
                      + world.z * vm.m[2][3] + vm.m[3][3];
    if (clipW < 0.1f) return false;

    const float ndcX = clipX / clipW;
    const float ndcY = clipY / clipW;
    screen.x = (width  * 0.5f) * (1.0f + ndcX);
    screen.y = (height * 0.5f) * (1.0f - ndcY);
    return screen.x >= 0.f && screen.x <= (float)width
        && screen.y >= 0.f && screen.y <= (float)height;
}

// Snapshot of one player read from game memory.
// Field defaults chosen so an unpopulated entity fails worldToScreen
// and validators by default (zero position, zero health).
struct PlayerEntity {
    uintptr_t address       = 0;
    Vec3      position{};
    Vec3      head{};
    float     health        = 0.f;
    float     maxHealth     = 100.f;
    int32_t   teamId        = -1;
    bool      alive         = false;
    bool      knocked       = false;
    std::string name;
};

// Read il2cpp System.String. Pointer must point to the string object header;
// we dereference length at +0x10 and chars at +0x14. Filtered: length must
// be 1..64, otherwise returns empty (rejects garbage, freed blocks, honeypots).
inline std::string readIl2CppString(const Memory& mem, uintptr_t stringPtr) {
    if (!stringPtr) return {};
    const int32_t length = mem.read<int32_t>(stringPtr + offsets::NAME_STRING_LEN);
    if (length <= 0 || length > 64) return {};

    std::wstring wide(length, L'\0');
    if (!mem.readRaw(stringPtr + offsets::NAME_STRING_CHARS, wide.data(),
                     static_cast<size_t>(length) * sizeof(wchar_t))) {
        return {};
    }

    // UTF-16LE → UTF-8. Non-ASCII (rare for FF usernames) becomes '?'.
    std::string out;
    out.reserve(length);
    for (wchar_t wc : wide) {
        if (wc >= 0x20 && wc < 0x7F) out.push_back(static_cast<char>(wc));
        else out.push_back('?');
    }
    return out;
}
