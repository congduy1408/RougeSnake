#include "include/common.h"
#include "include/snake.h"
#include "include/gamestate.h"
#include "include/board.h"
#include "include/room_template.h"
#include "include/room.h"
#include "include/game_textures.h"
#include "include/enemy.h"
#include "include/item.h"
#include <cassert>
#include <cstring>
#define private public
#include "include/game.h"
#undef private

static int pressed_key = -1;
extern "C" bool IsKeyPressed(int key) { return pressed_key == key; }
static void Press(game& g, int key) {
    pressed_key = key;
    g.ReadInput();
    pressed_key = -1;
}

int main() {
    RoomCatalog catalog;
    assert(catalog.LoadAll("map/map_manifest.json"));
    game g(catalog);
    assert(g.InitGameObject());
    g.state.currentScreen = STAGE;
    Press(g, KEY_TAB);
    assert(g.state.currentScreen == PAUSE_MENU && g.menu_tab == 0);
    Press(g, KEY_Q);
    assert(g.menu_tab == 4);
    const auto& outline = g.squad_outline;
    assert(std::strcmp(outline.ColorName(), "Mint") == 0 && outline.thickness == 1);

    Press(g, KEY_LEFT);
    Press(g, KEY_LEFT);
    assert(outline.Tint().a == 0 && std::strcmp(outline.ColorName(), "Off") == 0);
    Press(g, KEY_LEFT);
    assert(outline.color_index == SquadOutline::color_count - 1 && outline.Tint().a == 255);
    Press(g, KEY_RIGHT);
    assert(outline.color_index == 0);
    Press(g, KEY_RIGHT);
    assert(std::strcmp(outline.ColorName(), "White") == 0);

    Press(g, KEY_DOWN);
    Press(g, KEY_LEFT);
    assert(outline.thickness == 1);
    for (int width = 2; width <= 5; ++width) {
        Press(g, KEY_RIGHT);
        assert(outline.thickness == width);
    }
    Press(g, KEY_RIGHT);
    assert(outline.thickness == 5 && outline.color_index == 1);
    Press(g, KEY_LEFT);
    Press(g, KEY_UP);
    Press(g, KEY_RIGHT);
    Press(g, KEY_RIGHT);
    assert(outline.thickness == 4 && outline.color_index == 3);

    // The menu stays paused until the player resumes, even after a tab change.
    const auto head = g.spawn_snake.GetHeadPosition();
    g.FixUpdate(1.0f);
    assert(g.spawn_snake.GetHeadPosition() == head);
    Press(g, KEY_Q);
    assert(g.menu_tab == 3);
    Press(g, KEY_W);
    assert(g.menu_tab == 4);
    Press(g, KEY_W);
    assert(g.menu_tab == 0 && g.state.currentScreen == PAUSE_MENU);
    Press(g, KEY_Q);
    Press(g, KEY_ENTER);
    assert(g.state.currentScreen == STAGE);
    assert(g.InitGameObject());
    assert(outline.thickness == 4 && outline.color_index == 3);
}
