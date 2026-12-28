#pragma once
#include "common.h"
#include "gameobject.h"
#include "board.h"
#include "include/snake.h"

struct EnemyAction {
    std::vector<GridPosition> attack_zone;
    int damage = 0;
    std::vector<ProjectileSpawn> projectiles;
    HitEffect hit_effect = HitEffect::None;
    std::vector<GridPosition> summons;
};

enum class EnemyType { GraveZombie, SkeletonArcher, BoneHound, SkullCrab, ShieldSkeleton,
                       TombstoneSkeleton, TimidGhost, HostileGhost, Necromancer };

// Shared identity/presentation data for sprites and the encounter menu.
struct EnemyInfo {
    const char* name;
    Color color;
    int base_hp;
    const char* attack;
    const char* effects;
    const char* weakness;
};
const EnemyInfo& GetEnemyInfo(EnemyType type);

class Enemy: public GameObject {
    protected:
        int hp = 3;
    public:
        explicit Enemy(GridPosition position, EnemyType type = EnemyType::GraveZombie);
        EnemyType GetType() const { return type; }
        const char* GetName() const;
        using GameObject::Update;
        virtual ~Enemy() = default;
        virtual void Draw(const GameTextures& textures, double elapsed) const;
        void TakeDamage(int damage);
        void TakeDamage(int damage, GridPosition source);
        std::uint64_t GetId() const { return runtime_id; }
        std::uint64_t summon_owner = 0;
        int living_summons = 0;
        bool IsDead() const;
        void ApplySlow(float duration);
        void ApplyBurn(GridPosition source);
        int GetHp() const { return hp; }
        void SetDetectionReduction(int reduction) { detection_reduction = std::max(0, reduction); }
        void OnSnakeEnter(Snake& snake) override;
        virtual EnemyAction Update(const Board& board, const Snake& snake,
                                   const std::vector<Soldier>& detached_soldiers, float delta_time,
                                   const std::vector<GridPosition>& occupied = {});
    private:
        EnemyType type;
        GridPosition home_position;
        int roam_radius = 3;
        float movement_interval = 0.10f;
        float run_remaining = 0.0f;
        float hit_animation_remaining = 0.0f;
        bool HasAnimatedSprite() const;
        float block_animation_remaining = 0.0f;
        int ShieldSkeletonFrame(double elapsed) const;
        int SkullCrabFrame(double elapsed) const;
        int BoneHoundFrame(double elapsed) const;
        int SkeletonArcherFrame(double elapsed) const;
        int GraveZombieFrame(double elapsed) const;
        float movement_elapsed = 0.0f;

        int observation_radius = 1;
        int detection_reduction = 0;
        float slow_remaining = 0.0f;
        float burn_remaining = 0.0f;
        GridPosition burn_source;
        std::vector<GridPosition> visible_attack_zone;

        AttackPhase attack_phase = AttackPhase::Ready;
        float phase_elapsed = 0.0f;
        float prepare_duration = 0.5f;
        float attack_duration = 0.08f;
        float recovery_duration = 1.0f;
        std::vector<GridPosition> pending_target;

        void ChangeAttackPhase(AttackPhase next);
        EnemyAction UpdateAttack(float delta_time);
        bool FindNearestSoldier(const Board& board, const Snake& snake,
                                const std::vector<Soldier>& waiting, GridPosition& target);
        bool CanSee(const Board& board, GridPosition target, int radius) const;
        bool InPatrol(GridPosition cell) const;
        bool SafeStep(const Board& board, const Snake& snake, const std::vector<Soldier>& waiting,
                      const std::vector<GridPosition>& occupied, GridPosition cell) const;
        void Patrol(const Board& board, const Snake& snake, const std::vector<Soldier>& waiting,
                    const std::vector<GridPosition>& occupied, float dt);
        void MoveToward(const Board& board, const Snake& snake, const std::vector<Soldier>& waiting,
                        const std::vector<GridPosition>& occupied, GridPosition target, float dt, bool retreat = false);
        EnemyAction UpdateHound(const Board& board, const Snake& snake, const std::vector<Soldier>& waiting,
                                const std::vector<GridPosition>& occupied, float dt, float movement_time);
        std::uint64_t runtime_id = 0;
        std::uint64_t tracked_soldier_id = 0;
        GridPosition facing = {1, 0};
        GridPosition rush_direction;
        float patrol_elapsed = 0;
        float look_elapsed = 0;
        float look_turn_elapsed = 0;
        bool looking = false;
        bool alerted = false;
        bool escaped = false;
        float escape_remaining = -1;
        int armor_hits = 0;
        float stun_remaining = 0;
        bool counter_triggered = false;
        GridPosition counter_target;
        int spell_cycle = 0;
};
