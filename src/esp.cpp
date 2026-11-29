#include "esp.h"
#include "auto_resolver.h"
#include <imgui.h>
#include <cmath>
#include <cstdio>

bool Esp::init() {
    auto info = mem_.moduleInfo(offsets::GAME_MODULE);
    if (!info) return false;
    
    moduleBase_ = info->base;
    moduleSize_ = info->size;

    PatternScanner scanner(mem_, moduleBase_, moduleSize_);
    AutoResolver resolver(mem_, moduleBase_, moduleSize_, scanner);

    auto result = resolver.resolve();
    if (!result) {
        // Fallback to hardcoded OB55 if AutoResolver fails
        rt_.initBasePtr = moduleBase_ + offsets::INIT_BASE_FALLBACK;
        rt_.resolved = true;
        OutputDebugStringA("[ESP] AutoResolve failed. Using fallback InitBase.\n");
    } else {
        rt_ = result->offsets;
        OutputDebugStringA("[ESP] AutoResolve success.\n");
    }
    return true;
}

bool Esp::fetchLocalPlayer() {
    if (!rt_.initBasePtr) return false;

    // Chain: InitBase -> StaticClass -> CurrentMatch -> LocalPlayer
    uintptr_t initBaseVal = mem_.readValid<uintptr_t>(rt_.initBasePtr);
    if (!initBaseVal) return false;

    uintptr_t staticClass = mem_.readValid<uintptr_t>(initBaseVal + offsets::StaticClass);
    if (!staticClass) return false;

    uintptr_t match = mem_.readValid<uintptr_t>(staticClass + offsets::CurrentMatch);
    if (!match) return false;

    uintptr_t player = mem_.readValid<uintptr_t>(match + offsets::LocalPlayer);
    if (!player) return false;

    localPlayer_ = player;

    // Get Team
    uintptr_t avatarMgr = mem_.readValid<uintptr_t>(localPlayer_ + offsets::AvatarManager);
    if (avatarMgr) {
        uintptr_t avatar = mem_.readValid<uintptr_t>(avatarMgr + offsets::Avatar);
        if (avatar) {
            uintptr_t data = mem_.readValid<uintptr_t>(avatar + offsets::Avatar_Data);
            if (data) {
                localTeam_ = mem_.readValid<int32_t>(data + offsets::Avatar_Data_IsTeam);
            }
        }
    }
    return true;
}

bool Esp::fetchViewMatrix() {
    if (!localPlayer_) return false;

    // Chain: LocalPlayer -> FollowCamera -> Camera -> ViewMatrix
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

    uintptr_t entries = mem_.readValid<uintptr_t>(dict + 0x18); // _entries array
    int32_t count = mem_.readValid<int32_t>(dict + 0x20);       // _count
    if (!entries || count <= 0 || count > offsets::MAX_ENTITIES) return;

    for (int i = 0; i < count; ++i) {
        // il2cpp Dictionary Entry struct:
        // int hashCode (4) + int next (4) + TKey key (😎 + TValue value (😎 = 24 bytes
        uintptr_t entryAddr = entries + i * offsets::ENT_STRIDE;
        int32_t hashCode = mem_.readValid<int32_t>(entryAddr);
        if (hashCode < 0) continue; // Empty slot

        uintptr_t ent = mem_.readValid<uintptr_t>(entryAddr + 0x10); // Value is at +0x10
        if (!ent || ent == localPlayer_) continue;

        PlayerEntity p{};
        p.address = ent;
        
        // Avatar & Visibility
        uintptr_t avatarMgr = mem_.readValid<uintptr_t>(ent + offsets::AvatarManager);
        if (!avatarMgr) continue;
        
        uintptr_t avatar = mem_.readValid<uintptr_t>(avatarMgr + offsets::Avatar);
        if (!avatar) continue;

        bool isVisible = mem_.readValid<uint8_t>(avatar + offsets::Avatar_IsVisible) != 0;
        if (!isVisible) continue;

        uintptr_t avatarData = mem_.readValid<uintptr_t>(avatar + offsets::Avatar_Data);
        if (avatarData) {
            p.teamId = mem_.readValid<int32_t>(avatarData + offsets::Avatar_Data_IsTeam);
        }

        // Dead check
        p.alive = mem_.readValid<uint8_t>(ent + offsets::Player_IsDead) == 0;
        if (!p.alive) continue;

        // Name
        uintptr_t namePtr = mem_.readValid<uintptr_t>(ent + offsets::Player_Name);
        p.name = readIl2CppString(mem_, namePtr);

        // Position (Dummy for now, as true position requires Transform component)
        // In OB55, Player_Data holds Transform, but reading Vec3 directly from entity might fail.
        // Assuming the engine stores Vector3 at these offsets:
        p.position = mem_.readValid<Vec3>(ent + 0x88); // Placeholder
        p.head = mem_.readValid<Vec3>(ent + offsets::Bone_Head); // Assuming Bone_Head is a Vec3 offset

        if (p.position.x == 0 && p.position.y == 0) continue; // Skip invalid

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

    const Vec3 localPos = mem_.read<Vec3>(localPlayer_ + 0x88);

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

    const bool isEnemy = (p.teamId != localTeam_);
    const ImU32 boxColor  = isEnemy ? IM_COL32(255, 60, 60, 220) : IM_COL32(60, 255, 60, 220);
    const ImU32 edgeColor = isEnemy ? IM_COL32(255, 180, 180, 200) : IM_COL32(180, 255, 180, 200);

    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    dl->AddRect(ImVec2(x, y), ImVec2(x + boxWidth, y + boxHeight), boxColor, 0.f, 0, 1.5f);
    dl->AddRect(ImVec2(x - 1, y - 1), ImVec2(x + boxWidth + 1, y + boxHeight + 1), edgeColor, 0.f, 0, 1.0f);

    // Health bar
    float hp = 1.0f; // Hardcoded full HP if offset not provided
    const float barX = x + boxWidth + 4.f;
    const float barH = boxHeight * hp;
    dl->AddRectFilled(ImVec2(barX, y + (boxHeight - barH)), ImVec2(barX + 3.f, y + boxHeight), IM_COL32(60, 200, 60, 220));
    dl->AddRect(ImVec2(barX, y), ImVec2(barX + 3.f, y + boxHeight), IM_COL32(0, 0, 0, 200));

    // Name
    char label[128];
    std::snprintf(label, sizeof(label), "%s [%.0fm]", p.name.empty() ? "player" : p.name.c_str(), dist);
    const ImVec2 ts = ImGui::CalcTextSize(label);
    dl->AddText(ImVec2(x + boxWidth * 0.5f - ts.x * 0.5f, y - 16.f), IM_COL32(255, 255, 255, 230), label);

    dl->AddLine(ImVec2(head2D.x, head2D.y), ImVec2(feet2D.x, feet2D.y), edgeColor, 1.0f);
    dl->AddLine(ImVec2((float)w * 0.5f, (float)h), ImVec2(feet2D.x, feet2D.y), isEnemy ? IM_COL32(255, 60, 60, 80) : IM_COL32(60, 255, 60, 80), 1.0f);
}
