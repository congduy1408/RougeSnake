#include "include/board.h"

Board::Board(int board_width, int board_height)
    :width(board_width),
    height(board_height) {
        Reset();
    }

void Board::Initialize(int init_width, int init_height) {
    stairs.clear();
    width = init_width;
    height = init_height;
    cells = std::vector<std::vector<BoardCell>> (width, std::vector<BoardCell>(height));
}

void Board::Reset() {
    Initialize(cellcount_width, cellcount_height);
}

namespace {
enum class WallArt { Fallback, Left, Right, BottomLeft, BottomRight, Top, Bottom };

WallArt WallSprite(const Board& board, GridPosition pos, const std::string& key) {
    if (key == "wall_edge_w" || key == "wall_corner_nw") return WallArt::Left;
    if (key == "wall_edge_e" || key == "wall_corner_ne") return WallArt::Right;
    if (key == "wall_corner_sw") return WallArt::BottomLeft;
    if (key == "wall_corner_se") return WallArt::BottomRight;
    if (key == "wall_edge_n") return WallArt::Top;
    if (key == "wall_edge_s") return WallArt::Bottom;

    // Infer the room perimeter for older maps and thin wall strips exported by Room Maker.
    const bool left = pos.x == 0;
    const bool right = pos.x == board.GetWidth() - 1;
    const bool top = pos.y == 0;
    const bool bottom = pos.y == board.GetHeight() - 1;
    if (bottom && left) return WallArt::BottomLeft;
    if (bottom && right) return WallArt::BottomRight;
    if (bottom) return WallArt::Bottom;
    if (left) return WallArt::Left;
    if (right) return WallArt::Right;
    if (top) return WallArt::Top;
    if (!key.empty()) return WallArt::Fallback;

    const bool north = board.GetCellType({pos.x, pos.y - 1}) != WALL;
    const bool south = board.GetCellType({pos.x, pos.y + 1}) != WALL;
    const bool west = board.GetCellType({pos.x - 1, pos.y}) != WALL;
    const bool east = board.GetCellType({pos.x + 1, pos.y}) != WALL;
    if (west && !east && !(north && south)) return south ? WallArt::BottomLeft : WallArt::Left;
    if (east && !west && !(north && south)) return south ? WallArt::BottomRight : WallArt::Right;
    if (north && !south && !east && !west) return WallArt::Top;
    if (south && !north && !east && !west) return WallArt::Bottom;
    return WallArt::Fallback;
}

bool AlternateTile(int x, int y) {
    // A coordinate hash varies the tiles without flicker or changing gameplay's RNG.
    unsigned hash = static_cast<unsigned>(x) * 0x9e3779b9u ^ static_cast<unsigned>(y) * 0x85ebca6bu;
    hash ^= hash >> 16;
    hash *= 0x7feb352du;
    return ((hash ^ (hash >> 15)) & 1u) != 0;
}
void DrawTerrace(Texture2D texture, const std::string& key, Rectangle destination, bool alternate) {
    constexpr float size = 16;
    Rectangle source{48, alternate ? 16.0f : 0.0f, size, size};
    float rotation = 0;
    const auto direction = key.substr(key.find_last_of('_') + 1);
    if (key.compare(0, 15, "terrace_corner_") == 0) {
        source = {32, 0, size, size}; // Authored northwest.
        if (direction == "ne") rotation = 90;
        else if (direction == "se") rotation = 180;
        else if (direction == "sw") rotation = 270;
    } else if (key.compare(0, 13, "terrace_edge_") == 0) {
        source = {32, 16, size, size}; // Authored west.
        const char edge = key[13];
        if (edge == 'n') rotation = 90;
        else if (edge == 'e') rotation = 180;
        else if (edge == 's') rotation = 270;
    } else if (key.compare(0, 14, "terrace_stair_") == 0) {
        source = {32, 32, size, size}; // Authored north.
        const char edge = key[14];
        if (edge == 'e') rotation = 90;
        else if (edge == 's') rotation = 180;
        else if (edge == 'w') rotation = 270;
    }
    const Vector2 origin{destination.width / 2, destination.height / 2};
    destination.x += origin.x;
    destination.y += origin.y;
    DrawTexturePro(texture, source, destination, origin, rotation, WHITE);
}

}

void Board::Draw(const GameTextures& textures) {
    constexpr float tile_size = 16.0f;
    for (int x = 0; x < width; ++x) {
        for (int y = 0; y < height; ++y) {
            const auto& cell = cells[x][y];
            const Texture2D* texture = &textures.GetTexture();
            Rectangle source{};
            float rotation = 0;
            switch (cell.type) {
                case GROUND:
                    texture = &textures.GetMapTexture();
                    source = {16, AlternateTile(x, y) ? 32.0f : 16.0f, tile_size, tile_size};
                    break;
                case WALL: {
                    const auto art = WallSprite(*this, {x, y}, cell.sprite);
                    if (art == WallArt::Fallback) {
                        source = textures.GetSpriteRect(SpriteID::WALL);
                        break;
                    }
                    texture = &textures.GetMapTexture();
                    if (art == WallArt::Bottom) {
                        source = {0, 16, tile_size, tile_size};
                        rotation = 270; // Rotate the west edge to face south.
                        break;
                    }
                    const bool flipped = art == WallArt::Right || art == WallArt::BottomRight;
                    const bool bottom = art == WallArt::BottomLeft || art == WallArt::BottomRight;
                    const float row = bottom ? 32.0f : (AlternateTile(x, y) ? 16.0f : 0.0f);
                    source = art == WallArt::Top
                        ? Rectangle{16, 0, tile_size, tile_size}
                        : Rectangle{0, row, flipped ? -tile_size : tile_size, tile_size};
                    break;
                }
                case GAP:
                    texture = &textures.GetMapTexture();
                    source = {48, 32, tile_size, tile_size};
                    break;
                case ENTRANCE: source = textures.GetSpriteRect(SpriteID::ENTRANCE); break;
                case DOOR: source = textures.GetSpriteRect(SpriteID::DOOR); break;
                case NONE: continue;
            }
            const Rectangle destination = {float(x * cellsize), float(y * cellsize),
                                           float(cellsize), float(cellsize)};
            if (rotation != 0) {
                const Vector2 center{destination.width / 2, destination.height / 2};
                const Rectangle rotated_destination{destination.x + center.x, destination.y + center.y,
                                                    destination.width, destination.height};
                DrawTexturePro(*texture, source, rotated_destination, center, rotation, WHITE);
            } else {
                DrawTexturePro(*texture, source, destination, {}, 0, WHITE);
            }
            if (cell.type == GROUND && cell.elevation > 0) {
                // Older rooms exported edges on both sides of a height change.
                // Only the higher tile owns the cliff face.
                std::string key = cell.sprite;
                if (key.compare(0, 14, "terrace_stair_") != 0) {
                    const auto drops = [&](GridPosition neighbor) {
                        return !IsInside(neighbor) ||
                            cells[neighbor.x][neighbor.y].elevation < cell.elevation;
                    };
                    std::string sides;
                    if (drops({x, y - 1})) sides += 'n';
                    if (drops({x, y + 1})) sides += 's';
                    if (drops({x + 1, y})) sides += 'e';
                    if (drops({x - 1, y})) sides += 'w';
                    if (sides.empty()) key = "terrace_center";
                    else if (sides == "ne" || sides == "nw" || sides == "se" || sides == "sw")
                        key = "terrace_corner_" + sides;
                    else key = "terrace_edge_" + sides;
                }
                DrawTerrace(*texture, key, destination, AlternateTile(x, y));
            }
        }
    }
}

bool Board::IsInside(GridPosition position) const {
    return position.x >= 0 &&
        position.x < width &&
        position.y >= 0 &&
        position.y < height;
}

int Board::GetHeight() const {
    return height;
}

int Board::GetWidth() const {
    return width;
}

void Board::SetCell(GridPosition position, CellType type, const std::string& sprite, int elevation) {
    if (!IsInside(position)) {
        return;
    }
    if (cells[position.x][position.y].type == ENTRANCE) return;
    if (cells[position.x][position.y].type == DOOR) return;
    cells[position.x][position.y] = {type, sprite, elevation};
}

bool Board::AddStair(GridPosition lower, GridPosition upper) {
    if (GetCellType(lower) != GROUND || GetCellType(upper) != GROUND ||
        cells[upper.x][upper.y].elevation - 1 != cells[lower.x][lower.y].elevation ||
        std::abs(lower.x - upper.x) + std::abs(lower.y - upper.y) != 1) return false;
    stairs.emplace_back(lower, upper);
    return true;
}

bool Board::BlocksTerraceCrossing(GridPosition from, GridPosition to) const {
    const auto is_floor = [](CellType type) { return type == GROUND || type == DOOR; };
    if (!is_floor(GetCellType(from)) || !is_floor(GetCellType(to))) return false;
    if (cells[from.x][from.y].elevation == cells[to.x][to.y].elevation) return false;
    return std::none_of(stairs.begin(), stairs.end(), [&](const auto& stair) {
        return (stair.first == from && stair.second == to) ||
               (stair.first == to && stair.second == from);
    });
}

CellType Board::GetCellType(GridPosition position) const {
    if (!IsInside(position)) {
        return NONE;
    }
    return cells[position.x][position.y].type;
}

bool Board::IsWalkable(GridPosition position) const {
    CellType _type = GetCellType(position);
    switch(_type) {
        case NONE:
            return  false;
        case GROUND:
            return true;
        case WALL:
            return false;
        case GAP:
            return true;
        case ENTRANCE:
            return false;
        case DOOR:
            return true;
        default:
            return false;
    }
}

bool Board::IsLethal(GridPosition position) const {
    CellType _type = GetCellType(position);
    switch(_type) {
        case NONE:
            return  false;
        case GROUND:
            return false;
        case WALL:
            return false;
        case GAP:
            return true;
        case ENTRANCE:
            return false;
        case DOOR:
            return false;
        default:
            return false;
    }
}
bool Board::IsDoor(GridPosition position) const {
    CellType _type = GetCellType(position);
    switch(_type) {
        case NONE:
            return  false;
        case GROUND:
            return false;
        case WALL:
            return false;
        case GAP:
            return false;
        case ENTRANCE:
            return false;
        case DOOR:
            return true;
        default:
            return false;
    }
}
