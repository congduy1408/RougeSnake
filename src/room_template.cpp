#include <cstdint>
#include "include/room_template.h"
#include <fstream>
#include <cmath>
#include <limits>
#include "include/nlohmann/json.hpp"

using json = nlohmann::json;

const std::string& RoomTemplate::GetName() const {
    return name;
}

int RoomTemplate::GetWidth() const {
    return width;
}
int RoomTemplate::GetHeight() const {
    return height;
}
const std::vector<RoomLayer>& RoomTemplate::GetLayers() const{
    return layers;
}

bool RoomTemplate::LoadFromFile(const std::string& path) {
    std::ifstream file(path);

    if (!file.is_open()) {
        std::cout << "Failed to open room file: "
            << path << std::endl;
        return false;
    }

    try {
        json data;
        file >> data;

        std::string tmp_name = data["name"].get<std::string>();
        const bool tmp_boss_arena = data.value("boss_arena", false);
        int tmp_width = data["size"]["width"].get<int>();
        int tmp_height = data["size"]["height"].get<int>();

        std::vector<RoomLayer> tmp_layers;
        for (const auto& layerJson : data["layers"]) {
            RoomLayer layer;
            layer.name = layerJson["name"].get<std::string>();
            for (const auto& cellJson : layerJson["cells"]) {
                RoomCellData cell;
                cell.name = cellJson["name"].get<std::string>();
                cell.position = GridPosition{
                    cellJson["x"].get<int>(),
                    cellJson["y"].get<int>()
                };
                if (cell.position.x >= tmp_width ||
                    cell.position.x < 0 ||
                    cell.position.y >= tmp_height ||
                    cell.position.y < 0 
                ) {
                    std::cout << "Incorrect cell position: "
                    << cell.position.x << ":" << cell.position.y << std::endl;
                    return false;
                }
                cell.required_letters = cellJson.value("required_letters", std::string{});
                cell.destination = cellJson.value("destination", std::string{});
                cell.label = cellJson.value("label", std::string{});
                cell.sprite = cellJson.value("sprite", std::string{});
                if (cell.name == "raised_ground") {
                    if (cellJson.contains("elevation") && !cellJson.at("elevation").is_number_integer())
                        return false;
                    const auto elevation = cellJson.value("elevation", std::int64_t{1});
                    if (elevation < 1 || elevation > 65535) return false;
                    cell.elevation = static_cast<int>(elevation);
                }
                layer.cells.push_back(cell);
            }
            tmp_layers.push_back(layer);
        }
        if (tmp_width <= 0 || tmp_height <=0) {
            std::cout << "Incorrect map dimension: "
            << tmp_width << ":" << tmp_height << std::endl;
            return false;
        }
        std::vector<std::pair<GridPosition, GridPosition>> tmp_stairs;
        if (data.contains("stairs")) {
            const auto& stair_list = data.at("stairs");
            if (!stair_list.is_array()) return false;
            for (const auto& stair : stair_list) {
                const auto& lower = stair.at("lower");
                const auto& upper = stair.at("upper");
                tmp_stairs.push_back({
                    {lower.at("x").get<int>(), lower.at("y").get<int>()},
                    {upper.at("x").get<int>(), upper.at("y").get<int>()}
                });
            }
        }
        stairs = std::move(tmp_stairs);
        boss_arena = tmp_boss_arena;
        name = tmp_name;
        width = tmp_width;
        height = tmp_height;
        layers = tmp_layers;
    }
    catch (const std::exception& e) {
        std::cout << "Failed to load room: "
            << e.what() << std::endl;
        return false;
    }

    return true;
}

namespace {
int SideIndex(DoorSide side) {
    switch (side) {
        case DoorSide::LEFT: return 0;
        case DoorSide::RIGHT: return 1;
        case DoorSide::UP: return 2;
        case DoorSide::DOWN: return 3;
        default: return -1;
    }
}
}

bool RoomCatalog::LoadAll(const std::string& manifest_path) {
    std::ifstream file(manifest_path);
    if (!file.is_open()) return false;
    try {
        json data; file >> data;
        RoomCatalog next;
        const auto load_pool = [](const json& source, Pool& pool) {
            const char* sides[] = {"room_left","room_right","room_up","room_down"};
            if (!source.is_object()) throw std::runtime_error("Room pool must be an object");
            for (int i=0;i<4;++i) {
                if (!source.contains(sides[i])) continue;
                if (!source[sides[i]].is_array()) throw std::runtime_error("Room side must be an array");
                for (const auto& entry : source[sides[i]]) {
                    RoomCatalogEntry room;
                    if (entry.is_string()) room.path=entry.get<std::string>();
                    else { room.path=entry.at("path").get<std::string>(); room.encounter_id=entry.value("encounter_id",room.path); }
                    if (room.path.empty()) throw std::runtime_error("Empty room path");
                    if (room.encounter_id.empty()) room.encounter_id=room.path;
                    pool[i].push_back(std::move(room));
                }
            }
        };
        // The original root-level side lists remain accepted as a normal-only catalog.
        load_pool(data.contains("normal")?data.at("normal"):data,next.normal_rooms);
        if (std::all_of(next.normal_rooms.begin(),next.normal_rooms.end(),[](const std::vector<RoomCatalogEntry>& side) {return side.empty();}))
            throw std::runtime_error("At least one normal room is required");
        if (data.contains("guardian_doors")) load_pool(data.at("guardian_doors"),next.guardian_rooms);
        if (data.contains("final_boss_doors")) load_pool(data.at("final_boss_doors"),next.final_rooms);
        next.start_room=data.value("start_room",next.start_room);
        if (next.start_room.empty()) throw std::runtime_error("Empty start_room path");
        if (data.contains("generation")) {
            const auto& settings=data.at("generation");
            if (!settings.is_object()) throw std::runtime_error("generation must be an object");
            const auto count=[&](const char* key,int fallback) {
                if (!settings.contains(key)) return fallback;
                if (!settings[key].is_number_integer()) throw std::runtime_error("Room counts must be integers");
                const auto value=settings[key].get<long long>();
                if (value<0 || value>std::numeric_limits<int>::max())
                    throw std::runtime_error("Room count is outside the supported range");
                return static_cast<int>(value);
            };
            auto& g=next.generation;
            g.guardian_min_rooms=count("guardian_min_rooms",g.guardian_min_rooms);
            g.guardian_min_spacing=count("guardian_min_spacing",g.guardian_min_spacing);
            g.final_min_rooms=count("final_min_rooms",g.final_min_rooms);
            g.guardian_chance=settings.value("guardian_chance",g.guardian_chance);
            g.final_chance=settings.value("final_chance",g.final_chance);
        }
        const auto& g=next.generation;
        if (!std::isfinite(g.guardian_chance) || !std::isfinite(g.final_chance) ||
            g.guardian_chance<0 || g.final_chance<0 || g.guardian_chance+g.final_chance>1)
            throw std::runtime_error("Room chances must be nonnegative and sum to at most 1");
        *this=std::move(next);
        return true;
    } catch (const std::exception& e) {
        std::cout << "Failed to load map manifest: " << e.what() << std::endl;
        return false;
    }
}

std::vector<RoomCatalogEntry> RoomCatalog::Candidates(ExplorationRoomKind kind,DoorSide entrance,
    const std::vector<std::string>& discovered_guardians) const {
    const int index=SideIndex(entrance);
    if (index<0) return {};
    const Pool& pool=kind==ExplorationRoomKind::Normal?normal_rooms:
                     kind==ExplorationRoomKind::GuardianDoor?guardian_rooms:final_rooms;
    std::vector<RoomCatalogEntry> candidates;
    for (const auto& entry : pool[index]) {
        if (kind==ExplorationRoomKind::GuardianDoor &&
            std::find(discovered_guardians.begin(),discovered_guardians.end(),entry.encounter_id)!=discovered_guardians.end()) continue;
        candidates.push_back(entry);
    }
    return candidates;
}

ExplorationRoomChoice RoomCatalog::SelectForExploration(DoorSide entrance,int visited_rooms,
    int last_guardian_room,const std::vector<std::string>& discovered_guardians,
    bool final_discovered,float category_roll) const {
    auto guardians=Candidates(ExplorationRoomKind::GuardianDoor,entrance,discovered_guardians);
    auto finals=Candidates(ExplorationRoomKind::FinalBossDoor,entrance);
    const bool guardian_ready=visited_rooms>=generation.guardian_min_rooms &&
        (last_guardian_room<0 || visited_rooms-last_guardian_room>=generation.guardian_min_spacing);
    const float guardian_chance=guardian_ready && !guardians.empty()?generation.guardian_chance:0;
    const float final_chance=!final_discovered && visited_rooms>=generation.final_min_rooms && !finals.empty()?generation.final_chance:0;
    const float roll=category_roll>=0?category_roll:GetRandomValue(0,999999)/1000000.f;
    ExplorationRoomChoice choice;
    std::vector<RoomCatalogEntry> pool;
    if (roll<final_chance) { choice.kind=ExplorationRoomKind::FinalBossDoor; pool=std::move(finals); }
    else if (roll<final_chance+guardian_chance) { choice.kind=ExplorationRoomKind::GuardianDoor; pool=std::move(guardians); }
    else pool=Candidates(ExplorationRoomKind::Normal,entrance);
    if (!pool.empty()) choice.entry=pool[GetRandomValue(0,static_cast<int>(pool.size())-1)];
    return choice;
}

std::string RoomCatalog::SelectRandom(DoorSide required_entrance) const {
    const auto candidates=Candidates(ExplorationRoomKind::Normal,required_entrance);
    if (candidates.empty()) return {};
    return candidates[GetRandomValue(0,static_cast<int>(candidates.size())-1)].path;
}
