#pragma once
#include "common.h"
#include "game_textures.h"
#include "room.h"
#include "soldier.h"


class Snake {
    public:
        std::vector<Soldier> body;
        direction snake_move;
        std::size_t max_followers = 20;

        Snake();
        ~Snake();

        Snake(const Snake&) = delete;
        Snake& operator=(const Snake&) = delete;

        void Reset(Room& room);
        void EnterRoom(Room& room);
        void EnterAt(GridPosition position, direction facing);
        void FaceDirection(direction facing);
        void Draw(const GameTextures& textures, double soldier_animation_elapsed, bool moving, const SquadOutline& outline);
        std::vector<Soldier> DetachSoldier(int dead_index);
        bool DetachFollower(std::size_t index, Soldier& detached);
        void ReadInput();

        void Grow(SoldierType type = SoldierType::Basic);
        bool AttachSoldier(const Soldier& soldier);
        bool HasFollowerCapacity() const;
        std::size_t GetFollowerCount() const;

        // void Update();
        bool UpdateMovement(float delta_time, const Board* board = nullptr, bool exits_locked = false);
        void SetMovementInterval(float interval);
        GridPosition GetHeadPosition() const;
        std::vector<Soldier> DamageNode(GridPosition position, int damage);
        bool IsDead() const;
        bool IsInvicible() const;
        void ReduceGhostTime(float delta_time);
    private:
        int fps = 60;

        float movement_interval = 1.0f / 9.0f;  // 9 cells per second
        float movement_elapsed = 0.0f;

        direction queued_direction = dir_right;
        bool has_queued_direction = false;



        int unfold_steps = 0;
        int init_length = 3;

        void MoveSnake();
        
        bool IsUnfolding();
};
