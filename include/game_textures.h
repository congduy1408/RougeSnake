#pragma once
#include "common.h"

struct Soldier;

enum class SpriteID {
    SNAKE_HEAD,
    SNAKE_BODY,
    SNAKE_TAIL,
    SNAKE_TURN,
    FOOD,
    GROUND,
    WALL,
    GAP,
    ENTRANCE,
    DOOR
};

class GameTextures {
    public:
        bool LoadAll();
        void UnLoadAll();

        const Texture2D& GetTexture() const;
        const Texture2D& GetMapTexture() const { return map_texture; }
        Rectangle GetSpriteRect(SpriteID id) const;
        void DrawBoneHound(GridPosition position, int frame, bool face_left) const;
        void DrawSkeletonArcher(GridPosition position, int frame, bool face_left) const;
        void DrawUndead(GridPosition position, int frame, bool face_left) const;
        void DrawLeader(const Soldier& leader, Color tint, double elapsed, bool moving) const;
        void DrawSoldier(const Soldier& soldier, Color tint, double elapsed, bool moving) const;
    private:
        void DrawRangedSoldier(const Soldier& soldier, Color tint, double elapsed, bool moving) const;
        void DrawSwordsman(const Soldier& soldier, Color tint, double elapsed, bool moving) const;
        Texture2D gametexture{};
        Texture2D map_texture{};
        Texture2D bone_hound_sheet{};
        Texture2D skeleton_archer_sheet{};
        Texture2D undead_sheet{};
        Texture2D leader_sheet{};
        Texture2D archer_sheet{};
        Texture2D mage_sheet{};
        Texture2D swordsman_sheet{};

};
