#pragma once
#include <cstdint>
#include <vector>

#include "memory.h"
#include "sdk.h"
#include "resolver.h"

// ESP engine. Reads entities from game memory, projects them to screen,
// draws boxes + health + name + snapline. Uses RuntimeOffsets (resolved
// once by AutoResolver at init) for all address lookups.
class Esp {
public:
    explicit Esp(const Memory& mem) : mem_(mem) {}

    // Resolve offsets via AutoResolver. Returns false if all strategies fail.
    bool init();

    // Read fresh state from game memory. Call once per frame.
    void update();

    // Draw all live entities. Called after update(), inside an ImGui frame.
    void render(int viewWidth, int viewHeight);

    const std::vector<PlayerEntity>& entities()  const { return entities_; }
    const Matrix4x4&                 viewMatrix() const { return viewMatrix_; }
    int32_t                          localTeam()  const { return localTeam_; }
    const RuntimeOffsets&            runtime()    const { return rt_; }

private:
    bool fetchLocalPlayer();
    bool fetchViewMatrix();
    void fetchEntities();
    void drawPlayer(const PlayerEntity& p, int w, int h, float dist);

    const Memory& mem_;
    uintptr_t     moduleBase_  = 0;
    size_t        moduleSize_  = 0;
    RuntimeOffsets rt_{};
    uintptr_t     localPlayer_ = 0;
    int32_t       localTeam_   = -1;
    Matrix4x4     viewMatrix_{};
    std::vector<PlayerEntity> entities_;
};
