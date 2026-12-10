#pragma once
#include "common.h"

struct RoomCellData {
    std::string name;
    GridPosition position;
    std::string required_letters;
    std::string destination;
    std::string label;
    std::string sprite;
    int elevation = 0;
};

struct RoomLayer {
    std::string name;
    std::vector<RoomCellData> cells;
};

class RoomTemplate {

    std::string name;
    int width = 0;
    int height = 0;
    bool boss_arena = false;
    std::vector<RoomLayer> layers;
    std::vector<std::pair<GridPosition, GridPosition>> stairs;

    public:
        const std::string& GetName() const;
        int GetWidth() const;
        int GetHeight() const;
        bool IsBossArena() const { return boss_arena; }
        const std::vector<RoomLayer>& GetLayers()const;
        const auto& GetStairs() const { return stairs; }
        bool LoadFromFile(const std::string& path);
};


enum class ExplorationRoomKind { Normal, GuardianDoor, FinalBossDoor };
struct RoomGenerationSettings {
    int guardian_min_rooms = 5;
    float guardian_chance = .15f;
    int guardian_min_spacing = 5;
    int final_min_rooms = 12;
    float final_chance = .10f;
};
struct RoomCatalogEntry {
    std::string path;
    std::string encounter_id;
};
struct ExplorationRoomChoice {
    ExplorationRoomKind kind = ExplorationRoomKind::Normal;
    RoomCatalogEntry entry;
};

class RoomCatalog {
    private:
        using Pool = std::vector<std::vector<RoomCatalogEntry>>;
        Pool normal_rooms{4}, guardian_rooms{4}, final_rooms{4};
        RoomGenerationSettings generation;
        std::string start_room = "map/normal/testmap_down.json";
    public:
        bool LoadAll(const std::string& manifest_path);
        const std::string& GetStartRoom() const { return start_room; }
        const RoomGenerationSettings& GetGenerationSettings() const { return generation; }
        std::vector<RoomCatalogEntry> Candidates(ExplorationRoomKind kind, DoorSide entrance,
            const std::vector<std::string>& discovered_guardians = {}) const;
        ExplorationRoomChoice SelectForExploration(DoorSide entrance, int visited_rooms,
            int last_guardian_room, const std::vector<std::string>& discovered_guardians,
            bool final_discovered, float category_roll = -1) const;
        std::string SelectRandom(DoorSide required_entrance) const;
};
