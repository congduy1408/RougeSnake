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

int main() {
    Board board(40, 30);
    for (int x = 0; x < board.GetWidth(); ++x)
        for (int y = 0; y < board.GetHeight(); ++y) board.SetCell({x, y}, GROUND);
    Snake squad; squad.body.emplace_back(); squad.body[0].position = {30, 20};
    std::vector<Soldier> waiting;
    // A chase must respect elevation even when a blocked rush falls back to walking.
    for (int start_height : {0, 1}) {
        Board terrace = board;
        const GridPosition start{10, 10}, step{11, 10};
        terrace.SetCell(start, GROUND, {}, start_height);
        terrace.SetCell(step, GROUND, {}, 1 - start_height);
        squad.body[0].position = {13, 10};
        Enemy hound(start, EnemyType::BoneHound);
        for (int i = 0; i < 8; ++i) {
            assert(hound.Update(terrace, squad, waiting, .08f).attack_zone.empty());
            assert(hound.GetPosition() == start);
        }
        assert(terrace.AddStair(start_height ? step : start, start_height ? start : step));
        squad.body[0].position = {14, 10};
        hound.Update(terrace, squad, waiting, .08f);
        assert(hound.GetPosition() == step);
    }
    squad.body[0].position = {30, 20};
    Enemy idle({10, 10}, EnemyType::BoneHound);
    assert(std::string(idle.GetName()) == "Bone Hound");
    idle.Update(board, squad, waiting, .15f); assert(idle.GetPosition() == GridPosition({10, 10}));
    idle.Update(board, squad, waiting, .15f); assert(idle.GetPosition() != GridPosition({10, 10}));
    idle = Enemy({10, 10}, EnemyType::BoneHound); // Fresh patrol faces right; previous idle turn may face away.
    squad.body[0].position = {14, 10};
    idle.Update(board, squad, waiting, .08f); assert(idle.GetPosition() == GridPosition({11, 10}));
    idle.Update(board, squad, waiting, 0); // Three-cell warning.
    assert(idle.Update(board, squad, waiting, .2f).attack_zone.empty());
    assert(idle.GetPosition() == GridPosition({11, 10}));
    auto bite = idle.Update(board, squad, waiting, .25f);
    assert(bite.damage == 1 && bite.attack_zone.size() == 3);
    assert(bite.attack_zone.back() == GridPosition({14, 10}));
    assert(idle.GetPosition() == GridPosition({13, 10})); // Doesn't occupy the victim's cell.
    assert(idle.Update(board, squad, waiting, .08f).attack_zone.empty());
    assert(idle.Update(board, squad, waiting, 1.2f).attack_zone.empty());
    idle.TakeDamage(2); assert(!idle.IsDead()); idle.TakeDamage(1); assert(idle.IsDead());
    assert(idle.Update(board, squad, waiting, 1).attack_zone.empty());
    Enemy dodge({10, 10}, EnemyType::BoneHound); squad.body[0].position = {11, 10};
    dodge.Update(board, squad, waiting, 0); squad.body[0].position = {10, 12};
    bite = dodge.Update(board, squad, waiting, .45f);
    assert(bite.attack_zone.size() == 1 && bite.attack_zone[0] == GridPosition({11, 10})); // Never extends beyond the warning.
    Enemy blocked({10, 10}, EnemyType::BoneHound); squad.body[0].position = {13, 10};
    blocked.Update(board, squad, waiting, 0); board.SetCell({11, 10}, WALL);
    assert(blocked.Update(board, squad, waiting, .45f).attack_zone.empty());
    assert(blocked.GetPosition() == GridPosition({10, 10}));
    board.SetCell({11, 10}, GROUND);
    Enemy slow({10, 10}, EnemyType::BoneHound); squad.body[0].position = {14, 10};
    slow.ApplySlow(2); slow.Update(board, squad, waiting, .08f);
    assert(slow.GetPosition() == GridPosition({10, 10}));
    slow.Update(board, squad, waiting, .08f); assert(slow.GetPosition() == GridPosition({11, 10}));
    Enemy occupied({10, 10}, EnemyType::BoneHound);
    occupied.Update(board, squad, waiting, .1f, {{11, 10}});
    assert(occupied.GetPosition() == GridPosition({10, 10}));
    Enemy rescue_target({10, 10}, EnemyType::BoneHound); squad.body[0].position = {30, 20};
    waiting.emplace_back(); waiting[0].position = {12, 10};
    rescue_target.Update(board, squad, waiting, 0);
    bite = rescue_target.Update(board, squad, waiting, .45f);
    assert(bite.attack_zone.back() == GridPosition({12, 10}));
    RoomCatalog catalog; assert(catalog.LoadAll("map/map_manifest.json")); game g(catalog);
    assert(g.InitGameObject()); g.SpawnTestEnemy(EnemyType::BoneHound);
    assert(g.enemies.back()->GetType() == EnemyType::BoneHound);
    g.state.currentScreen = PAUSE_MENU; const auto before = g.enemies.back()->GetPosition();
    g.FixUpdate(10); assert(g.enemies.back()->GetPosition() == before);

    // With no target, the only legal neighbor is taken; peers and hazards are avoided.
    squad.body[0].position = {30, 20}; waiting.clear();
    Enemy wander({20, 20}, EnemyType::BoneHound);
    board.SetCell({19, 20}, WALL); board.SetCell({21, 20}, GAP);
    wander.Update(board, squad, waiting, .3f, {{20, 19}});
    assert(wander.GetPosition() == GridPosition({20, 21}));
    Enemy boxed({20, 20}, EnemyType::BoneHound);
    boxed.Update(board, squad, waiting, .3f, {{20, 19}, {20, 21}});
    assert(boxed.GetPosition() == GridPosition({20, 20}));
}
