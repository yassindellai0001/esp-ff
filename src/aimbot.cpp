#include "aimbot.h"
#include "input_inject.h"
#include "stealth.h"
#include <cmath>
#include <cstdlib>
#include <limits>

namespace {
float distSq(float x0, float y0, float x1, float y1) {
    const float dx = x1 - x0, dy = y1 - y0;
    return dx*dx + dy*dy;
}
} // anon

bool Aimbot::tick(const std::vector<PlayerEntity>& entities,
                   const Matrix4x4& vm,
                   int32_t localTeam,
                   int screenW, int screenH,
                   HWND targetWindow) {
    if (!hot_.load(std::memory_order_relaxed) || !cfg_.enabled) return false;

    const float cx = screenW * 0.5f;
    const float cy = screenH * 0.5f;
    const float fov2 = (float)(cfg_.fovRadiusPx * cfg_.fovRadiusPx);

    const PlayerEntity* best   = nullptr;
    float               bestD2 = (std::numeric_limits<float>::max)();
    Vec2                bestHead{};

    // Pick nearest enemy head within the FOV circle.
    for (const auto& p : entities) {
        if (!p.alive) continue;
        if (p.teamId == localTeam) continue;
        if (p.knocked && !cfg_.targetKnocked) continue;

        Vec2 head2D{};
        if (!worldToScreen(p.head, head2D, vm, screenW, screenH)) continue;

        const float d2 = distSq(cx, cy, head2D.x, head2D.y);
        if (d2 > fov2) continue;
        if (d2 < bestD2) { bestD2 = d2; best = &p; bestHead = head2D; }
    }
    if (!best) return false;

    // Delta from crosshair to target, plus jitter to avoid pixel-perfect lock.
    const int jx = stealth::jitter(0, cfg_.jitterPx);
    const int jy = stealth::jitter(0, cfg_.jitterPx);

    float dx = (bestHead.x + jx) - cx;
    float dy = (bestHead.y + jy) - cy;

    // Smoothing: delta/smooth per frame, so it takes ~smooth frames to land.
    const float smooth = (cfg_.smooth < 1.f) ? 1.f : cfg_.smooth;
    dx /= smooth;
    dy /= smooth;

    // Cap per-frame step: prevents snap-to-target on first frame.
    if (std::fabs(dx) > cfg_.maxStepPx)
        dx = (dx > 0 ? cfg_.maxStepPx : -cfg_.maxStepPx);
    if (std::fabs(dy) > cfg_.maxStepPx)
        dy = (dy > 0 ? cfg_.maxStepPx : -cfg_.maxStepPx);

    // Sub-pixel: nothing to do.
    if (std::fabs(dx) < 0.5f && std::fabs(dy) < 0.5f) return false;

    return input_inject::move(
        (int)std::lround(dx),
        (int)std::lround(dy),
        targetWindow);
}
