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

// Probe a candidate entity: is health/team/position sane?
// These are sanity bounds, not exact values. A real FF player:
//   - health: 0 < h <= 200 (max ~150 with full armor)
//   - team:   0..100 (lobby has up to 50 teams)
//   - pos:    within ±50000 on each axis (map bounds)
// Any one failing means the entity isn't a player we care about.
static bool probeEntity(const Memory& mem, uintptr_t ent,
                         float& health, int32_t& team, Vec3& pos) {
    health = mem.read<float>(ent + offsets::ENT_HEALTH);
    team   = mem.read<int32_t>(ent + offsets::ENT_TEAM_ID);
    pos    = mem.read<Vec3>(ent + offsets::ENT_POSITION);

    if (health <= 0.f || health > 10000.f) return false;
    if (team < 0 || team > 100) return false;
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

    // Score: 1 base + health bonus + team bonus. Higher = more confident.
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

    // Row-major layout: rows 0-2 are the rotation, row 3 is translation.
    // Orthonormal check: each row 0-2 should have length ~1.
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
