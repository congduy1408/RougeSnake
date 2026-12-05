#include "include/game.h"
#include <limits>
#include <sstream>

namespace {
const Color accent = {101,225,174,255};
const Color muted = {158,178,181,255};
const Color panel = {23,34,40,255};
const GridPosition offsets[] = {{1,0},{-1,0},{0,1},{0,-1}};
const direction directions[] = {dir_right,dir_left,dir_down,dir_up};

direction Reverse(direction facing) {
    switch (facing) {
        case dir_right: return dir_left;
        case dir_left: return dir_right;
        case dir_up: return dir_down;
        case dir_down: return dir_up;
    }
    return dir_right;
}
std::string FitText(std::string text, int font, int width) {
    if (MeasureText(text.c_str(),font)<=width) return text;
    while (!text.empty() && MeasureText((text+"...").c_str(),font)>width) text.pop_back();
    return text+"...";
}
int Wrapped(const std::string& text,int x,int y,int width,Color color,int max_lines=3) {
    std::istringstream words(text);
    std::string word,line;
    int lines=0;
    while (words>>word) {
        const auto next=line.empty()?word:line+" "+word;
        if (!line.empty() && MeasureText(next.c_str(),12)>width) {
            if (++lines>=max_lines) { DrawText(FitText(line+" "+word+" ...",12,width).c_str(),x,y,12,color); return y+18; }
            DrawText(line.c_str(),x,y,12,color); y+=18; line=word;
        } else line=next;
    }
    if (!line.empty()) { DrawText(FitText(line,12,width).c_str(),x,y,12,color); y+=18; }
    return y;
}

bool FindLanding(const SavedDoorRoom& saved,GridPosition door,GridPosition& landing,direction& facing) {
    const auto safe=[&](GridPosition cell) {
        if (saved.board.GetCellType(cell)!=GROUND) return false;
        if (saved.healing_shard_active && cell==saved.healing_shard_position) return false;
        for (const auto& marker:saved.room.GetObjectMarkers())
            if ((marker.name=="guardian_door" || marker.name=="final_boss_door") && marker.position==cell) return false;
        for (const auto& enemy:saved.enemies) if (!enemy.IsDead() && enemy.GetPosition()==cell) return false;
        return true;
    };
    int best=std::numeric_limits<int>::max(),best_run=0;
    for (int x=0;x<saved.board.GetWidth();++x) for (int y=0;y<saved.board.GetHeight();++y) {
        const GridPosition cell{x,y};
        if (!safe(cell)) continue;
        const int distance=std::abs(x-door.x)+std::abs(y-door.y);
        if (distance>best) continue;
        for (int i=0;i<4;++i) {
            int run=0;
            for (int step=1;step<=3;++step) {
                if (!safe({x+offsets[i].x*step,y+offsets[i].y*step})) break;
                ++run;
            }
            if (!run || (distance==best && run<=best_run)) continue;
            best=distance; best_run=run; landing=cell; facing=directions[i];
        }
    }
    return best!=std::numeric_limits<int>::max();
}
bool ValidEntrance(const Room& room,const Board& board) {
    const auto entry=room.GetEntrance();
    GridPosition spawn=entry;
    switch (room.GetDoorSide(entry)) {
        case DoorSide::LEFT: ++spawn.x; break;
        case DoorSide::RIGHT: --spawn.x; break;
        case DoorSide::UP: ++spawn.y; break;
        case DoorSide::DOWN: --spawn.y; break;
        default: return false;
    }
    return board.IsWalkable(spawn) && !board.IsLethal(spawn);
}
}

void game::DiscoverBossDoors() {
    for (const auto& marker:room.GetObjectMarkers()) {
        if (marker.name!="guardian_door" && marker.name!="final_boss_door") continue;
        if (std::any_of(boss_doors.begin(),boss_doors.end(),[&](const BossDoor& door) {
            return door.room_id==current_room_id && door.position==marker.position;
        })) continue;
        const bool final=marker.name=="final_boss_door";
        if (final) final_door_discovered=true;
        const std::string label=marker.label.empty() ?
            (final ? "Final Boss Door" : "Guardian Door "+std::to_string(boss_doors.size()+1)) : marker.label;
        boss_doors.push_back({current_room_id,marker.position,final,label,marker.required_letters,
            marker.destination.empty()?"map/boss_arenas/boss_placeholder.json":marker.destination});
    }
}

std::string game::BossRequiredLetters(const BossDoor& door) const {
    return door.final_door ? inventory.cipher : door.required_letters;
}
std::string game::MissingBossLetters(const BossDoor& door) const {
    int available[256]={};
    for (const auto& item:inventory.items) ++available[static_cast<unsigned char>(item.letter)];
    std::string missing;
    for (unsigned char letter:BossRequiredLetters(door)) {
        if (available[letter]>0) --available[letter];
        else missing+=static_cast<char>(letter);
    }
    return missing;
}
bool game::BossDoorReady(const BossDoor& door) const { return MissingBossLetters(door).empty(); }

void game::SaveDoorRoom() {
    if (std::none_of(boss_doors.begin(),boss_doors.end(),[&](const BossDoor& door) {return door.room_id==current_room_id;})) return;
    SavedDoorRoom saved;
    saved.room_id=current_room_id; saved.room_template=room_template;
    saved.room=room; saved.board=board;
    for (const auto& enemy:enemies) if (!enemy->IsDead()) saved.enemies.push_back(*enemy);
    saved.healing_shard_active=healing_shard_active;
    saved.healing_shard_position=healing_shard_position;
    saved.recruit_spawn_elapsed=recruit_spawn_elapsed;
    saved.boss_room=in_boss_room;
    auto it=std::find_if(saved_door_rooms.begin(),saved_door_rooms.end(),[&](const SavedDoorRoom& old) {return old.room_id==current_room_id;});
    if (it==saved_door_rooms.end()) saved_door_rooms.push_back(std::move(saved));
    else *it=std::move(saved);
}

bool game::OpenBossDoorAtHead() {
    const auto head=spawn_snake.GetHeadPosition();
    if (suppress_boss_contact) {
        if (head==last_boss_contact) return false;
        suppress_boss_contact=false;
    }
    for (std::size_t i=0;i<boss_doors.size();++i) {
        if (boss_doors[i].room_id!=current_room_id || boss_doors[i].position!=head) continue;
        active_boss_door=i;
        boss_popup_choice=BossDoorReady(boss_doors[i])?0:1;
        boss_door_popup=true; boss_feedback.clear();
        state.currentScreen=PAUSE_MENU;
        return true;
    }
    return false;
}
void game::CloseBossDoorPopup() {
    boss_door_popup=false; suppress_boss_contact=true;
    last_boss_contact=spawn_snake.GetHeadPosition();
    // Back away along the tile we arrived from, without granting fresh entry protection.
    spawn_snake.FaceDirection(Reverse(spawn_snake.snake_move));
    state.currentScreen=STAGE;
}

bool game::EnterBossDoor(std::size_t index) {
    if (index>=boss_doors.size() || spawn_snake.IsDead()) return false;
    const auto door=boss_doors[index];
    if (door.room_id!=current_room_id || door.position!=spawn_snake.GetHeadPosition()) return false;
    if (!BossDoorReady(door)) { boss_feedback="Required letters are missing."; return false; }
    RoomTemplate next_template; Room next_room;
    Board next_board(cellcount_width,cellcount_height);
    if (!next_template.LoadFromFile(door.destination) || !next_room.Load(next_template,next_board) || !ValidEntrance(next_room,next_board)) {
        boss_feedback="Cannot load the boss room. Cancel to stay here.";
        return false;
    }
    SaveDoorRoom();
    const auto departure=std::find_if(saved_door_rooms.begin(),saved_door_rooms.end(),[&](const SavedDoorRoom& saved) {
        return saved.room_id==current_room_id;
    });
    GridPosition return_landing; direction return_facing;
    if (departure==saved_door_rooms.end() || !FindLanding(*departure,door.position,return_landing,return_facing)) {
        boss_feedback="No safe return space. Cancel and clear space near the door.";
        return false;
    }
    room_template=std::move(next_template); room=std::move(next_room); board=std::move(next_board);
    current_room_id=next_room_id++;
    in_boss_room=true; boss_door_popup=suppress_boss_contact=false;
    projectiles.clear(); detached_soldiers.clear();
    spawn_snake.EnterRoom(room);
    recruit_spawn_elapsed=0;
    InitRoomObject();
    state.currentScreen=STAGE;
    boss_feedback.clear();
    return true;
}

bool game::TravelToBossDoor(std::size_t index) {
    if (index>=boss_doors.size() || spawn_snake.IsDead()) return false;
    const auto door=boss_doors[index];
    if (door.room_id==current_room_id) { boss_feedback="You are already in this door's room."; return false; }
    auto it=std::find_if(saved_door_rooms.begin(),saved_door_rooms.end(),[&](const SavedDoorRoom& saved) {return saved.room_id==door.room_id;});
    if (it==saved_door_rooms.end()) { boss_feedback="This room is not available."; return false; }
    // Copy before saving the departure room, which may grow/reallocate the registry.
    const SavedDoorRoom saved=*it;
    GridPosition landing; direction facing;
    if (!FindLanding(saved,door.position,landing,facing)) { boss_feedback="No safe landing space near this door."; return false; }
    SaveDoorRoom();
    room_template=saved.room_template; room=saved.room; board=saved.board;
    current_room_id=saved.room_id; in_boss_room=saved.boss_room;
    enemies.clear();
    for (const auto& enemy:saved.enemies) enemies.push_back(std::make_unique<Enemy>(enemy));
    healing_shard_active=saved.healing_shard_active;
    healing_shard_position=saved.healing_shard_position;
    recruit_spawn_elapsed=saved.recruit_spawn_elapsed;
    projectiles.clear(); world_spells.clear(); ground_items.clear(); detached_soldiers.clear();
    spawn_snake.EnterAt(landing,facing);
    boss_door_popup=suppress_boss_contact=false;
    boss_feedback.clear();
    state.currentScreen=STAGE;
    return true;
}

void game::ReadBossDoorPopupInput() {
    if (active_boss_door>=boss_doors.size()) { boss_door_popup=false; state.currentScreen=STAGE; return; }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_TAB)) { CloseBossDoorPopup(); return; }
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_DOWN))
        boss_popup_choice=BossDoorReady(boss_doors[active_boss_door]) ? 1-boss_popup_choice : 1;
    if (IsKeyPressed(KEY_SPACE)) {
        if (boss_popup_choice==0) EnterBossDoor(active_boss_door);
        else CloseBossDoorPopup();
    }
}

void game::DrawBossDoors() const {
    for (const auto& door:boss_doors) {
        if (door.room_id!=current_room_id) continue;
        const Color color=BossDoorReady(door)?accent:ORANGE;
        DrawRectangle(door.position.x*cellsize,door.position.y*cellsize,cellsize,cellsize,door.final_door?PURPLE:DARKBROWN);
        DrawRectangleLines(door.position.x*cellsize+1,door.position.y*cellsize+1,cellsize-2,cellsize-2,color);
        DrawText(door.final_door?"F":"G",door.position.x*cellsize+4,door.position.y*cellsize+3,10,color);
    }
    if (in_boss_room) {
        DrawText("BOSS ROOM PROTOTYPE - combat is not implemented",20,22,12,YELLOW);
        DrawText("Tab: Boss Travel to return to a discovered door room",20,42,12,WHITE);
    }
}

void game::DrawBossDoorPopup() const {
    if (active_boss_door>=boss_doors.size()) return;
    const auto& door=boss_doors[active_boss_door];
    const bool ready=BossDoorReady(door);
    const auto required=BossRequiredLetters(door),missing=MissingBossLetters(door);
    DrawRectangle(0,0,screenWidth,screenHeight,Fade(BLACK,.8f));
    DrawRectangle(80,152,480,256,panel);
    DrawText(FitText(door.label,20,432).c_str(),104,174,20,accent);
    DrawText(ready?"READY":"LOCKED",104,211,18,ready?accent:ORANGE);
    DrawText("PAUSED",484,214,12,muted);
    Wrapped("Requires: "+(required.empty()?std::string("None"):required),104,244,432,WHITE,2);
    Wrapped(ready?"Enter this boss room? Items will not be consumed.":"Missing: "+missing,104,287,432,muted,2);
    if (!boss_feedback.empty()) Wrapped(boss_feedback,104,326,432,ORANGE,2);
    if (boss_popup_choice==0) DrawRectangle(100,365,136,27,Fade(accent,.2f));
    if (boss_popup_choice==1) DrawRectangle(336,365,136,27,Fade(accent,.2f));
    DrawText("ENTER",118,371,14,ready?accent:GRAY);
    DrawText("CANCEL",354,371,14,accent);
    DrawText("Arrows: Select   Space: Confirm   Enter: Cancel",104,424,12,muted);
}

void game::DrawBossTravelMenu() const {
    DrawText("DISCOVERED DOORS",44,143,16,WHITE);
    if (boss_doors.empty()) {
        DrawText("No boss doors discovered yet.",52,190,16,muted);
        DrawText("Find a Guardian or Final Boss door while exploring.",52,222,12,muted);
        return;
    }
    const std::size_t selected=std::min(menu_boss_door,boss_doors.size()-1);
    const std::size_t first=selected>=6?selected-5:0;
    for (std::size_t i=first;i<boss_doors.size() && i<first+6;++i) {
        const int y=182+static_cast<int>(i-first)*36;
        if (i==selected) DrawRectangle(40,y-6,220,30,Fade(accent,.16f));
        DrawRectangle(48,y,10,12,BossDoorReady(boss_doors[i])?accent:ORANGE);
        DrawText(FitText(boss_doors[i].label,12,178).c_str(),68,y,12,i==selected?accent:WHITE);
    }
    DrawText(TextFormat("%d / %d",int(selected+1),int(boss_doors.size())),48,412,12,muted);
    const auto& door=boss_doors[selected];
    const auto required=BossRequiredLetters(door),missing=MissingBossLetters(door);
    const bool here=door.room_id==current_room_id;
    DrawText(FitText(door.label,16,300).c_str(),284,150,16,WHITE);
    DrawText(BossDoorReady(door)?"READY":"LOCKED",284,184,18,BossDoorReady(door)?accent:ORANGE);
    Wrapped("Requires: "+(required.empty()?std::string("None"):required),284,220,300,WHITE,2);
    if (!missing.empty()) Wrapped("Missing: "+missing,284,264,300,ORANGE,2);
    Wrapped(here?"You are in this door's room.":"Return near this door. Locked doors can be visited too.",284,310,300,muted,3);
    DrawText(here?"Already here":"Space: Travel to door room",284,382,12,here?muted:accent);
    if (!boss_feedback.empty()) Wrapped(boss_feedback,284,412,300,ORANGE,2);
}
