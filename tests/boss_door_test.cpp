#include "include/common.h"
#include "include/snake.h"
#include "include/gamestate.h"
#include "include/board.h"
#include "include/room_template.h"
#include "include/room.h"
#include "include/game_textures.h"
#include "include/enemy.h"
#include "include/item.h"
#include "include/nlohmann/json.hpp"
#include <fstream>
#include <cassert>
#include <cstdio>
#include <unistd.h>
#define private public
#include "include/game.h"
#undef private
using json=nlohmann::json;
static int pressed=-1;
extern "C" bool IsKeyPressed(int key) { return key==pressed; }
static void Press(game& g,int key) { pressed=key; g.ReadInput(); pressed=-1; }
static std::string TempJson(const json& data) {
    char path[]="/tmp/rougesnake-boss-test-XXXXXX";
    int fd=mkstemp(path); assert(fd>=0); close(fd);
    std::ofstream out(path); out<<data; out.close(); assert(out.good());
    return path;
}
static json DoorMap() {
    json cells=json::array();
    for(int x=0;x<40;++x) for(int y=0;y<30;++y) {
        std::string name=(x==0 || x==39 || y==0 || y==29)?"wall":"ground";
        if(x==20 && y==29) name="entrance";
        if(x==39 && y==15) name="door";
        cells.push_back({{"name",name},{"x",x},{"y",y}});
    }
    json objects=json::array({
        {{"name","guardian_door"},{"x",5},{"y",5},{"required_letters","R"},{"label","R Seal"},{"destination","map/boss_arenas/boss_placeholder.json"}},
        {{"name","final_boss_door"},{"x",8},{"y",5}},
        {{"name","guardian_door"},{"x",10},{"y",5}},
        {{"name","grave_zombie"},{"x",15},{"y",10}},
        {{"name","skeleton_archer"},{"x",18},{"y",10}}});
    return {{"name","Door test room"},{"size",{{"width",40},{"height",30}}},
        {"layers",json::array({{{"name","terrain"},{"cells",cells}},{{"name","objects"},{"cells",objects}}})}};
}
static Item Letter(char letter) {
    for(const auto& item:GetFillerItems()) if(item.letter==letter) return item;
    assert(false); return {};
}
int main(int argc,char**) {
    // Isolate door persistence tests from the separate random generation tests.
    std::ifstream catalog_file("map/map_manifest.json"); json normal_catalog; catalog_file>>normal_catalog;
    normal_catalog["generation"]["guardian_chance"]=0;
    normal_catalog["generation"]["final_chance"]=0;
    const auto normal_manifest=TempJson(normal_catalog);
    RoomCatalog catalog; assert(catalog.LoadAll(normal_manifest)); std::remove(normal_manifest.c_str());
    game g(catalog); assert(g.InitGameObject());
    const auto fixture=TempJson(DoorMap());
    RoomTemplate map; assert(map.LoadFromFile(fixture)); std::remove(fixture.c_str());
    g.boss_doors.clear(); g.saved_door_rooms.clear();
    g.current_room_id=100; g.next_room_id=101;
    g.room_template=map; assert(g.room.Load(map,g.board)); g.InitRoomObject();
    assert(g.boss_doors.size()==3); g.DiscoverBossDoors(); assert(g.boss_doors.size()==3);
    assert(g.boss_doors[0].label=="R Seal" && g.boss_doors[0].required_letters=="R");
    assert(!g.BossDoorReady(g.boss_doors[0]) && g.BossDoorReady(g.boss_doors[2]));
    assert(g.MissingBossLetters(g.boss_doors[1])=="STAR");
    g.inventory.items={Letter('S'),Letter('T'),Letter('A'),Letter('R')};
    assert(g.BossDoorReady(g.boss_doors[1]));
    g.boss_doors[0].required_letters="RR";
    assert(g.MissingBossLetters(g.boss_doors[0])=="R");
    g.inventory.items.push_back(Letter('R')); assert(g.BossDoorReady(g.boss_doors[0]));
    g.boss_doors[0].required_letters="R";
    g.inventory.items={GetFireball()}; g.inventory.items[0].cooldown_remaining=1.5f;
    g.spawn_snake.EnterAt({4,5},dir_right);
    g.state.currentScreen=STAGE;
    g.spawn_snake.body[0].hp=2; g.spawn_snake.body[0].shield_charge=true;
    g.spawn_snake.body[1].attack_disabled_remaining=1.2f;
    g.world_spells.push_back({ItemEffect::LightningChain,{{20,20},{21,20}},.8f});
    g.FixUpdate(.1f); // Touch marker through real movement path.
    assert(g.boss_door_popup && g.state.currentScreen==PAUSE_MENU && g.active_boss_door==0);
    assert(g.boss_popup_choice==1); // Locked entry unavailable; Cancel selected.
    ProjectileSpawn shot; shot.position={5,5}; shot.direction={1,0}; shot.hostile=true;
    g.projectiles.emplace_back(shot);
    const auto projectile_pos=g.projectiles[0].position;
    const auto enemy_pos=g.enemies[0]->GetPosition();
    const float cooldown=g.inventory.items[0].cooldown_remaining;
    const float disabled=g.spawn_snake.body[1].attack_disabled_remaining;
    const float spell_time=g.world_spells[0].remaining;
    g.FixUpdate(10);
    assert(g.spawn_snake.body[0].hp==2 && g.spawn_snake.body[0].shield_charge);
    assert(g.projectiles[0].position.x==projectile_pos.x && g.projectiles[0].position.y==projectile_pos.y);
    assert(g.enemies[0]->GetPosition()==enemy_pos && g.inventory.items[0].cooldown_remaining==cooldown);
    assert(g.spawn_snake.body[1].attack_disabled_remaining==disabled && g.world_spells[0].remaining==spell_time);
    assert(!g.EnterBossDoor(0) && g.current_room_id==100);
    Press(g,KEY_LEFT); assert(g.boss_popup_choice==1);
    g.projectiles.clear(); Press(g,KEY_ESCAPE);
    assert(g.state.currentScreen==STAGE && g.spawn_snake.snake_move==dir_left);
    g.FixUpdate(0); assert(!g.boss_door_popup); // No immediate re-open on cancel.
    g.FixUpdate(.1f); assert(g.spawn_snake.GetHeadPosition()==GridPosition({4,5}));
    g.enemies[0]->TakeDamage(3); g.enemies[1]->TakeDamage(1);
    const auto survivor_id=g.enemies[1]->GetId();
    g.healing_shard_active=false;
    g.detached_soldiers.emplace_back();
    g.ground_items.push_back({Letter('A'),{12,12},false});
    g.inventory.items.push_back(Letter('R'));
    const auto leader_id=g.spawn_snake.body[0].runtime_id;
    const auto member_id=g.spawn_snake.body[1].runtime_id;
    g.spawn_snake.body[0].position={5,5}; g.FixUpdate(0);
    assert(g.boss_door_popup && g.boss_popup_choice==0);
    // Confirm entry rechecks carried letters rather than trusting the earlier popup state.
    g.inventory.items.pop_back(); Press(g,KEY_ENTER);
    assert(g.current_room_id==100 && g.boss_door_popup);
    g.inventory.items.push_back(Letter('R'));
    // A failed destination load is transactional and leaves the popup paused.
    g.boss_doors[0].destination="/tmp/rougesnake-boss-missing-file.json";
    Press(g,KEY_ENTER);
    assert(g.boss_door_popup && g.current_room_id==100 && g.enemies.size()==2 && !g.boss_feedback.empty());
    g.boss_doors[0].destination="map/boss_arenas/boss_placeholder.json";
    const auto inventory_count=g.inventory.items.size();
    Press(g,KEY_ENTER);
    assert(g.in_boss_room && g.current_room_id==101 && g.state.currentScreen==STAGE && !g.boss_door_popup);
    assert(g.inventory.items.size()==inventory_count && g.inventory.items[0].cooldown_remaining==cooldown-.1f);
    assert(g.detached_soldiers.empty() && g.ground_items.empty() && g.world_spells.empty() && g.projectiles.empty());
    assert(g.enemies.empty() && !g.healing_shard_active && g.saved_door_rooms.size()==1);
    assert(g.spawn_snake.body[0].runtime_id==leader_id && g.spawn_snake.body[1].runtime_id==member_id);
    assert(g.spawn_snake.body[0].hp==2 && g.spawn_snake.body[0].shield_charge);
    // Travel to a now-locked door is still allowed; it doesn't enter the boss fight.
    g.inventory.items.pop_back(); assert(!g.BossDoorReady(g.boss_doors[0]));
    g.state.currentScreen=PAUSE_MENU; g.menu_tab=3; g.menu_boss_door=0;
    Press(g,KEY_ENTER);
    assert(g.current_room_id==100 && !g.in_boss_room && g.state.currentScreen==STAGE);
    const auto landing=g.spawn_snake.GetHeadPosition();
    assert(std::abs(landing.x-5)+std::abs(landing.y-5)==1);
    assert(g.board.GetCellType(landing)==GROUND && landing!=GridPosition({5,5}));
    assert(g.enemies.size()==1 && g.enemies[0]->GetId()==survivor_id && !g.healing_shard_active);
    g.enemies[0]->TakeDamage(1); assert(!g.enemies[0]->IsDead()); // Restored at 2 HP, not fresh 3.
    g.enemies[0]->TakeDamage(1); assert(g.enemies[0]->IsDead());
    assert(!g.TravelToBossDoor(0)); // Already in room; don't repeatedly reset entry protection.
    assert(g.Transition(DoorSide::RIGHT));
    assert(g.TravelToBossDoor(0)); assert(g.enemies.empty() && !g.healing_shard_active);
    // Distinct instances of the same template have distinct registry IDs.
    assert(g.Transition(DoorSide::RIGHT));
    g.room_template=map; assert(g.room.Load(map,g.board)); g.InitRoomObject();
    assert(g.boss_doors.size()==6);
    // Saving this new door room may reallocate snapshots while returning to the old one.
    assert(g.TravelToBossDoor(0)); assert(g.current_room_id==100);
    assert(g.saved_door_rooms.size()==2);
    // No valid landing must leave current room and collections intact.
    assert(g.Transition(DoorSide::RIGHT));
    const auto current=g.current_room_id;
    const Board saved_board=g.saved_door_rooms[0].board;
    g.saved_door_rooms[0].board.Initialize(40,30);
    assert(!g.TravelToBossDoor(0) && g.current_room_id==current);
    g.saved_door_rooms[0].board=saved_board;
    assert(g.TravelToBossDoor(0));
    // A consumed shard stays consumed; an untouched one preserves its exact position.
    g.healing_shard_active=true; g.healing_shard_position={11,12};
    assert(g.Transition(DoorSide::RIGHT)); assert(g.TravelToBossDoor(0));
    assert(g.healing_shard_active && g.healing_shard_position==GridPosition({11,12}));
    // Standalone edge markers work without an underlying ground tile.
    auto standalone=DoorMap();
    standalone["layers"][0]["cells"][5]["name"]="guardian_door";
    standalone["layers"][1]["cells"].erase(standalone["layers"][1]["cells"].begin());
    const auto standalone_path=TempJson(standalone);
    RoomTemplate standalone_template; assert(standalone_template.LoadFromFile(standalone_path));
    std::remove(standalone_path.c_str());
    Room standalone_room; Board standalone_board(40,30);
    assert(standalone_room.Load(standalone_template,standalone_board));
    assert(standalone_board.GetCellType({0,5})==GROUND);
    game edge(catalog); assert(edge.InitGameObject());
    edge.boss_doors.clear(); edge.room_template=standalone_template;
    assert(edge.room.Load(standalone_template,edge.board)); edge.InitRoomObject();
    edge.spawn_snake.EnterAt({1,5},dir_left); edge.state.currentScreen=STAGE;
    edge.FixUpdate(.1f); assert(edge.boss_door_popup && edge.spawn_snake.GetHeadPosition()==GridPosition({0,5}));
    Press(edge,KEY_ESCAPE); edge.FixUpdate(.1f);
    assert(edge.state.currentScreen==STAGE && edge.spawn_snake.GetHeadPosition()==GridPosition({1,5}));
    // Don't allow entry into the placeholder if returning would trap the squad.
    edge.spawn_snake.body[0].position={0,5};
    edge.suppress_boss_contact=false; edge.FixUpdate(0);
    assert(edge.boss_door_popup);
    for(int x=0;x<40;++x) for(int y=0;y<30;++y) edge.board.SetCell({x,y},WALL);
    assert(!edge.EnterBossDoor(edge.active_boss_door) && !edge.in_boss_room && edge.boss_door_popup);
    // Invalid boss overlap causes a failed transition without mutating the active room.
    auto invalid=DoorMap(); invalid["layers"][0]["cells"][5*30+5]["name"]="gap";
    const auto invalid_path=TempJson(invalid);
    json manifest={{"room_left",{invalid_path}},{"room_right",{invalid_path}},
                   {"room_up",{invalid_path}},{"room_down",{invalid_path}}};
    const auto manifest_path=TempJson(manifest);
    RoomCatalog bad_catalog; assert(bad_catalog.LoadAll(manifest_path));
    game safe(bad_catalog); assert(safe.InitGameObject());
    const auto old_id=safe.current_room_id; const auto old_cell=safe.board.GetCellType({5,5});
    assert(!safe.Transition(DoorSide::RIGHT));
    assert(safe.current_room_id==old_id && safe.board.GetCellType({5,5})==old_cell);
    std::remove(invalid_path.c_str()); std::remove(manifest_path.c_str());
    // Final door performs the complete cipher check on entry and consumes no items.
    g.spawn_snake.body[0].position={8,5}; g.suppress_boss_contact=false;
    g.inventory.items.clear(); g.state.currentScreen=STAGE; g.FixUpdate(0);
    assert(g.boss_door_popup && g.active_boss_door==1 && !g.EnterBossDoor(1));
    g.inventory.items={Letter('S'),Letter('T'),Letter('A'),Letter('R')};
    assert(g.EnterBossDoor(1) && g.in_boss_room && g.inventory.items.size()==4);
    assert(g.TravelToBossDoor(1) && g.current_room_id==100);
    // Travel selection is bounded and kept while switching tabs.
    g.state.currentScreen=PAUSE_MENU; g.menu_tab=3;
    for(int i=0;i<20;++i) Press(g,KEY_DOWN);
    assert(g.menu_boss_door==g.boss_doors.size()-1);
    Press(g,KEY_Q); assert(g.menu_tab==2);
    Press(g,KEY_W); assert(g.menu_tab==3 && g.menu_boss_door==g.boss_doors.size()-1);
    if(argc>1) {
        SetConfigFlags(FLAG_WINDOW_HIDDEN); InitWindow(640,560,"Boss door UI check"); assert(IsWindowReady());
        auto canvas=LoadRenderTexture(640,560);
        g.inventory.items.clear(); g.active_boss_door=0; g.boss_popup_choice=1; g.boss_feedback.clear();
        const auto discovered=g.boss_doors;
        for(int i=0;i<6;++i) {
            if(i==1) {g.inventory.items={Letter('R')}; g.boss_popup_choice=0;}
            if(i==3) g.boss_doors.clear();
            if(i==4) {g.boss_doors=discovered; g.active_boss_door=1; g.boss_popup_choice=1;}
            if(i==5) {
                for(int n=0;n<4;++n) {
                    auto door=discovered[0]; door.label="Long guardian door display name "+std::to_string(n);
                    g.boss_doors.push_back(door);
                }
            }
            BeginTextureMode(canvas); ClearBackground(BLACK);
            if(i<2 || i==4) g.DrawBossDoorPopup();
            else {g.state.currentScreen=PAUSE_MENU; g.menu_tab=3; g.menu_boss_door=i==5?g.boss_doors.size()-1:1; g.DrawPauseMenu();}
            EndTextureMode(); Image image=LoadImageFromTexture(canvas.texture); ImageFlipVertical(&image);
            assert(ExportImage(image,TextFormat("/tmp/rougesnake-boss-ui-%d.png",i))); UnloadImage(image);
        }
        UnloadRenderTexture(canvas); CloseWindow();
    }
    assert(g.InitGameObject()); assert(g.saved_door_rooms.empty() && !g.in_boss_room && !g.boss_door_popup);
    // Authored initial markers are rediscovered on a new run; fixtures were not written to real maps.
    for(const auto& door:g.boss_doors) assert(door.room_id==1);
    std::cout<<"Boss doors, pause, locks, entry, snapshots, travel and failure checks passed\n";
}
