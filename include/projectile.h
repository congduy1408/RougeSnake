#pragma once
#include "common.h"

enum class ProjectileVisual { Arrow, Fireball, IceSpike, Rock, Binding };
enum class HitEffect { None, CrabStun, Binding, Burn };

// A released projectile request, independent of its shooter's lifetime.
struct ProjectileSpawn {
    GridPosition position;
    Vector2 direction; // Any nonzero aim vector, normalized when released.
    float speed = 10.0f; // Tile widths per second; converted to pixels on release.
    int max_distance = 8;
    int damage = 1;
    ProjectileVisual visual = ProjectileVisual::Arrow;
    float slow_duration = 0.0f;
    float radius = 2.0f; // Circular collision radius in pixels.
    bool hostile = false;
    HitEffect hit_effect = HitEffect::None;
};

// Runtime geometry is continuous world pixels, independent of the character grid.
struct Projectile {
    Vector2 position;
    Vector2 direction;
    float speed;
    float remaining_distance;
    int damage;
    ProjectileVisual visual;
    float slow_duration;
    float radius;
    bool hostile;
    HitEffect hit_effect;

    explicit Projectile(const ProjectileSpawn& spawn);
    void Draw() const;
};

// Earliest collision of a swept circle against an axis-aligned rectangle (t in [0,1]).
bool SweepCircleRect(Vector2 from, Vector2 to, float radius, Rectangle rect, float& hit);
