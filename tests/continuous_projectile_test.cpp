#include "include/common.h"
#include "include/snake.h"
#include "include/gamestate.h"
#include "include/board.h"
#include "include/room_template.h"
#include "include/room.h"
#include "include/game_textures.h"
#include "include/enemy.h"
#include "include/item.h"
#define private public
#include "include/game.h"
#undef private
#include <cassert>
#include <cmath>

struct MovingTarget : Enemy {
    using Enemy::Enemy;
    int HP() const { return hp; }
};

int main() {
    float hit;
    assert(SweepCircleRect({0, 5}, {100, 5}, 2, {10, 0, 10, 10}, hit));
    assert(std::abs(hit - .08f) < 1e-5f); // Circle contact is before its center reaches the wall.
    assert(!SweepCircleRect({7, 7}, {8.5f, 8.5f}, 2, {10, 10, 10, 10}, hit)); // Rounded corner, not expanded-box false hit.
    assert(SweepCircleRect({0, 0}, {30, 30}, 2, {10, 10, 10, 10}, hit));
    assert(std::abs(hit - (10 - std::sqrt(2.0f)) / 30) < 1e-5f);
    assert(SweepCircleRect({12, 12}, {12, 12}, 2, {10, 10, 10, 10}, hit) && hit == 0);
    assert(!SweepCircleRect({0, 0}, {0, 0}, 2, {10, 10, 10, 10}, hit));
    RoomCatalog catalog;
    game g(catalog);
    g.state.currentScreen = STAGE;
    g.spawn_snake.body.emplace_back();
    g.spawn_snake.body[0].position = {5, 5};
    for (int x = 0; x < g.board.GetWidth(); ++x)
        for (int y = 0; y < g.board.GetHeight(); ++y) g.board.SetCell({x, y}, GROUND);
    auto fire = [&](Vector2 aim, float speed = 10) {
        SoldierAction action;
        action.projectiles.push_back({{5, 5}, aim, speed, 8, 1});
        g.ProcessSoldierAttack(action);
    };
    const Vector2 origin{5.5f * cellsize, 5.5f * cellsize};
    fire({1, 0}); fire({1, 1});
    g.UpdateProjectiles(.25f);
    assert(g.projectiles.size() == 2);
    for (const auto& shot : g.projectiles) {
        assert(std::abs(Vector2Distance(shot.position, origin) - 40) < .001f);
        assert(std::abs(shot.remaining_distance - 88) < .001f);
    }
    g.UpdateProjectiles(1); assert(g.projectiles.empty()); // Identical Euclidean range, any angle.
    auto* farther = new MovingTarget({9, 5}); auto* nearer = new MovingTarget({7, 5});
    g.enemies.emplace_back(farther); g.enemies.emplace_back(nearer);
    fire({1, 0}, 1000); g.UpdateProjectiles(.5f);
    assert(nearer->HP() == 2 && farther->HP() == 3 && g.projectiles.empty());
    g.enemies.clear();
    auto* behind_wall = new MovingTarget({8, 5}); g.enemies.emplace_back(behind_wall);
    g.board.SetCell({7, 5}, WALL);
    fire({1, 0}, 1000); g.UpdateProjectiles(.5f);
    assert(behind_wall->HP() == 3 && g.projectiles.empty());
    g.board.SetCell({7, 5}, GAP);
    fire({1, 0}, 1000); g.UpdateProjectiles(.5f);
    assert(behind_wall->HP() == 2 && g.projectiles.empty());
    g.enemies.clear();
    auto* target = new MovingTarget({9, 7}); g.enemies.emplace_back(target);
    Soldier archer(SoldierType::Archer); archer.position = {5, 5};
    archer.UpdateCombat(g.enemies, true, 0);
    auto release = archer.UpdateCombat(g.enemies, true, archer.stats.prepare_duration);
    assert(release.projectiles.size() == 1);
    g.ProcessSoldierAttack(release);
    assert(std::abs(g.projectiles[0].direction.y / g.projectiles[0].direction.x - .5f) < .001f);
    target->SetPosition({2, 2});
    g.UpdateProjectiles(.1f);
    assert(g.projectiles.size() == 1); // No homing after release.
    target->SetPosition({9, 7});
    g.UpdateProjectiles(.5f);
    assert(target->HP() == 2 && g.projectiles.empty()); // A non-45-degree shot hits.
    g.enemies.clear();
    fire({0, 0}); assert(g.projectiles.empty());
    g.world_spells.push_back({ItemEffect::WaterWall, {{6, 5}}, 5});
    fire({1, 0}, 1000); g.UpdateProjectiles(.2f); assert(g.projectiles.empty());
}
