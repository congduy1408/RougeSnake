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
using Kind=ExplorationRoomKind;
static std::string Temp(const json& data) {
    char path[]="/tmp/rougesnake-generation-XXXXXX";
    int fd=mkstemp(path); assert(fd>=0); close(fd);
    std::ofstream out(path); out<<data; out.close(); assert(out.good());
    return path;
}
static RoomCatalog Catalog(const json& data) {
    RoomCatalog c; const auto path=Temp(data); assert(c.LoadAll(path)); std::remove(path.c_str()); return c;
}
static json Read(const char* path) {std::ifstream in(path); json data; in>>data; return data;}
static void SetSettings(json& m,int guardian_min,float guardian_chance,int gap,int final_min,float final_chance) {
    m["generation"]={{"guardian_min_rooms",guardian_min},{"guardian_chance",guardian_chance},
        {"guardian_min_spacing",gap},{"final_min_rooms",final_min},{"final_chance",final_chance}};
}
int main() {
    const auto manifest=Read("map/map_manifest.json");
    auto c=Catalog(manifest);
    assert(c.GetGenerationSettings().guardian_min_rooms==5 && c.GetGenerationSettings().final_min_rooms==12);
    assert(c.SelectForExploration(DoorSide::LEFT,4,-1,{},false,0).kind==Kind::Normal);
    assert(c.SelectForExploration(DoorSide::LEFT,5,-1,{},false,.1499f).kind==Kind::GuardianDoor);
    assert(c.SelectForExploration(DoorSide::LEFT,5,-1,{},false,.15f).kind==Kind::Normal);
    assert(c.SelectForExploration(DoorSide::LEFT,12,-1,{},false,.0999f).kind==Kind::FinalBossDoor);
    assert(c.SelectForExploration(DoorSide::LEFT,12,-1,{},false,.1f).kind==Kind::GuardianDoor);
    assert(c.SelectForExploration(DoorSide::LEFT,12,-1,{},false,.2499f).kind==Kind::GuardianDoor);
    assert(c.SelectForExploration(DoorSide::LEFT,12,-1,{},false,.25f).kind==Kind::Normal);
    assert(c.SelectForExploration(DoorSide::LEFT,10,6,{},false,0).kind==Kind::Normal);
    assert(c.SelectForExploration(DoorSide::LEFT,11,6,{},false,0).kind==Kind::GuardianDoor);
    // One category roll retains both configured probabilities, without multiplying them.
    int normals=0,guardians=0,finals=0;
    for(int i=0;i<1000;++i) {
        auto selected=c.SelectForExploration(DoorSide::LEFT,20,-1,{},false,i/1000.f);
        normals+=selected.kind==Kind::Normal;
        guardians+=selected.kind==Kind::GuardianDoor;
        finals+=selected.kind==Kind::FinalBossDoor;
        assert(selected.entry.path.find("boss_arenas")==std::string::npos);
    }
    assert(normals==750 && guardians==150 && finals==100);
    for(auto side:{DoorSide::LEFT,DoorSide::RIGHT,DoorSide::UP,DoorSide::DOWN}) {
        assert(c.Candidates(Kind::GuardianDoor,side,{"crypt_guardian_01"}).empty());
        assert(c.SelectForExploration(side,20,-1,{"crypt_guardian_01"},true,0).kind==Kind::Normal);
        const auto selected=c.SelectForExploration(side,20,-1,{},false,0);
        RoomTemplate t; Room room; Board board(40,30);
        assert(t.LoadFromFile(selected.entry.path) && room.Load(t,board));
        assert(room.GetDoorSide(room.GetEntrance())==side);
    }
    assert(c.SelectRandom(DoorSide::INVALID).empty());
    auto sparse=manifest; sparse["guardian_doors"]["room_left"]=json::array(); sparse["final_boss_doors"]["room_left"]=json::array();
    auto sparse_catalog=Catalog(sparse);
    assert(sparse_catalog.SelectForExploration(DoorSide::LEFT,20,-1,{},false,0).kind==Kind::Normal);
    // Reload replaces pools, and failed configuration loads leave the previous catalog intact.
    const auto path=Temp(manifest); assert(c.LoadAll(path) && c.LoadAll(path)); std::remove(path.c_str());
    assert(c.Candidates(Kind::GuardianDoor,DoorSide::LEFT).size()==1);
    for(auto invalid_setting:{json{{"guardian_chance",.95},{"final_chance",.1}},
        json{{"guardian_min_rooms",-1}},json{{"guardian_min_rooms",4294967296LL}},json{{"guardian_min_spacing",1.5}},json{{"final_chance",-.1}}}) {
        auto invalid=manifest; invalid["generation"]=invalid_setting;
        const auto invalid_path=Temp(invalid); assert(!c.LoadAll(invalid_path)); std::remove(invalid_path.c_str());
        assert(c.Candidates(Kind::GuardianDoor,DoorSide::LEFT).size()==1);
    }
    auto legacy=Catalog(manifest["normal"]);
    assert(legacy.Candidates(Kind::GuardianDoor,DoorSide::LEFT).empty());
    assert(!legacy.SelectRandom(DoorSide::LEFT).empty());
    auto wrong_normal=manifest; SetSettings(wrong_normal,5,0,5,12,0);
    wrong_normal["normal"]["room_left"]=json::array({"map/guardian_doors/left.json"});
    auto wrong_normal_catalog=Catalog(wrong_normal); game no_bypass(wrong_normal_catalog); assert(no_bypass.InitGameObject());
    assert(!no_bypass.Transition(DoorSide::RIGHT) && no_bypass.boss_doors.empty() && no_bypass.exploration_rooms_visited==1);
    auto alternative=manifest; alternative["start_room"]="map/normal/testmap_right.json";
    auto alternative_catalog=Catalog(alternative); game alternative_start(alternative_catalog); assert(alternative_start.InitGameObject());
    assert(alternative_start.room.GetDoorSide(alternative_start.room.GetEntrance())==DoorSide::RIGHT);
    for(auto start:{"map/guardian_doors/left.json","map/boss_arenas/boss_placeholder.json"}) {
        auto invalid_start=manifest; invalid_start["start_room"]=start;
        auto invalid_start_catalog=Catalog(invalid_start); game invalid_game(invalid_start_catalog);
        assert(!invalid_game.InitGameObject());
    }
    // Real transitions: start counts as room 1; five visited rooms unlock the next roll.
    auto guardian_manifest=manifest;
    SetSettings(guardian_manifest,5,1,5,12,0);
    for(auto side:{"room_left","room_right","room_up","room_down"}) {
        auto variant=guardian_manifest["guardian_doors"][side][0];
        guardian_manifest["guardian_doors"][side].push_back(variant); // Same encounter, another catalog variant.
        variant["encounter_id"]="second_guardian";
        guardian_manifest["guardian_doors"][side].push_back(variant);
    }
    auto guardian_catalog=Catalog(guardian_manifest); game g(guardian_catalog); assert(g.InitGameObject());
    for(int i=0;i<4;++i) { assert(g.Transition(DoorSide::RIGHT)); assert(g.boss_doors.empty()); }
    assert(g.exploration_rooms_visited==5);
    assert(g.Transition(DoorSide::RIGHT) && g.boss_doors.size()==1);
    assert(g.exploration_rooms_visited==6 && g.last_guardian_room==6);
    const auto first=g.discovered_guardian_encounters[0];
    for(int i=0;i<5;++i) { assert(g.Transition(DoorSide::RIGHT)); assert(g.boss_doors.size()==1); }
    assert(g.exploration_rooms_visited==11);
    assert(g.Transition(DoorSide::RIGHT) && g.boss_doors.size()==2);
    assert(g.exploration_rooms_visited==12 && g.last_guardian_room==12);
    assert(g.discovered_guardian_encounters.size()==2 && g.discovered_guardian_encounters[1]!=first);
    for(int i=0;i<15;++i) { assert(g.Transition(DoorSide::RIGHT)); assert(g.boss_doors.size()==2); }
    auto final_manifest=manifest; SetSettings(final_manifest,5,0,5,12,1);
    auto final_catalog=Catalog(final_manifest); game f(final_catalog); assert(f.InitGameObject());
    for(int i=0;i<11;++i) { assert(f.Transition(DoorSide::RIGHT)); assert(f.boss_doors.empty()); }
    assert(f.exploration_rooms_visited==12);
    assert(f.Transition(DoorSide::RIGHT) && f.final_door_discovered && f.boss_doors.size()==1);
    for(int i=0;i<5;++i) { assert(f.Transition(DoorSide::RIGHT)); assert(f.boss_doors.size()==1); }
    const int visited=f.exploration_rooms_visited;
    assert(f.TravelToBossDoor(0) && f.exploration_rooms_visited==visited);
    f.spawn_snake.body[0].position=f.boss_doors[0].position;
    for(char letter:std::string("STAR")) for(const auto& item:GetFillerItems())
        if(item.letter==letter) {f.inventory.items.push_back(item); break;}
    assert(f.EnterBossDoor(0) && f.exploration_rooms_visited==visited);
    assert(f.TravelToBossDoor(0) && f.exploration_rooms_visited==visited);
    assert(f.InitGameObject() && f.exploration_rooms_visited==1 && f.last_guardian_room==-1 &&
        !f.final_door_discovered && f.discovered_guardian_encounters.empty());
    // Special failures fall back to normal without spending encounter IDs or cooldowns.
    for(const auto& bad_path:{std::string("/tmp/missing-generation-map.json"),
        std::string("map/guardian_doors/up.json"),std::string("map/normal/testmap_left.json"),
        std::string("map/boss_arenas/boss_placeholder.json")}) {
        auto fallback=guardian_manifest; SetSettings(fallback,0,1,0,12,0);
        fallback["guardian_doors"]["room_left"]=json::array({{{"path",bad_path},{"encounter_id","must_not_be_spent"}}});
        auto fallback_catalog=Catalog(fallback); game fallback_game(fallback_catalog); assert(fallback_game.InitGameObject());
        assert(fallback_game.Transition(DoorSide::RIGHT) && fallback_game.exploration_rooms_visited==2);
        assert(fallback_game.boss_doors.empty() && fallback_game.last_guardian_room==-1 && fallback_game.discovered_guardian_encounters.empty());
    }
    auto arenas_only=manifest; SetSettings(arenas_only,5,0,5,12,0);
    arenas_only["normal"]["room_left"]=json::array({"map/boss_arenas/boss_placeholder.json"});
    auto arenas_catalog=Catalog(arenas_only); game no_arena(arenas_catalog); assert(no_arena.InitGameObject());
    assert(!no_arena.Transition(DoorSide::RIGHT) && no_arena.exploration_rooms_visited==1);
    // Bad normal candidates are skipped, without leaking an entrance from the failed attempt.
    auto no_entrance=Read("map/normal/testmap_left.json");
    for(auto& layer:no_entrance["layers"]) for(auto& cell:layer["cells"])
        if(cell["name"]=="entrance") cell["name"]="wall";
    const auto no_entrance_path=Temp(no_entrance);
    auto invalid=manifest; SetSettings(invalid,0,1,0,12,0);
    invalid["guardian_doors"]["room_left"]=json::array({"map/guardian_doors/up.json"});
    invalid["normal"]["room_left"]=json::array({no_entrance_path});
    auto invalid_catalog=Catalog(invalid); game broken(invalid_catalog); assert(broken.InitGameObject());
    const auto old_room=broken.current_room_id; const auto old_head=broken.spawn_snake.GetHeadPosition();
    assert(!broken.Transition(DoorSide::RIGHT));
    assert(broken.exploration_rooms_visited==1 && broken.current_room_id==old_room && broken.spawn_snake.GetHeadPosition()==old_head);
    std::remove(no_entrance_path.c_str());
    std::cout<<"Room pools, rates, thresholds, spacing, uniqueness, fallback and counters passed\n";
}
