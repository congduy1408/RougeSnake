#pragma once
#include "common.h"

struct Soldier;

struct SquadOutline {
    static constexpr int color_count = 6;
    static constexpr int max_thickness = 5;
    int color_index = 2; // Mint
    int thickness = 1;   // Source sprite pixels

    Color Tint() const;
    const char* ColorName() const;
};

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
        void DrawShieldSkeleton(GridPosition position, int frame, bool face_left, bool shielded) const;
        void DrawSkullCrab(GridPosition position, int frame, GridPosition facing) const;
        void DrawBoneHound(GridPosition position, int frame, bool face_left) const;
        void DrawSkeletonArcher(GridPosition position, int frame, bool face_left) const;
        void DrawUndead(GridPosition position, int frame, bool face_left) const;
        void DrawOutlinePreview(Vector2 feet, float pixel_scale, const SquadOutline& outline) const;
        void DrawLeader(const Soldier& leader, Color tint, double elapsed, bool moving, const SquadOutline& outline) const;
        void DrawSoldier(const Soldier& soldier, Color tint, double elapsed, bool moving, const SquadOutline& outline) const;
    private:
        void DrawRangedSoldier(const Soldier& soldier, Color tint, double elapsed, bool moving, const SquadOutline& outline) const;
        void DrawSwordsman(const Soldier& soldier, Color tint, double elapsed, bool moving, const SquadOutline& outline) const;
        Texture2D gametexture{};
        Texture2D map_texture{};
        Texture2D shielded_sheet{};
        Texture2D unshielded_sheet{};
        Texture2D skull_crab_sheet{};
        Texture2D bone_hound_sheet{};
        Texture2D skeleton_archer_sheet{};
        Texture2D undead_sheet{};
        Texture2D leader_sheet{};
        Texture2D archer_sheet{};
        Texture2D mage_sheet{};
        Texture2D swordsman_sheet{};

};
