#include "include/projectile.h"
#include <cmath>
#include <limits>

// Copy release data so an arrow survives its shooter's death or detachment.
Projectile::Projectile(const ProjectileSpawn& spawn)
    : position{(spawn.position.x + .5f) * cellsize, (spawn.position.y + .5f) * cellsize},
      direction(Vector2Normalize(spawn.direction)), speed(spawn.speed * cellsize),
      remaining_distance(spawn.max_distance * static_cast<float>(cellsize)), damage(spawn.damage),
      visual(spawn.visual), slow_duration(spawn.slow_duration), radius(spawn.radius), hostile(spawn.hostile), hit_effect(spawn.hit_effect) {
}

// Draw a small arrow centered in its current grid cell.
void Projectile::Draw() const {
    Vector2 center = position;
    if (visual == ProjectileVisual::Rock || visual == ProjectileVisual::Binding) {
        DrawCircleV(center, 4, visual == ProjectileVisual::Rock ? GRAY : PURPLE);
        DrawCircleLines(center.x, center.y, 5, WHITE);
        return;
    }
    Vector2 facing = direction;
    if (visual == ProjectileVisual::Fireball) {
        Vector2 tail = Vector2Subtract(center, Vector2Scale(facing, cellsize * 0.35f));
        DrawLineEx(tail, center, cellsize * 0.35f, RED);
        DrawCircleV(center, cellsize * 0.35f, ORANGE);
        DrawCircleV(center, cellsize * 0.18f, YELLOW);
        return;
    }
    if (visual == ProjectileVisual::IceSpike) {
        DrawPoly(center, 4, cellsize * 0.35f, 45, SKYBLUE);
        DrawCircleV(center, cellsize * 0.12f, WHITE);
        return;
    }
    Vector2 tip = Vector2Add(center, Vector2Scale(facing, cellsize * 0.35f));
    Vector2 tail = Vector2Subtract(center, Vector2Scale(facing, cellsize * 0.3f));
    Vector2 wing = Vector2Subtract(tip, Vector2Scale(facing, cellsize * 0.2f));
    Vector2 side = {-facing.y * cellsize * 0.15f, facing.x * cellsize * 0.15f};
    const Color arrow_color = hostile ? RED : ORANGE;
    DrawLineEx(tail, tip, 2.0f, arrow_color);
    DrawLineEx(tip, Vector2Add(wing, side), 2.0f, arrow_color);
    DrawLineEx(tip, Vector2Subtract(wing, side), 2.0f, arrow_color);
}

namespace {
bool SegmentRect(Vector2 from, Vector2 delta, Rectangle rect, float& hit) {
    float enter = 0, leave = 1;
    const float start[] = {from.x, from.y}, step[] = {delta.x, delta.y};
    const float low[] = {rect.x, rect.y}, high[] = {rect.x + rect.width, rect.y + rect.height};
    for (int axis = 0; axis < 2; ++axis) {
        if (std::abs(step[axis]) < 1e-7f) {
            if (start[axis] < low[axis] || start[axis] > high[axis]) return false;
        } else {
            float a = (low[axis] - start[axis]) / step[axis];
            float b = (high[axis] - start[axis]) / step[axis];
            if (a > b) std::swap(a, b);
            enter = std::max(enter, a); leave = std::min(leave, b);
            if (enter > leave) return false;
        }
    }
    hit = enter;
    return true;
}
}

bool SweepCircleRect(Vector2 from, Vector2 to, float radius, Rectangle rect, float& hit) {
    const Vector2 delta = Vector2Subtract(to, from);
    float best = std::numeric_limits<float>::infinity(), t;
    // The exact rounded Minkowski expansion: two side strips plus corner circles.
    if (SegmentRect(from, delta, {rect.x - radius, rect.y, rect.width + 2 * radius, rect.height}, t)) best = t;
    if (SegmentRect(from, delta, {rect.x, rect.y - radius, rect.width, rect.height + 2 * radius}, t)) best = std::min(best, t);
    const float a = Vector2LengthSqr(delta);
    for (const auto corner : {Vector2{rect.x, rect.y}, Vector2{rect.x + rect.width, rect.y},
                             Vector2{rect.x, rect.y + rect.height}, Vector2{rect.x + rect.width, rect.y + rect.height}}) {
        const Vector2 offset = Vector2Subtract(from, corner);
        const float c = Vector2LengthSqr(offset) - radius * radius;
        if (c <= 0) { best = 0; continue; }
        if (a < 1e-12f) continue;
        const float b = 2 * Vector2DotProduct(offset, delta);
        const float discriminant = b * b - 4 * a * c;
        if (discriminant < 0) continue;
        t = (-b - std::sqrt(discriminant)) / (2 * a);
        if (t >= 0 && t <= 1) best = std::min(best, t);
    }
    if (!std::isfinite(best)) return false;
    hit = best;
    return true;
}
