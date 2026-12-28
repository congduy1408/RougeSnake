#pragma once
#include "include/common.h"
#include "include/snake.h"
#include "include/gamestate.h"
#include "include/board.h"
#include "include/room_template.h"
#include "include/room.h"
#include "include/game_textures.h"
#include "include/enemy.h"
#include "include/soldier.h"
#include "include/item.h"

// Natural recruitment tuning; terrain and skill bonuses feed the chance calculation.
struct RecruitSpawnSettings {
    float interval = 5.0f;
    float base_chance = 0.5f;
    float skill_multiplier = 1.0f;
    std::size_t max_waiting = 2;
    std::vector<std::pair<SoldierType, int>> type_weights = {
        {SoldierType::Basic, 50}, {SoldierType::Veteran, 20},
        {SoldierType::Archer, 20}, {SoldierType::Mage, 10}
    };
};

struct WorldSpell {
    ItemEffect effect;
    std::vector<GridPosition> cells;
    float remaining;
    float attack_elapsed = 0;
};

struct BossDoor {
    std::uint64_t room_id;
    GridPosition position;
    bool final_door;
    std::string label;
    std::string required_letters;
    std::string destination;
};

// Only rooms with discovered boss doors are retained, not the whole exploration graph.
struct SavedDoorRoom {
    std::uint64_t room_id;
    RoomTemplate room_template;
    Room room;
    Board board{cellcount_width, cellcount_height};
    std::vector<Enemy> enemies;
    bool healing_shard_active;
    GridPosition healing_shard_position;
    float recruit_spawn_elapsed;
    bool boss_room;
};

class game {
    private:
        const RoomCatalog& room_catalog;
        int exploration_rooms_visited = 1;
        int last_guardian_room = -1;
        std::vector<std::string> discovered_guardian_encounters;
        bool final_door_discovered = false;
        std::uint64_t current_room_id = 1;
        std::uint64_t next_room_id = 2;
        std::vector<BossDoor> boss_doors;
        std::vector<SavedDoorRoom> saved_door_rooms;
        std::size_t menu_boss_door = 0;
        std::size_t active_boss_door = 0;
        bool boss_door_popup = false;
        bool suppress_boss_contact = false;
        GridPosition last_boss_contact;
        bool in_boss_room = false;
        int boss_popup_choice = 1;
        std::string boss_feedback;
        void DiscoverBossDoors();
        void SaveDoorRoom();
        std::string BossRequiredLetters(const BossDoor& door) const;
        std::string MissingBossLetters(const BossDoor& door) const;
        bool BossDoorReady(const BossDoor& door) const;
        bool OpenBossDoorAtHead();
        void CloseBossDoorPopup();
        bool EnterBossDoor(std::size_t index);
        bool TravelToBossDoor(std::size_t index);
        void ReadBossDoorPopupInput();
        void DrawBossDoors() const;
        void DrawBossDoorPopup() const;
        void DrawBossTravelMenu() const;
        DoorSide GetOppositeSide(DoorSide side);
        void ProcessEnemyAttack(const EnemyAction& action);
        void UpdateSoldierStatuses(float dt);
        bool MovementLocked() const;
        void ProcessSoldierAttack(const SoldierAction& action);
        void SpawnProjectiles(const std::vector<ProjectileSpawn>& spawns);
        bool SpawnTestEnemy(EnemyType type = EnemyType::SkeletonArcher);
        void UpdateProjectiles(float delta_time);
        bool BlocksProjectile(GridPosition cell) const;
        bool DamageEnemyAt(GridPosition cell, int damage, float slow_duration = 0, GridPosition origin = {});
        void DrawSoldierAttacks() const;
        void DrawSquadHud() const;
        void DamageDetachedSoldier(GridPosition position, int damage);
        void ReduceDetachedGhostTime(float delta_time);
        void DrawDetachedSoldiers(const GameTextures& textures) const;
        float camera_zoom = 2.0f;
        double soldier_animation_elapsed = 0.0;
        void HandleSoldierRescue();
        bool HasLivingEnemies() const;
        void UpdateRecruitSpawning(float delta_time);
        bool FindRecruitSpawnCell(GridPosition& cell) const;
        float GetRecruitSpawnChance(GridPosition cell) const;
        float recruit_spawn_elapsed = 0.0f;
        bool restart_failed = false;
        int menu_tab = 0;
        SquadOutline squad_outline;
        bool editing_outline_thickness = false;
        std::size_t selected_soldier = 0;
        bool soldier_actions = false;
        bool confirm_detach = false;
        int selected_action = 0; // 0: Detach, 1: Heal.
        int healing_shards = 0;
        GridPosition healing_shard_position;
        bool healing_shard_active = false;
        void SpawnHealingShard();
        void CollectHealingShard();
        bool HealSoldier(std::size_t index);
        void ReadPauseMenuInput();
        void DrawPauseMenu(const GameTextures* textures = nullptr) const;
        void DrawEnemyMenu() const;
        void RecordEnemyEncounter(EnemyType type);
        std::vector<EnemyType> encountered_enemies;
        std::size_t menu_enemy = 0;
        void CollectCombatItem();
        void UpdateGroundItemCooldowns(float delta_time);
        void SpawnTestItem(ItemCategory category = ItemCategory::Filler);
        void UseLeaderItem();
        float item_feedback_time = 0.0f;
        std::string item_feedback;
        std::size_t menu_item = 0;
        int test_enemy_sequence = 0;
        int test_item_sequence = 0;
        int test_spell_sequence = 0;
        int test_aura_sequence = 0;
        std::vector<WorldSpell> world_spells;
        bool CastSpell(ItemEffect effect);
        GridPosition LeaderAim() const;
        int LeaderSpellDamage() const;
        bool SpellBlocksEnemy(GridPosition cell) const;
        void UpdateSpellTimers(float delta_time);
        void UpdateBloomAttacks(float delta_time);
        void DrawSpellEffects() const;
    public:
        gamestate state;

        Board board{cellcount_width, cellcount_height};
        
        Snake spawn_snake;
        RoomTemplate room_template;
        Room room;
        std::vector<std::unique_ptr<Enemy>> enemies;
        std::vector<Soldier> detached_soldiers;
        std::vector<Projectile> projectiles;
        LeaderInventory inventory;
        std::vector<GroundItem> ground_items;

        RecruitSpawnSettings recruit_spawn;

        game(const RoomCatalog& catalog);
        bool InitGameObject();
        void InitRoomObject();
        bool Transition(DoorSide side);
        void Draw(const GameTextures& textures);
        void ReadInput();
        void FixUpdate(float interval);

        // bool SnakeCollision(const Snake& snake, const GameObject& object) const;
        
        void CleanupDeadEnemies();
};
