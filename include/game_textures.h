#pragma once
#include "common.h"
#include <array>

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
        Rectangle GetSpriteRect(SpriteID id) const;
        void DrawSoldier(const Soldier& soldier, Color tint, double elapsed, bool moving) const;
    private:
        void DrawArcher(const Soldier& soldier, Color tint, double elapsed, bool moving) const;
        void DrawSwordsman(const Soldier& soldier, Color tint, double elapsed, bool moving) const;
        Texture2D gametexture{};
        std::array<Texture2D, 6> archer_sheets{};
        Texture2D swordsman_sheet{};

};
