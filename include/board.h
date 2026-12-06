#pragma once
#include "common.h"
#include "game_textures.h"

enum CellType {
    NONE,
    GROUND,
    WALL,
    GAP,
    ENTRANCE,
    DOOR
};

struct BoardCell {
    CellType type = NONE;
    std::string sprite;
    bool raised = false;
};

class Board {
    public:
        Board(int width, int height);
        void Initialize(int width, int height);
        void Reset();
        bool IsInside(GridPosition position) const;
        void Draw(const GameTextures& textures);
        int GetWidth() const;
        int GetHeight() const;

        // implement board cell
        void SetCell(GridPosition position, CellType type, const std::string& sprite = {}, bool raised = false);
        bool AddStair(GridPosition lower, GridPosition upper);
        bool BlocksTerraceCrossing(GridPosition from, GridPosition to) const;
        CellType GetCellType(GridPosition position) const;
        bool IsWalkable(GridPosition position) const;
        bool IsLethal(GridPosition position) const;
        bool IsDoor(GridPosition position) const;
    private:
        std::vector<std::pair<GridPosition, GridPosition>> stairs;
        int width;
        int height;

        // implement Board cell
        std::vector<std::vector<BoardCell>> cells;
};