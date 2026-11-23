#include "include/common.h"
#include "include/snake.h"
#include "include/board.h"
#define private public
#include "include/enemy.h"
#undef private
#include <cassert>

int main() {
    Board board(40, 30);
    for (int x = 0; x < board.GetWidth(); ++x)
        for (int y = 0; y < board.GetHeight(); ++y) board.SetCell({x, y}, GROUND);
    Snake squad;
    squad.body.emplace_back(); squad.body[0].position = {30, 20};
    squad.body.emplace_back(); squad.body[1].position = {13, 10};
    const auto target_id = squad.body[1].runtime_id;
    assert(target_id != 0 && target_id != squad.body[0].runtime_id);
    std::vector<Soldier> waiting;
    Enemy hound({10, 10}, EnemyType::BoneHound);
    hound.Update(board, squad, waiting, 0);
    assert(!hound.Update(board, squad, waiting, .45f).attack_zone.empty());
    assert(hound.GetPosition() == GridPosition({12, 10}));
    squad.body[1].position = {17, 10}; // Tracked member stays inside detection range.
    squad.body[0].position = {11, 10}; // A different soldier is now closer behind the Hound.
    hound.Update(board, squad, waiting, .08f);
    hound.Update(board, squad, waiting, 1.2f);
    hound.Update(board, squad, waiting, .08f);
    assert(hound.GetPosition() == GridPosition({13, 10})); // Pursue remembered member, not the decoy.
    Soldier detached;
    assert(squad.DetachFollower(1, detached) && detached.runtime_id == target_id);
    detached.position = {18, 10}; waiting.push_back(detached);
    hound.Update(board, squad, waiting, .08f);
    assert(hound.GetPosition() == GridPosition({14, 10}));
    assert(squad.AttachSoldier(waiting[0])); waiting.clear();
    assert(squad.body[1].runtime_id == target_id);
    squad.body[1].position = {19, 10};
    hound.Update(board, squad, waiting, .08f);
    assert(hound.GetPosition() == GridPosition({15, 10}));
    // Force allocation and index changes without changing soldier identity.
    for (int i = 0; i < 20; ++i) squad.Grow();
    std::swap(squad.body[1], squad.body.back());
    assert(squad.body.back().runtime_id == target_id);
    hound.Update(board, squad, waiting, .08f);
    assert(hound.GetPosition() == GridPosition({16, 10}));
    for (std::size_t i = 1; i + 1 < squad.body.size(); ++i) squad.body[i].position = {30, 20};
    squad.body.back().hp = 0;
    squad.body[0].position = {18, 11}; // New acquisition requires the target in the forward cone.
    hound.Update(board, squad, waiting, .08f);
    assert(hound.tracked_soldier_id == squad.body[0].runtime_id); // Reacquire visible living leader after target death.
    assert(hound.GetPosition() != GridPosition({16,10}));
    // A completed attack cannot retain a target beyond the eight-cell radius.
    Snake escaping; escaping.body.emplace_back(); escaping.body[0].position = {13, 10};
    Enemy forgetful({10, 10}, EnemyType::BoneHound);
    forgetful.Update(board, escaping, waiting, 0);
    forgetful.Update(board, escaping, waiting, .45f);
    escaping.body[0].position = {30, 20};
    forgetful.Update(board, escaping, waiting, .08f);
    forgetful.Update(board, escaping, waiting, 1.2f);
    forgetful.Update(board, escaping, waiting, 0);
    assert(forgetful.tracked_soldier_id == 0 && forgetful.attack_phase == AttackPhase::Ready);
    const auto wander_from = forgetful.GetPosition();
    forgetful.Update(board, escaping, waiting, .3f);
    assert(forgetful.GetPosition() != wander_from);
    // An in-range remembered target becomes ineligible if Grave Shade reduces its radius.
    Enemy shaded({10, 10}, EnemyType::BoneHound);
    escaping.body[0].position = {18, 10};
    shaded.Update(board, escaping, waiting, 0);
    assert(shaded.tracked_soldier_id != 0);
    shaded.SetDetectionReduction(1);
    shaded.Update(board, escaping, waiting, 0);
    assert(shaded.tracked_soldier_id == 0);
    Enemy overlapping({10, 10}, EnemyType::BoneHound);
    squad.body.clear(); squad.body.emplace_back(); squad.body[0].position = {14, 10};
    overlapping.Update(board, squad, waiting, .08f);
    squad.body[0].position = overlapping.GetPosition();
    assert(overlapping.Update(board, squad, waiting, 1).attack_zone.empty());
    assert(overlapping.GetPosition() == squad.body[0].position); // No own-cell/contact bite.
}
