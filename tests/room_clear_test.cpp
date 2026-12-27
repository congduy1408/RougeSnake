#include "include/common.h"
#include "include/snake.h"
#include "include/gamestate.h"
#include "include/board.h"
#include "include/room_template.h"
#include "include/room.h"
#include "include/game_textures.h"
#include "include/enemy.h"
#include "include/item.h"
#include "include/nlohmann/json.hpp"
#include <cassert>
#define private public
#include "include/game.h"
#undef private

int main() {
    RoomCatalog catalog;
    assert(catalog.LoadAll("map/map_manifest.json"));
    game g(catalog);
    assert(g.InitGameObject());
    g.state.currentScreen = STAGE;
    g.enemies.clear();
    g.recruit_spawn.base_chance = 1.0f;
    g.UpdateRecruitSpawning(g.recruit_spawn.interval);
    assert(g.detached_soldiers.empty());

    g.enemies.push_back(std::make_unique<Enemy>(GridPosition{10,10}, EnemyType::GraveZombie));
    g.enemies.push_back(std::make_unique<Enemy>(GridPosition{11,10}, EnemyType::GraveZombie));
    g.enemies.front()->TakeDamage(10000);
    g.UpdateRecruitSpawning(g.recruit_spawn.interval);
    assert(g.detached_soldiers.size() == 1);

    // Approach the north exit of the starting room with one enemy left.
    const GridPosition approach{15,1};
    assert(g.board.IsDoor({15,0}));
    g.spawn_snake.EnterAt(approach, dir_up);
    g.FixUpdate(0.12f);
    assert(g.spawn_snake.GetHeadPosition() == approach);
    assert(g.spawn_snake.body.front().stun_remaining > 0);
    assert(g.exploration_rooms_visited == 1);

    g.enemies.back()->TakeDamage(10000);
    g.UpdateRecruitSpawning(g.recruit_spawn.interval);
    assert(g.detached_soldiers.size() == 1);
    for (int i = 0; i < 10 && g.exploration_rooms_visited == 1; ++i)
        g.FixUpdate(0.12f);
    assert(g.exploration_rooms_visited == 2);
}
