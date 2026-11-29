#include "esp.h"
#include "auto_resolver.h"
#include <imgui.h>
#include <cmath>
#include <cstdio>

bool Esp::init() {
    auto info = mem_.moduleInfo(offsets::GAME_MODULE);
    if (!info) {
        OutputDebugStringA("[ESP] module not found\n");
        return false;
    }
    moduleBase_ = info->base;
    moduleSize_ = info->size;
    if (moduleBase_ == 0 || moduleSize_ == 0) return false;

    PatternScanner scanner(mem_, moduleBase_, moduleSize_);
    AutoResolver resolver(mem_, moduleBase_, moduleSize_, scanner);

    auto result = resolver.resolve();
    if (!result) {
        OutputDebugStringA("[ESP] auto-resolve failed\n");
        return false;
    }
    rt_ = result->offsets;

    // Which strategy won?
    const char* tag = result->usedCache     ? "cache"
                    : result->usedPattern   ? "pattern"
                    : result->usedHeuristic ? "heuristic"
                    : "unknown";
    char buf[128];
    std::snprintf(buf, sizeof(buf), "[ESP] resolved via %s\n", tag);
    OutputDebugStringA(buf);
    OutputDebugStringA(result->report.c_str());
    return true;
}

bool Esp::fetchLocalPlayer() {
    const uintptr_t localPtr = mem_.readValid<uintptr_t>(rt_.localPlayerPtr);
    if (!localPtr) return false;
    localPlayer_ = localPtr;
    localTeam_   = mem_.read<int32_t>(localPlayer_ + offsets::ENT_TEAM_ID);
    return true;
}

bool Esp::fetchViewMatrix() {
    if (!mem_.readRaw(rt_.viewMatrixPtr, &viewMatrix_, sizeof(viewMatrix_))) {
        return false;
    }
    // Sanity: view matrix must have non-zero w-component. A stale or
    // null matrix fails this immediately.
    return std::fabs(viewMatrix_.m[3][3]) > 0.0001f;
}

void Esp::fetchEntities() {
    entities_.clear();
    if (!localPlayer_) return;

    const uintptr_t listBase = mem_.readValid<uintptr_t>(rt_.entityListPtr);
    if (!listBase) return;

    const Vec3 localPos = mem_.read<Vec3>(localPlayer_ + offsets::ENT_POSITION);

    for (int i = 0; i < offsets::MAX_ENTITIES; ++i) {
        const uintptr_t slot = listBase + i * offsets::ENT_STRIDE;
        const uintptr_t ent  = mem_.readValid<uintptr_t>(slot);
        if (!ent || ent == localPlayer_) continue;

        PlayerEntity p{};
        p.address   = ent;
        p.teamId    = mem_.read<int32_t>(ent + offsets::ENT_TEAM_ID);
        p.alive     = mem_.read<uint8_t>(ent + offsets::ENT_IS_DEAD) == 0;
        p.knocked   = mem_.read<uint8_t>(ent + offsets::ENT_IS_KNOCKED) != 0;
        p.health    = mem_.read<float>(ent + offsets::ENT_HEALTH);
        p.maxHealth = mem_.read<float>(ent + offsets::ENT_MAX_HEALTH);
        p.position  = mem_.read<Vec3>(ent + offsets::ENT_POSITION);
        p.head      = mem_.read<Vec3>(ent + offsets::ENT_HEAD_POSITION);

        if (!p.alive) continue;
        if (p.health <= 0.f || p.health > 10000.f) continue;
        if (p.maxHealth <= 0.f || p.maxHealth > 10000.f) p.maxHealth = 100.f;

        const uintptr_t namePtr = mem_.readValid<uintptr_t>(ent + offsets::ENT_NAME_PTR);
        p.name = readIl2CppString(mem_, namePtr);

        // Distance cull: > 500 units is off-map or stale.
        const float dx = p.position.x - localPos.x;
        const float dy = p.position.y - localPos.y;
        const float dz = p.position.z - localPos.z;
        if (std::sqrt(dx*dx + dy*dy + dz*dz) > 500.f) continue;

        entities_.push_back(std::move(p));
    }
}

void Esp::update() {
    if (!rt_.resolved) return;
    if (!fetchLocalPlayer()) return;
    if (!fetchViewMatrix())  return;
    fetchEntities();
}

void Esp::render(int w, int h) {
    if (!localPlayer_) return;

    const Vec3 localPos = mem_.read<Vec3>(localPlayer_ + offsets::ENT_POSITION);

    for (const auto& p : entities_) {
        const float dx = p.position.x - localPos.x;
        const float dy = p.position.y - localPos.y;
        const float dz = p.position.z - localPos.z;
        const float dist = std::sqrt(dx*dx + dy*dy + dz*dz);
        drawPlayer(p, w, h, dist);
    }
}

void Esp::drawPlayer(const PlayerEntity& p, int w, int h, float dist) {
    Vec2 head2D{}, feet2D{};
    if (!worldToScreen(p.head,     head2D, viewMatrix_, w, h)) return;
    if (!worldToScreen(p.position, feet2D, viewMatrix_, w, h)) return;

    const float boxHeight = feet2D.y - head2D.y;
    if (boxHeight < 4.f || boxHeight > 1200.f) return;

    const float boxWidth = boxHeight * 0.45f;
    const float x = head2D.x - boxWidth * 0.5f;
    const float y = head2D.y;

    // Enemy = red, teammate = green.
    const bool isEnemy = (p.teamId != localTeam_);
    const ImU32 boxColor  = isEnemy ? IM_COL32(255, 60, 60, 220)
                                    : IM_COL32(60, 255, 60, 220);
    const ImU32 edgeColor = isEnemy ? IM_COL32(255, 180, 180, 200)
                                    : IM_COL32(180, 255, 180, 200);

    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    // Box outline + inner edge.
    dl->AddRect(ImVec2(x, y), ImVec2(x + boxWidth, y + boxHeight), boxColor, 0.f, 0, 1.5f);
    dl->AddRect(ImVec2(x - 1, y - 1), ImVec2(x + boxWidth + 1, y + boxHeight + 1),
                edgeColor, 0.f, 0, 1.0f);

    // Health bar on the right edge.
    const float hp      = (p.maxHealth > 0.f) ? (p.health / p.maxHealth) : 0.f;
    const float hpClamp = hp < 0.f ? 0.f : (hp > 1.f ? 1.f : hp);
    const float barX    = x + boxWidth + 4.f;
    const float barH    = boxHeight * hpClamp;
    dl->AddRectFilled(ImVec2(barX, y + (boxHeight - barH)),
                      ImVec2(barX + 3.f, y + boxHeight),
                      IM_COL32(60, 200, 60, 220));
    dl->AddRect(ImVec2(barX, y), ImVec2(barX + 3.f, y + boxHeight),
                IM_COL32(0, 0, 0, 200));

    // Name + distance label above the box.
    char label[128];
    std::snprintf(label, sizeof(label), "%s [%.0fm]%s",
                  p.name.empty() ? "player" : p.name.c_str(),
                  dist, p.knocked ? " KO" : "");
    const ImVec2 ts = ImGui::CalcTextSize(label);
    dl->AddText(ImVec2(x + boxWidth * 0.5f - ts.x * 0.5f, y - 16.f),
                IM_COL32(255, 255, 255, 230), label);

    // Skeleton line: head → feet.
    dl->AddLine(ImVec2(head2D.x, head2D.y), ImVec2(feet2D.x, feet2D.y),
                edgeColor, 1.0f);

    // Snapline from bottom-center to feet.
    dl->AddLine(ImVec2((float)w * 0.5f, (float)h),
                ImVec2(feet2D.x, feet2D.y),
                isEnemy ? IM_COL32(255, 60, 60, 80) : IM_COL32(60, 255, 60, 80),
                1.0f);
}
