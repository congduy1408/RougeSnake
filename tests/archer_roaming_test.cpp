#include "include/enemy.h"
#include <cassert>

int main() {
    Board board(40, 30);
    for (int x = 0; x < board.GetWidth(); ++x)
        for (int y = 0; y < board.GetHeight(); ++y) board.SetCell({x, y}, GROUND);
    Snake squad;
    squad.body.emplace_back(); squad.body.front().position = {35, 25};
    std::vector<Soldier> waiting;
    Enemy roaming({10, 10}, EnemyType::SkeletonArcher);
    bool moved = false;
    for (int i = 0; i < 200; ++i) {
        roaming.Update(board, squad, waiting, .3f);
        const auto cell = roaming.GetPosition();
        assert(std::abs(cell.x - 10) <= 3 && std::abs(cell.y - 10) <= 3);
        moved |= cell != GridPosition({10, 10});
    }
    assert(moved);
    Enemy slowed({10, 10}, EnemyType::SkeletonArcher);
    slowed.ApplySlow(2);
    slowed.Update(board, squad, waiting, .3f);
    assert(slowed.GetPosition() == GridPosition({10, 10}));
    slowed.Update(board, squad, waiting, .3f);
    assert(slowed.GetPosition() != GridPosition({10, 10}));
    Enemy recovering({10, 10}, EnemyType::SkeletonArcher);
    squad.body.front().position = {12, 10};
    recovering.Update(board, squad, waiting, 0);
    recovering.Update(board, squad, waiting, .35f);
    assert(recovering.GetPosition() == GridPosition({10, 10}));
    assert(recovering.Update(board, squad, waiting, .35f).projectiles.size() == 1);
    recovering.Update(board, squad, waiting, .08f);
    assert(recovering.GetPosition() == GridPosition({10, 10}));
    recovering.Update(board, squad, waiting, .3f);
    assert(recovering.GetPosition() != GridPosition({10, 10}));
    Enemy displaced({10, 10}, EnemyType::SkeletonArcher);
    displaced.SetPosition({15, 10});
    squad.body.front().position = {14, 10};
    displaced.Update(board, squad, waiting, .3f);
    assert(displaced.GetPosition() == GridPosition({15, 10})); // Soldier blocks direct return.
    squad.body.front().position = {35, 25};
    displaced.Update(board, squad, waiting, .3f, {{14, 10}});
    assert(displaced.GetPosition() == GridPosition({15, 10})); // Other enemy blocks return.
    board.SetCell({14, 10}, WALL);
    displaced.Update(board, squad, waiting, .3f);
    assert(displaced.GetPosition() == GridPosition({15, 10}));
    board.SetCell({14, 10}, GAP);
    displaced.Update(board, squad, waiting, .3f);
    assert(displaced.GetPosition() == GridPosition({15, 10}));
    board.SetCell({14, 10}, GROUND);
    displaced.Update(board, squad, waiting, .3f);
    assert(displaced.GetPosition() == GridPosition({14, 10}));
    displaced.Update(board, squad, waiting, .3f);
    assert(displaced.GetPosition() == GridPosition({13, 10})); // Re-enters home range without teleporting.
    Enemy trapped({20, 20}, EnemyType::SkeletonArcher);
    board.SetCell({19, 20}, WALL); board.SetCell({21, 20}, GAP); board.SetCell({20, 19}, WALL);
    waiting.emplace_back(); waiting.front().position = {20, 21};
    // Force outside-home return case to avoid attacking the neighboring soldier.
    trapped.SetPosition({25, 20});
    waiting.front().position = {24, 20};
    trapped.Update(board, squad, waiting, 1);
    assert(trapped.GetPosition() == GridPosition({25, 20}));
}
