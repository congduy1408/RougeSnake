#include "include/common.h"
#include "include/snake.h"
#include "include/gamestate.h"
#include "include/board.h"
#include "include/room_template.h"
#include "include/room.h"
#include "include/game_textures.h"
#include "include/item.h"
#define private public
#include "include/game.h"
#undef private
#include <cassert>
#include <cstring>
#include <iostream>

// Drive the production menu handler without a desktop keyboard/window.
static int pressed_key = -1;
extern "C" bool IsKeyPressed(int key) { return pressed_key == key; }
static void Press(game& g, int key) {
    pressed_key = key;
    g.ReadPauseMenuInput();
    pressed_key = -1;
}

int main(int argc, char**) {
    RoomCatalog catalog; assert(catalog.LoadAll("map/map_manifest.json"));
    game g(catalog); assert(g.InitGameObject());
    assert(g.encountered_enemies.size()==1 && g.encountered_enemies[0]==EnemyType::GraveZombie);
    assert(g.SpawnTestEnemy(EnemyType::SkullCrab));
    assert(g.SpawnTestEnemy(EnemyType::SkullCrab));
    assert(g.encountered_enemies.size()==2);
    g.enemies.clear(); assert(g.encountered_enemies.size()==2); // Defeat/cleanup cannot erase discovery.
    assert(g.Transition(DoorSide::RIGHT));
    assert(g.encountered_enemies.size()==2 && g.encountered_enemies[1]==EnemyType::SkullCrab);
    g.InitRoomObject(); assert(g.encountered_enemies.size()==2); // Room reinitialization isn't a new run.
    for (int i=0;i<9;++i) assert(g.SpawnTestEnemy(static_cast<EnemyType>(i)));
    assert(g.encountered_enemies.size()==9);
    g.state.currentScreen=PAUSE_MENU; g.menu_tab=2;
    Press(g,KEY_UP); assert(g.menu_enemy==0);
    for(int i=0;i<20;++i) Press(g,KEY_DOWN);
    assert(g.menu_enemy==8);
    Press(g,KEY_ENTER); assert(g.menu_enemy==8 && g.state.currentScreen==PAUSE_MENU);
    Press(g,KEY_W); assert(g.menu_tab==3);
    Press(g,KEY_Q); assert(g.menu_tab==2 && g.menu_enemy==8);
    const auto position=g.enemies.back()->GetPosition();
    g.FixUpdate(10); assert(g.enemies.back()->GetPosition()==position);
    Press(g,KEY_ESCAPE); assert(g.state.currentScreen==STAGE);
    g.state.currentScreen=PAUSE_MENU; Press(g,KEY_TAB); assert(g.state.currentScreen==STAGE);
    // Empty discovery list supports navigation without indexing underflow.
    g.encountered_enemies.clear(); g.menu_enemy=99; g.menu_tab=2;
    g.state.currentScreen=PAUSE_MENU;
    Press(g,KEY_DOWN); Press(g,KEY_UP); Press(g,KEY_ENTER);
    assert(g.encountered_enemies.empty());
    assert(g.InitGameObject()); assert(g.menu_enemy==0 && g.encountered_enemies.size()==1);
    // Only a successful spawn discovers a type.
    g.enemies.clear();
    for(int x=0;x<g.board.GetWidth();++x) for(int y=0;y<g.board.GetHeight();++y) g.board.SetCell({x,y},WALL);
    assert(!g.SpawnTestEnemy(EnemyType::Necromancer)); assert(g.encountered_enemies.size()==1);
    // Summoned types are discovered through the real fixed-update insertion path.
    assert(g.InitGameObject()); g.state.currentScreen=STAGE;
    g.enemies.clear(); g.detached_soldiers.clear();
    for(int x=0;x<g.board.GetWidth();++x) for(int y=0;y<g.board.GetHeight();++y) g.board.SetCell({x,y},GROUND);
    g.spawn_snake.body[0].position={13,10};
    for(std::size_t i=1;i<g.spawn_snake.body.size();++i) g.spawn_snake.body[i].position={30,20};
    g.spawn_snake.SetMovementInterval(1000);
    g.enemies.push_back(std::make_unique<Enemy>(GridPosition{10,10},EnemyType::Necromancer));
    g.RecordEnemyEncounter(EnemyType::Necromancer);
    // Advance the normal fire/bind/summon cycle; avoid moving the squad.
    for(int i=0;i<800 && g.encountered_enemies.size()<3;++i) {
        for(auto& soldier:g.spawn_snake.body) soldier.ghost_time=10;
        g.FixUpdate(1.f/60);
    }
    assert(std::find(g.encountered_enemies.begin(),g.encountered_enemies.end(),EnemyType::ShieldSkeleton)!=g.encountered_enemies.end());
    if(argc>1) {
        SetConfigFlags(FLAG_WINDOW_HIDDEN);
        InitWindow(640,560,"Enemy menu visual check");
        assert(IsWindowReady());
        auto canvas=LoadRenderTexture(640,560);
        g.state.currentScreen=PAUSE_MENU; g.menu_tab=2;
        g.encountered_enemies.clear();
        for(int i=0;i<9;++i) g.RecordEnemyEncounter(static_cast<EnemyType>(i));
        for(int i=0;i<10;++i) {
            g.menu_enemy=i;
            if(i==9) g.encountered_enemies.clear();
            BeginTextureMode(canvas); ClearBackground(BLACK); g.DrawPauseMenu(); EndTextureMode();
            Image image=LoadImageFromTexture(canvas.texture); ImageFlipVertical(&image);
            assert(ExportImage(image,TextFormat("/tmp/rougesnake-enemy-menu-%d.png",i)));
            UnloadImage(image);
        }
        UnloadRenderTexture(canvas); CloseWindow();
    }
    std::cout << "Enemy menu discovery, navigation, persistence and reset passed\n";
}
