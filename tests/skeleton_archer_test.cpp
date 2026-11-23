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
#include <fstream>
#include <iterator>
#include <unistd.h>
#include <cstdio>

struct ArcherTarget : Enemy {
    using Enemy::Enemy;
    int HP() const { return hp; }
};

int main() {
    Board board(40, 30);
    for (int x = 0; x < board.GetWidth(); ++x)
        for (int y = 0; y < board.GetHeight(); ++y) board.SetCell({x, y}, GROUND);
    Snake squad;
    squad.body.emplace_back(); squad.body[0].position = {30, 20};
    std::vector<Soldier> waiting(1); waiting[0].position = {8, 6};
    Enemy archer({5, 5}, EnemyType::SkeletonArcher);
    assert(std::string(archer.GetName()) == "Skeleton Archer");
    assert(archer.Update(board, squad, waiting, 1).projectiles.empty());
    assert(archer.Update(board, squad, waiting, .35f).projectiles.empty());
    waiting[0].position = {9, 7};
    auto release = archer.Update(board, squad, waiting, .35f);
    assert(release.projectiles.size() == 1 && release.attack_zone.empty());
    const auto shot = release.projectiles[0];
    assert(shot.hostile && shot.damage == 1 && shot.speed == 15 && shot.max_distance == 10);
    assert(shot.direction.x == 4 && shot.direction.y == 2);
    assert(archer.GetPosition() == GridPosition({5, 5}));
    assert(archer.Update(board, squad, waiting, .08f).projectiles.empty());
    assert(archer.Update(board, squad, waiting, 1.4f).projectiles.empty());
    assert(archer.Update(board, squad, waiting, .1f).projectiles.empty());
    assert(archer.Update(board, squad, waiting, 0).projectiles.empty()); // New warning, not immediate release.
    waiting[0].position = {30, 20};
    assert(archer.Update(board, squad, waiting, 1).projectiles.empty()); // Lost range cancels wind-up.
    archer.TakeDamage(2); assert(!archer.IsDead()); archer.TakeDamage(1); assert(archer.IsDead());
    Enemy nearest({5, 5}, EnemyType::SkeletonArcher);
    squad.body[0].position = {10, 5}; waiting[0].position = {7, 5};
    nearest.Update(board, squad, waiting, 0);
    auto closest = nearest.Update(board, squad, waiting, .7f);
    assert(closest.projectiles[0].direction.x == 2); // Waiting target nearer than leader.
    Enemy shade({5, 5}, EnemyType::SkeletonArcher);
    shade.SetDetectionReduction(1); waiting.clear(); squad.body[0].position = {11, 5};
    shade.Update(board, squad, waiting, 0);
    assert(shade.Update(board, squad, waiting, .7f).projectiles.empty());

    RoomCatalog catalog; assert(catalog.LoadAll("map/map_manifest.json"));
    game g(catalog); assert(g.InitGameObject()); g.state.currentScreen = STAGE;
    g.enemies.clear();
    for (int x = 0; x < g.board.GetWidth(); ++x)
        for (int y = 0; y < g.board.GetHeight(); ++y) g.board.SetCell({x, y}, GROUND);
    g.spawn_snake.UpdateMovement(1); g.spawn_snake.UpdateMovement(1);
    g.spawn_snake.body[0].position = {15, 10};
    g.spawn_snake.body[1].position = {8, 10}; g.spawn_snake.body[2].position = {12, 10};
    auto fire = [&]() {
        ProjectileSpawn arrow; arrow.position = {5, 10}; arrow.direction = {1, 0};
        arrow.speed = 15; arrow.max_distance = 10; arrow.hostile = true;
        g.SpawnProjectiles({arrow});
    };
    auto* friendly_body = new ArcherTarget({6, 10}); g.enemies.emplace_back(friendly_body);
    fire(); g.UpdateProjectiles(1);
    assert(g.spawn_snake.body[1].hp == 2 && g.spawn_snake.body[2].hp == 3 && friendly_body->HP() == 3);
    assert(g.projectiles.empty());
    g.spawn_snake.body[1].ghost_time = 0; g.spawn_snake.body[1].shield_charge = true;
    fire(); g.UpdateProjectiles(1);
    assert(g.spawn_snake.body[1].hp == 2 && !g.spawn_snake.body[1].shield_charge && g.projectiles.empty());
    fire(); g.UpdateProjectiles(1); // Protection absorbs the arrow; it cannot pass through.
    assert(g.spawn_snake.body[1].hp == 2 && g.spawn_snake.body[2].hp == 3);
    g.detached_soldiers.emplace_back(); g.detached_soldiers[0].position = {7, 10};
    fire(); g.UpdateProjectiles(1);
    assert(g.detached_soldiers[0].hp == 2);
    g.board.SetCell({6, 10}, WALL); g.detached_soldiers[0].ghost_time = 0;
    fire(); g.UpdateProjectiles(1); assert(g.detached_soldiers[0].hp == 2);
    g.board.SetCell({6, 10}, GAP);
    g.world_spells.push_back({ItemEffect::WaterWall, {{6, 10}}, 5});
    fire(); g.UpdateProjectiles(1); assert(g.detached_soldiers[0].hp == 2);
    g.world_spells.clear(); fire(); g.UpdateProjectiles(1); assert(g.detached_soldiers[0].hp == 1);
    fire(); auto pos = g.projectiles[0].position;
    g.state.currentScreen = PAUSE_MENU; g.FixUpdate(10);
    assert(Vector2Distance(g.projectiles[0].position, pos) == 0);
    g.state.currentScreen = STAGE; g.projectiles.clear(); g.detached_soldiers.clear();
    g.spawn_snake.body.resize(1); g.spawn_snake.body[0].position = {8, 10};
    g.spawn_snake.body[0].hp = 1; g.spawn_snake.body[0].ghost_time = 0;
    auto* later = new ArcherTarget({6, 5}); g.enemies.emplace_back(later);
    fire();
    g.SpawnProjectiles({{{5, 5}, {1, 0}, 15, 10, 1}});
    g.UpdateProjectiles(1);
    assert(g.state.currentScreen == GAMEOVER && later->HP() == 3); // Stop immediately on leader death.
    assert(g.InitGameObject());
    g.SpawnTestEnemy(); assert(g.enemies.back()->GetType() == EnemyType::SkeletonArcher);
    g.state.currentScreen = STAGE; g.enemies.clear(); g.projectiles.clear();
    g.spawn_snake.body.resize(1); g.spawn_snake.body[0].position = {10, 5};
    g.spawn_snake.SetMovementInterval(100);
    for (int x = 0; x < g.board.GetWidth(); ++x)
        for (int y = 0; y < g.board.GetHeight(); ++y) g.board.SetCell({x, y}, GROUND);
    g.enemies.emplace_back(new Enemy({5, 5}, EnemyType::SkeletonArcher));
    g.FixUpdate(0); g.FixUpdate(.7f);
    assert(g.projectiles.size() == 1 && g.projectiles[0].hostile);
    assert(Vector2Distance(g.projectiles[0].position, {5.5f * cellsize, 5.5f * cellsize}) < .001f);
    g.enemies[0]->TakeDamage(3); g.FixUpdate(.1f);
    assert(g.enemies.empty() && g.projectiles.size() == 1); // Released shots survive shooter death.
    assert(g.Transition(DoorSide::RIGHT) && g.projectiles.empty());


    std::ifstream original("map/normal/testmap_down.json");
    std::string json((std::istreambuf_iterator<char>(original)), std::istreambuf_iterator<char>());
    const std::string old = "\"enemy\"", named = "\"skeleton_archer\"";
    std::size_t offset = 0;
    while ((offset = json.find(old, offset)) != std::string::npos) { json.replace(offset, old.size(), named); offset += named.size(); }
    char path[] = "/tmp/rougesnake-archer-map-XXXXXX";
    int fd = mkstemp(path); assert(fd >= 0); close(fd);
    { std::ofstream out(path); out << json; }
    RoomTemplate map; assert(map.LoadFromFile(path)); std::remove(path);
    assert(g.room.Load(map, g.board)); g.InitRoomObject(); assert(!g.enemies.empty());
    for (const auto& enemy : g.enemies) assert(enemy->GetType() == EnemyType::SkeletonArcher);
}
