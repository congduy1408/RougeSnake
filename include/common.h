#pragma once
#include <raylib.h>
#include <raymath.h>
#include <vector>
#include <utility>
#include <iostream>
#include <string>
#include <memory>
#include <algorithm>


const Color darkGreen = {20, 160, 133, 255};
extern int cellsize;
extern int cellcount_width;
extern int cellcount_height;
extern int screenWidth;
extern int screenHeight;
// Keep gameplay and input in logical pixels. Each cell renders at 32 x 32.
constexpr int render_scale = 2;
constexpr int squad_hud_height = 80;
extern float fix_update_time;
// extern float sprite_update_time;

enum direction {
    dir_up,
    dir_down,
    dir_left,
    dir_right
};

enum class DoorSide {
    UP,
    DOWN,
    LEFT,
    RIGHT,
    INVALID
};

enum class AttackPhase { Ready, Prepare, Attack, End };

struct GridPosition
{
    int x = 0;
    int y = 0;

    bool operator==(const GridPosition& other) const
    {
        return x == other.x &&
               y == other.y;
    }

    bool operator!=(const GridPosition& other) const
    {
        return !(*this == other);
    }
};

GridPosition RandomPosition(GridPosition random_range);
bool FixFrameUpdate(int fps, int &frame_counter);
