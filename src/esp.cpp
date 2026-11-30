#include "esp.h"
#include "auto_resolver.h"
#include "offsets.h"
#include "logger.h" // زدناه باش نكتبو الأخطاء
#include <imgui.h>
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <string>

bool Esp::init() {
    auto info = mem_.moduleInfo(offsets::GAME_MODULE);
    if (!info) {
        LOG_ERROR("[ESP] Module libil2cpp.so not found. Game not loaded?");
        return false;
    }

    moduleBase_ = info->base;
    moduleSize_ = info->size;
    if (moduleBase_ == 0 || moduleSize_ == 0) {
        LOG_ERROR("[ESP] Invalid module size.");
        return false;
    }

    LOG_INFO("[ESP] Module loaded at 0x" + std::to_string(moduleBase_) + " (size: " + std::to_string(moduleSize_) + ")");

    PatternScanner scanner(mem_, moduleBase_, moduleSize_);
    AutoResolver resolver(mem_, moduleBase_, moduleSize_, scanner);

    auto result = resolver.resolve();
    
    if (!result.offsets.resolved) {
        LOG_ERROR("[ESP] AutoResolve failed. Report:\n" + result.report);
        
        // Fallback: نستعملو الـ InitBase الثابت (ممكن يكون قديم)
        rt_.initBasePtr = moduleBase_ + offsets::INIT_BASE_FALLBACK;
        rt_.resolved = true;
        LOG_WARN("[ESP] Using hardcoded InitBase fallback. Entities may be 0 if outdated.");
        return true; 
    }

    rt_ = result.offsets;
    
    std::string strategy = result.usedCache ? "cache" : (result.usedPattern ? "pattern" : "bruteforce");
    LOG_INFO("[ESP] AutoResolve success via " + strategy + ".\n" + result.report);
    return true;
}

bool Esp::readWorldPos(uintptr_t entity, Vec3& out) const {
    // Chain: entity + Player_Data(0x48) -> TransformNode
    uintptr_t transformNode = mem_.readValid<uintptr_t>(entity + offsets::Player_Data);
    if (!transformNode) return false;

    // TransformNode + TransformNode_Transform(0x8) -> Transform
    uintptr_t transform = mem_.readValid<uintptr_t>(transformNode + offsets::TransformNode_Transform);
    if (!transform) return false;

    // Transform + Transform_Access(0x8) -> Access
    uintptr_t access = mem_.readValid<uintptr_t>(transform + offsets::Transform_Access);
    if (!access) return false;

    // Access + Transform_Data(0x20) -> Data
    uintptr_t data = mem_.readValid<uintptr_t>(access + offsets::Transform_Data);
    if (!data) return false;

    // Data + Transform_WorldPos(0x60) -> Vec3
    out = mem_.readValid<Vec3>(data + offsets::Transform_WorldPos);
    
    // Sanity check
    if (std::fabs(out.x) > 50000.f || std::fabs(out.y) > 50000.f || std::fabs(out.z) > 50000.f) {
        return false;
    }
    return true;
}

bool Esp::fetchLocalPlayer() {
    if (!rt_.initBasePtr) return false;

    // Chain: InitBase -> StaticClass(0x5C) -> CurrentMatch(0x50) -> LocalPlayer(0x94)
    uintptr_t initBaseVal = mem_.readValid<uintptr_t>(rt_.initBasePtr);
    if (!initBaseVal) return false;

    uintptr_t staticClass = mem_.readValid<uintptr_t>(initBaseVal + offsets::StaticClass);
    if (!staticClass) return false;

    uintptr_t match = mem_.readValid<uintptr_t>(staticClass + offsets::CurrentMatch);
    if (!match) return false;

    uintptr_t player = mem_.readValid<uintptr_t>(match + offsets::LocalPlayer);
    if (!player) return false;

    localPlayer_ = player;

    // Get team via Avatar chain
    uintptr_t avatarMgr = mem_.readValid<uintptr_t>(localPlayer_ + offsets::AvatarManager);
    if (avatarMgr) {
        uintptr_t avatar = mem_.readValid<uintptr_t>(avatarMgr + offsets::Avatar);
        if (avatar) {
            uintptr_t avatarData = mem_.readValid<uintptr_t>(avatar + offsets::Avatar_Data);
            if (avatarData) {
                localTeam_ = mem_.readValid<int32_t>(avatarData + offsets::Avatar_Data_IsTeam);
            }
        }
    }
    return true;
}

bool Esp::fetchViewMatrix() {
    if (!localPlayer_) return false;

    // Chain: LocalPlayer -> FollowCamera(0x494) -> Camera(0x18) -> ViewMatrix(0xE8)
    uintptr_t followCam = mem_.readValid<uintptr_t>(localPlayer_ + offsets::FollowCamera);
    if (!followCam) return false;

    uintptr_t cam = mem_.readValid<uintptr_t>(followCam + offsets::Camera);
    if (!cam) return false;

    if (!mem_.readRaw(cam + offsets::ViewMatrix, &viewMatrix_, sizeof(viewMatrix_))) {
        return false;
    }
    return std::fabs(viewMatrix_.m[3][3]) > 0.0001f;
}

void Esp::fetchEntities() {
    entities_.clear();
    if (!localPlayer_ || !rt_.initBasePtr) return;

    uintptr_t initBaseVal = mem_.readValid<uintptr_t>(rt_.initBasePtr);
    if (!initBaseVal) return;

    uintptr_t staticClass = mem_.readValid<uintptr_t>(initBaseVal + offsets::StaticClass);
    if (!staticClass) return;

    uintptr_t match = mem_.readValid<uintptr_t>(staticClass + offsets::CurrentMatch);
    if (!match) return;

    // Dictionary traversal
    uintptr_t dict = mem_.readValid<uintptr_t>(match + offsets::DictionaryEntities);
    if (!dict) return;

    uintptr_t entries = mem_.readValid<uintptr_t>(dict + offsets::DICT_ENTRIES);
    int32_t count = mem_.readValid<int32_t>(dict + offsets::DICT_COUNT);
    if (!entries || count <= 0 || count > offsets::MAX_ENTITIES) return;

    // Local player position for distance culling
    Vec3 localPos{};
    readWorldPos(localPlayer_, localPos);

    for (int i = 0; i < count; ++i) {
        uintptr_t entryAddr = entries + i * offsets::ENT_STRIDE;
        int32_t hashCode = mem_.readValid<int32_t>(entryAddr + offsets::DICT_ENTRY_HASH);
        if (hashCode < 0) continue; // Empty slot

        uintptr_t ent = mem_.readValid<uintptr_t>(entryAddr + offsets::DICT_ENTRY_VALUE);
        if (!ent || ent == localPlayer_) continue;

        PlayerEntity p{};
        p.address = ent;

        // Dead check
        p.alive = mem_.readValid<uint8_t>(ent + offsets::Player_IsDead) == 0;
        if (!p.alive) continue;

        // Name
        uintptr_t namePtr = mem_.readValid<uintptr_t>(ent + offsets::Player_Name);
        p.name = readIl2CppString(mem_, namePtr);

        // Team via Avatar chain
        uintptr_t avatarMgr = mem_.readValid<uintptr_t>(ent + offsets::AvatarManager);
        if (avatarMgr) {
            uintptr_t avatar = mem_.readValid<uintptr_t>(avatarMgr + offsets::Avatar);
            if (avatar) {
                uintptr_t avatarData = mem_.readValid<uintptr_t>(avatar + offsets::Avatar_Data);
                if (avatarData) {
                    p.teamId = mem_.readValid<int32_t>(avatarData + offsets::Avatar_Data_IsTeam);
                }
            }
        }

        // Position via Transform chain
        if (!readWorldPos(ent, p.position)) continue;

        // Head position: use same transform chain but offset by Bone_Head as approximation
        // فـ النسخ الجديدة، الراس كيتقرا من العظام، ولكن هنا غادي نستعملو تقريب باش يبان الـ Box
        p.head = p.position;
        p.head.z += 1.6f; // approximate head height above feet

        // Distance cull
        float dx = p.position.x - localPos.x;
        float dy = p.position.y - localPos.y;
        float dz = p.position.z - localPos.z;
        float dist = std::sqrt(dx*dx + dy*dy + dz*dz);
        if (dist > 500.f) continue;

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

    Vec3 localPos{};
    readWorldPos(localPlayer_, localPos);

    for (const auto& p : entities_) {
        float dx = p.position.x - localPos.x;
        float dy = p.position.y - localPos.y;
        float dz = p.position.z - localPos.z;
        float dist = std::sqrt(dx*dx + dy*dy + dz*dz);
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

    const bool isEnemy = (p.teamId != localTeam_);
    const ImU32 boxColor  = isEnemy ? IM_COL32(255, 60, 60, 220)
                                    : IM_COL32(60, 255, 60, 220);
    const ImU32 edgeColor = isEnemy ? IM_COL32(255, 180, 180, 200)
                                    : IM_COL32(180, 255, 180, 200);

    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    // Box
    dl->AddRect(ImVec2(x, y), ImVec2(x + boxWidth, y + boxHeight), boxColor, 0.f, 0, 1.5f);
    dl->AddRect(ImVec2(x - 1, y - 1), ImVec2(x + boxWidth + 1, y + boxHeight + 1),
                edgeColor, 0.f, 0, 1.0f);

    // Health bar (placeholder full HP if offset not provided)
    const float barX = x + boxWidth + 4.f;
    const float barH = boxHeight;
    dl->AddRectFilled(ImVec2(barX, y), ImVec2(barX + 3.f, y + boxHeight),
                      IM_COL32(60, 200, 60, 220));
    dl->AddRect(ImVec2(barX, y), ImVec2(barX + 3.f, y + boxHeight),
                IM_COL32(0, 0, 0, 200));

    // Name + distance
    char label[128];
    std::snprintf(label, sizeof(label), "%s [%.0fm]",
                  p.name.empty() ? "player" : p.name.c_str(), dist);
    const ImVec2 ts = ImGui::CalcTextSize(label);
    dl->AddText(ImVec2(x + boxWidth * 0.5f - ts.x * 0.5f, y - 16.f),
                IM_COL32(255, 255, 255, 230), label);

    // Skeleton line head -> feet
    dl->AddLine(ImVec2(head2D.x, head2D.y), ImVec2(feet2D.x, feet2D.y),
                edgeColor, 1.0f);

    // Snapline from bottom-center to feet
    dl->AddLine(ImVec2((float)w * 0.5f, (float)h),
                ImVec2(feet2D.x, feet2D.y),
                isEnemy ? IM_COL32(255, 60, 60, 80) : IM_COL32(60, 255, 60, 80),
                1.0f);
}
