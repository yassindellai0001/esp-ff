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
    const size_t CHUNK = 1 * 1024 * 1024;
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
    uint8_t isDead = mem.read<uint8_t>(ent + offsets::Player_IsDead);
    if (isDead != 0) return false;

    uintptr_t dataPool = mem.readValid<uintptr_t>(ent + offsets::Player_Data);
    health = 100.f;
    if (dataPool) {
        health = mem.read<float>(dataPool + 0x64);
        if (health <= 0.f || health > 10000.f) health = 100.f;
    }

    team = -1;
    uintptr_t avatarMgr = mem.readValid<uintptr_t>(ent + offsets::AvatarManager);
    if (avatarMgr) {
        uintptr_t avatar = mem.readValid<uintptr_t>(avatarMgr + offsets::Avatar);
        if (avatar) {
            uintptr_t avatarData = mem.readValid<uintptr_t>(avatar + offsets::Avatar_Data);
            if (avatarData) team = mem.readValid<int32_t>(avatarData + offsets::Avatar_Data_IsTeam);
        }
    }
    if (team < 0 || team > 100) team = 0;

    pos = {};
    uintptr_t transformNode = mem.readValid<uintptr_t>(ent + offsets::Player_Data);
    if (transformNode) {
        uintptr_t transform = mem.readValid<uintptr_t>(transformNode + offsets::TransformNode_Transform);
        if (transform) {
            uintptr_t access = mem.readValid<uintptr_t>(transform + offsets::Transform_Access);
            if (access) {
                uintptr_t data = mem.readValid<uintptr_t>(access + offsets::Transform_Data);
                if (data) pos = mem.readValid<Vec3>(data + offsets::Transform_WorldPos);
            }
        }
    }
    if (std::fabs(pos.x) > 50000.f || std::fabs(pos.y) > 50000.f || std::fabs(pos.z) > 50000.f) return false;
    return true;
}

bool validateEntityList(const Memory& mem, uintptr_t addr,
                        int& scoreOut, std::string& reason) {
    scoreOut = 0;
    const uintptr_t dict = mem.readValid<uintptr_t>(addr);
    if (!dict) { reason = "dict null"; return false; }

    uintptr_t entries = mem.readValid<uintptr_t>(dict + offsets::DICT_ENTRIES);
    int32_t count = mem.readValid<int32_t>(dict + offsets::DICT_COUNT);
    if (!entries || count <= 0 || count > offsets::MAX_ENTITIES) {
        reason = "dict invalid"; return false;
    }

    int valid = 0;
    for (int i = 0; i < count; ++i) {
        uintptr_t entryAddr = entries + i * offsets::ENT_STRIDE;
        int32_t hashCode = mem.readValid<int32_t>(entryAddr + offsets::DICT_ENTRY_HASH);
        if (hashCode < 0) continue;

        uintptr_t ent = mem.readValid<uintptr_t>(entryAddr + offsets::DICT_ENTRY_VALUE);
        if (!ent) continue;

        float h; int32_t t; Vec3 p;
        if (probeEntity(mem, ent, h, t, p)) ++valid;
    }

    scoreOut = valid;
    if (valid < 2) { reason = "few entities"; return false; }
    reason = "entities=" + std::to_string(valid);
    return true;
}

bool validateLocalPlayer(const Memory& mem, uintptr_t addr, int& scoreOut, std::string& reason) {
    scoreOut = 0;
    const uintptr_t player = mem.readValid<uintptr_t>(addr);
    if (!player) { reason = "lp null"; return false; }
    float h; int32_t t; Vec3 p;
    if (!probeEntity(mem, player, h, t, p)) { reason = "lp probe fail"; return false; }
    scoreOut = 1 + (h > 0.f ? 1 : 0) + (t >= 0 ? 1 : 0);
    reason = "lp ok";
    return true;
}

bool validateViewMatrix(const Memory& mem, uintptr_t addr, int& scoreOut, std::string& reason) {
    scoreOut = 0;
    float m[16] = {};
    if (!mem.readRaw(addr, m, sizeof(m))) { reason = "matrix unreadable"; return false; }
    auto rowLen = [&](int r) { return std::sqrt(m[r*4]*m[r*4] + m[r*4+1]*m[r*4+1] + m[r*4+2]*m[r*4+2]); };
    int score = 0;
    if (rowLen(0) > 0.9f && rowLen(0) < 1.1f) ++score;
    if (rowLen(1) > 0.9f && rowLen(1) < 1.1f) ++score;
    if (rowLen(2) > 0.9f && rowLen(2) < 1.1f) ++score;
    if (std::fabs(m[3]) < 0.01f && std::fabs(m[7]) < 0.01f && std::fabs(m[11]) < 0.01f) ++score;
    if (std::fabs(m[15] - 1.f) < 0.01f) ++score;
    scoreOut = score;
    return score >= 3;
}

} // namespace selfheal
