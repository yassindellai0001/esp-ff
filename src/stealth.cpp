#include "selfheal.h"
#include "offsets.h"
#include "sdk.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace selfheal {

std::optional<uintptr_t> fuzzyFind(const Memory& mem,
                                    uintptr_t base, size_t size,
                                    const uint8_t* bytes,
                                    const uint8_t* mask,
                                    size_t len,
                                    int maxDiff) {
    if (!bytes || !mask || len == 0 || len > size) return std::nullopt;

    const size_t CHUNK   = 1 * 1024 * 1024;
    const size_t overlap = len - 1;
    const size_t readLen = CHUNK + overlap;

    std::vector<uint8_t> buf(readLen);

    for (size_t off = 0; off < size; off += CHUNK) {
        const size_t avail = std::min(readLen, size - off);
        if (avail < len) break;
        if (!mem.readRaw(base + off, buf.data(), avail)) continue;

        const size_t limit = avail - len + 1;
        for (size_t i = 0; i < limit; ++i) {
            int diff = 0;
            bool ok = true;
            for (size_t j = 0; j < len; ++j) {
                if (mask[j] && buf[i + j] != bytes[j]) {
                    if (++diff > maxDiff) { ok = false; break; }
                }
            }
            if (ok) return base + off + i;
        }
    }
    return std::nullopt;
}

static bool probeEntity(const Memory& mem, uintptr_t ent,
                         float& health, int32_t& team, Vec3& pos) {
    // Player_IsDead is uint8 (0x50), not float — read as byte for alive check.
    uint8_t isDead = mem.read<uint8_t>(ent + offsets::Player_IsDead);
    if (isDead != 0) return false; // dead → skip

    // Health: not directly exposed on entity base in Offsets (1).hpp.
    // Use Player_Data pool as approximate source; default to 100.f if unreadable.
    uintptr_t dataPool = mem.readValid<uintptr_t>(ent + offsets::Player_Data);
    health = 100.f;
    if (dataPool) {
        health = mem.read<float>(dataPool + 0x64);
        if (health <= 0.f || health > 10000.f) health = 100.f;
    }

    // Team via Avatar chain: AvatarManager(0x504) -> Avatar(0xA8) -> Data(0x14) -> IsTeam(0x59)
    team = -1;
    uintptr_t avatarMgr = mem.readValid<uintptr_t>(ent + offsets::AvatarManager);
    if (avatarMgr) {
        uintptr_t avatar = mem.readValid<uintptr_t>(avatarMgr + offsets::Avatar);
        if (avatar) {
            uintptr_t avatarData = mem.readValid<uintptr_t>(avatar + offsets::Avatar_Data);
            if (avatarData) {
                team = mem.readValid<int32_t>(avatarData + offsets::Avatar_Data_IsTeam);
            }
        }
    }
    if (team < 0 || team > 100) team = 0;

    // Position via Transform chain:
    pos = {};
    uintptr_t transformNode = mem.readValid<uintptr_t>(ent + offsets::Player_Data);
    if (transformNode) {
        uintptr_t transform = mem.readValid<uintptr_t>(transformNode + offsets::TransformNode_Transform);
        if (transform) {
            uintptr_t access = mem.readValid<uintptr_t>(transform + offsets::Transform_Access);
            if (access) {
                uintptr_t data = mem.readValid<uintptr_t>(access + offsets::Transform_Data);
                if (data) {
                    pos = mem.readValid<Vec3>(data + offsets::Transform_WorldPos);
                }
            }
        }
    }

    if (std::fabs(pos.x) > 50000.f
     || std::fabs(pos.y) > 50000.f
     || std::fabs(pos.z) > 50000.f) return false;
    return true;
}

bool validateEntityList(const Memory& mem, uintptr_t addr,
                        int& scoreOut, std::string& reason) {
    scoreOut = 0;
    const uintptr_t listBase = mem.readValid<uintptr_t>(addr);
    if (!listBase) { reason = "entity list null"; return false; }

    int valid = 0;
    for (int i = 0; i < offsets::MAX_ENTITIES; ++i) {
        const uintptr_t slot = listBase + i * offsets::ENT_STRIDE;
        const uintptr_t ent  = mem.readValid<uintptr_t>(slot);
        if (!ent) continue;

        float h; int32_t t; Vec3 p;
        if (probeEntity(mem, ent, h, t, p)) ++valid;
    }

    scoreOut = valid;
    if (valid < 2) {
        reason = "too few valid entities: " + std::to_string(valid);
        return false;
    }
    reason = "entities=" + std::to_string(valid);
    return true;
}

bool validateLocalPlayer(const Memory& mem, uintptr_t addr,
                         int& scoreOut, std::string& reason) {
    scoreOut = 0;
    const uintptr_t player = mem.readValid<uintptr_t>(addr);
    if (!player) { reason = "local player null"; return false; }

    float h; int32_t t; Vec3 p;
    if (!probeEntity(mem, player, h, t, p)) {
        reason = "local player probe failed";
        return false;
    }

    scoreOut = 1 + (h > 0.f ? 1 : 0) + (t >= 0 ? 1 : 0);
    reason = "local health=" + std::to_string((int)h)
           + " team=" + std::to_string(t);
    return true;
}

bool validateViewMatrix(const Memory& mem, uintptr_t addr,
                        int& scoreOut, std::string& reason) {
    scoreOut = 0;
    float m[16] = {};
    if (!mem.readRaw(addr, m, sizeof(m))) { reason = "matrix unreadable"; return false; }

    auto rowLen = [&](int r) {
        const float x = m[r*4+0], y = m[r*4+1], z = m[r*4+2];
        return std::sqrt(x*x + y*y + z*z);
    };

    const float l0 = rowLen(0), l1 = rowLen(1), l2 = rowLen(2);
    const float w0 = m[3], w1 = m[7], w2 = m[11], w3 = m[15];

    int score = 0;
    if (l0 > 0.9f && l0 < 1.1f) ++score;
    if (l1 > 0.9f && l1 < 1.1f) ++score;
    if (l2 > 0.9f && l2 < 1.1f) ++score;
    if (std::fabs(w0) < 0.01f && std::fabs(w1) < 0.01f
     && std::fabs(w2) < 0.01f) ++score;
    if (std::fabs(w3 - 1.f) < 0.01f) ++score;

    scoreOut = score;
    reason = "matrix score=" + std::to_string(score);
    return score >= 3;
}

} // namespace selfheal
