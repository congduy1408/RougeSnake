#pragma once
#include "common.h"
#include "projectile.h"
#include <cstdint>

class Enemy;

enum class SoldierType { Basic, Veteran, Archer, Mage };
enum class AttackStyle { Melee, Ranged };

struct SoldierStats {
    int max_hp = 3;
    int detection_range = 2;
    int attack_reach = 1;
    int damage = 1;
    float prepare_duration = 0.1f;
    float attack_duration = 0.5f;
    float recovery_duration = 0.5f;
    bool can_attack_detached = false;
    AttackStyle attack_style = AttackStyle::Melee;
    float projectile_speed = 10.0f;
    int projectile_range = 8;
};

SoldierStats GetSoldierStats(SoldierType type);

struct SoldierAction {
    std::vector<GridPosition> attack_zone;
    int damage = 0;
    std::vector<ProjectileSpawn> projectiles;
    GridPosition origin;
};

struct Soldier {
    static constexpr float initial_ghost_time = 1.0f;
    static constexpr float hit_animation_duration = 0.2f;
    std::uint64_t runtime_id = 0; // Copies preserve identity through detach/rescue; new soldiers get fresh IDs.
    SoldierType type;
    SoldierStats stats;
    std::string character_id; // Optional story identity, independent of combat type.
    GridPosition position;
    direction cur_dir = dir_right;
    direction pre_dir = dir_right;
    bool is_turn=false;
    int hp;
    bool shield_charge = false;
    float stun_remaining = 0;
    float attack_disabled_remaining = 0;
    float binding_remaining = 0;
    float ghost_time = 0; 
    bool lost_hp_on_last_hit = false;
    bool has_joined_squad = false;
    bool cast_ice_next = false;

    AttackPhase attack_phase = AttackPhase::Ready;
    float phase_elapsed = 0.0f;
    GridPosition attack_direction; // Eight-way melee aim; projectiles use ranged_aim below.
    Vector2 ranged_aim = {}; // Exact target-center offset for continuously moving arrows.
    std::vector<GridPosition> detected_targets; // Ranged targets refreshed in enemy-list order.
    GridPosition strike_cell;

    explicit Soldier(SoldierType type = SoldierType::Basic);
    bool IsPlayingHitAnimation(bool is_leader = false) const {
        return (is_leader || stats.attack_style == AttackStyle::Ranged) && lost_hp_on_last_hit &&
               ghost_time > initial_ghost_time - hit_animation_duration;
    }
    bool CanAttack(bool attached) const;
    SoldierAction UpdateCombat(const std::vector<std::unique_ptr<Enemy>>& enemies,
                               bool attached, float delta_time);
    void CancelAttack();
    void ResetCombat();
    void DrawAttack() const;
    GridPosition GetMeleeCell() const;
    SoldierAction ReleaseAttack();
};
