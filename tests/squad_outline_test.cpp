#include "include/snake.h"
#include "include/gamestate.h"
#include "include/enemy.h"
#include "include/item.h"
#include <cassert>
#include <cmath>
#define private public
#include "include/game.h"
#undef private

// Intercept only the GPU boundary. Exercise the real PNG loader and atlas builder.
static std::vector<Image> atlases;
extern "C" Texture2D LoadTexture(const char* path) {
    Image image = LoadImage(path);
    Texture2D sheet{1, image.width, image.height, 1, image.format};
    UnloadImage(image);
    return sheet;
}
extern "C" Texture2D LoadTextureFromImage(Image image) {
    atlases.push_back(ImageCopy(image));
    return {unsigned(atlases.size() + 1), image.width, image.height, 1, image.format};
}
extern "C" void SetTextureFilter(Texture2D, int) {}
extern "C" void UnloadTexture(Texture2D) {}

struct Draw {
    Rectangle src, dest;
    Vector2 origin;
    Color tint;
};
static std::vector<Draw> draws;
extern "C" void DrawTexturePro(Texture2D, Rectangle src, Rectangle dest, Vector2 origin, float, Color tint) {
    draws.push_back({src, dest, origin, tint});
}

// Compare every mask with distance to the nearest visible pixel in that frame.
static void CheckSheet(Image sheet, const char* path, int x0 = 0, int y0 = 0, int w = 64, int h = 64) {
    Image original = LoadImage(path);
    const int pad = SquadOutline::max_thickness;
    const int width = w + 2 * pad, height = h + 2 * pad;
    assert(sheet.width == width * (1 + pad) && sheet.height == height * (original.height / 64));
    for (int f = 0; f < original.height / 64; ++f) {
        std::vector<int> distance(width * height, pad + 1);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
            Color pixel = GetImageColor(original, x0 + x, f * 64 + y0 + y);
            assert(ColorIsEqual(pixel, GetImageColor(sheet, x + pad, f * height + y + pad)));
            if (!pixel.a) continue;
            for (int dy = -pad; dy <= pad; ++dy) for (int dx = -pad; dx <= pad; ++dx) {
                int& d = distance[(y + pad + dy) * width + x + pad + dx];
                d = std::min(d, std::abs(dx) + std::abs(dy));
            }
        }
        for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
            const int d = distance[y * width + x];
            for (int t = 1; t <= pad; ++t) {
                const Color mask = GetImageColor(sheet, t * width + x, f * height + y);
                assert(ColorIsEqual(mask, d > 0 && d <= t ? WHITE : BLANK));
            }
        }
    }
    UnloadImage(original);
}

int main() {
    GameTextures textures;
    assert(textures.LoadAll() && atlases.size() == 4);
    CheckSheet(atlases[0], "sprite/leader.png");
    CheckSheet(atlases[1], "sprite/archer.png");
    CheckSheet(atlases[2], "sprite/mage.png");
    CheckSheet(atlases[3], "sprite/swordsman.png", 15, 14, 26, 29);
    for (auto image : atlases) UnloadImage(image);

    RoomCatalog catalog;
    game g(catalog);
    g.squad_outline.thickness = 5;
    g.detached_soldiers.emplace_back(SoldierType::Basic);
    auto& waiting = g.detached_soldiers.front();
    waiting.hp = 1;
    for (auto facing : {dir_left, dir_right}) {
        waiting.cur_dir = facing;
        draws.clear();
        g.DrawDetachedSoldiers(textures);
        assert(draws.size() == 2);
        const auto& mask = draws.front();
        const auto& sprite = draws.back();
        assert(mask.src.x == 5 * 36 && sprite.src.x == 0);
        assert(mask.src.width == sprite.src.width && mask.src.width == (facing == dir_left ? 36 : -36));
        assert(mask.dest.x == sprite.dest.x && mask.dest.y == sprite.dest.y);
        assert(mask.origin.x == sprite.origin.x && mask.origin.y == sprite.origin.y);
        assert(mask.origin.x == (facing == dir_left ? 21 : 15) * 0.75f && mask.origin.y == 34 * 0.75f);
        assert(ColorIsEqual(mask.tint, g.squad_outline.Tint()) && ColorIsEqual(sprite.tint, RED));
    }
    draws.clear();
    waiting.ghost_time = 0.92f;
    g.DrawDetachedSoldiers(textures);
    assert(draws.empty());
    waiting.ghost_time = 0;
    g.spawn_snake.body.emplace_back();
    g.spawn_snake.body.emplace_back(SoldierType::Mage);
    g.spawn_snake.Draw(textures, 0, false, g.squad_outline);
    assert(draws.size() == 4);
    draws.clear();
    g.squad_outline.color_index = 0;
    g.DrawDetachedSoldiers(textures);
    g.spawn_snake.Draw(textures, 0, false, g.squad_outline);
    assert(draws.size() == 3);
    textures.UnLoadAll();
}
