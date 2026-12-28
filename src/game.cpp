#include "include/game.h"
#include <sstream>
#include <cmath>
#include <limits>

namespace {
// Follow grid steps exactly so the leader and terrain stay pixel-aligned.
Camera2D LeaderCamera(GridPosition head, float zoom) {
    const float room_width = cellcount_width * cellsize;
    const float room_height = cellcount_height * cellsize;
    const float half_width = screenWidth / (2 * zoom);
    const float half_height = (screenHeight - squad_hud_height) / (2 * zoom);

    Camera2D camera{};
    camera.zoom = render_scale * zoom;
    camera.offset = {screenWidth * render_scale * 0.5f,
                     (screenHeight + squad_hud_height) * render_scale * 0.5f};
    camera.target = {
        std::max(half_width, std::min((head.x + 0.5f) * cellsize, room_width - half_width)),
        std::max(half_height, std::min((head.y + 0.5f) * cellsize, room_height - half_height))
    };
    return camera;
}

const char* SoldierRole(SoldierType type) {
    switch (type) {
        case SoldierType::Basic: return "Basic";
        case SoldierType::Veteran: return "Veteran";
        case SoldierType::Archer: return "Archer";
        case SoldierType::Mage: return "Mage";
    }
    return "";
}

const Color menu_background = {13, 20, 25, 255};
const Color menu_panel = {23, 34, 40, 255};
const Color menu_muted = {158, 178, 181, 255};
const Color menu_accent = {101, 225, 174, 255};

void DrawItemDescription(const std::string& text, int x, int y, int width) {
    std::istringstream words(text);
    std::string word, line;
    while (words >> word) {
        const std::string next = line.empty() ? word : line + " " + word;
        if (!line.empty() && MeasureText(next.c_str(), 14) > width) {
            DrawText(line.c_str(), x, y, 14, menu_muted);
            y += 21;
            line = word;
        } else line = next;
    }
    if (!line.empty()) DrawText(line.c_str(), x, y, 14, menu_muted);
}

Rectangle MenuButton() {
    return {screenWidth / 2.0f - 140, 326, 280, 48};
}

bool MenuButtonPressed() {
    return IsKeyPressed(KEY_ENTER) ||
        (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
         CheckCollisionPointRec(GetMousePosition(), MenuButton()));
}

void CenterMenuText(const char* text, int y, int size, Color color) {
    DrawText(text, (screenWidth - MeasureText(text, size)) / 2, y, size, color);
}

void DrawMenuScreen(bool defeated, bool restart_failed) {
    ClearBackground(menu_background);
    for (int x = 0; x < screenWidth; x += 32)
        DrawLine(x, 0, x, screenHeight, Fade(menu_muted, 0.05f));
    for (int y = 0; y < screenHeight; y += 32)
        DrawLine(0, y, screenWidth, y, Fade(menu_muted, 0.05f));

    DrawRectangle(40, 32, screenWidth - 80, screenHeight - 64, menu_panel);
    DrawRectangle(40, 32, 4, screenHeight - 64, defeated ? ORANGE : menu_accent);
    CenterMenuText("ROUGE SNAKE / SQUAD EXPEDITION", 55, 12, menu_muted);

    // The leader and three distinct soldier roles share one following path.
    const int start_x = screenWidth / 2 - 66;
    DrawLine(start_x + 10, 113, start_x + 130, 113, menu_muted);
    const Color roles[] = {menu_accent, SKYBLUE, ORANGE, VIOLET};
    for (int i = 0; i < 4; ++i) {
        DrawRectangle(start_x + i * 40, 103, 20, 20, roles[i]);
        DrawRectangleLines(start_x + i * 40 - 3, 100, 26, 26, Fade(roles[i], 0.4f));
    }

    CenterMenuText(defeated ? "LEADER DEFEATED" : "LEAD YOUR SQUAD", 151, 30,
                   defeated ? ORANGE : RAYWHITE);
    CenterMenuText(defeated ? "The expedition ends. A new squad awaits." :
                   "Recruit soldiers. Keep moving. Survive together.", 195, 16, menu_muted);

    if (defeated) {
        CenterMenuText("Start a fresh run with a new squad.", 247, 16, RAYWHITE);
        CenterMenuText("Your previous squad and room progress will reset.", 276, 14, menu_muted);
    } else {
        CenterMenuText("ARROW KEYS   Steer the leader", 238, 16, RAYWHITE);
        CenterMenuText("Touch waiting soldiers to recruit. Followers attack automatically.", 270, 12, menu_muted);
        CenterMenuText("Avoid walls and gaps. Protect the leader.", 292, 14, menu_muted);
    }

    const Rectangle button = MenuButton();
    const bool hovered = CheckCollisionPointRec(GetMousePosition(), button);
    DrawRectangleRec(button, hovered ? menu_accent : Fade(menu_accent, 0.85f));
    CenterMenuText(defeated ? "RETRY EXPEDITION" : "START EXPEDITION", 342, 18, menu_background);
    CenterMenuText(restart_failed ? "Restart failed. Check room files and try again." :
                   (defeated ? "ENTER or click to retry   /   ESC to quit" :
                               "ENTER or click to begin   /   ESC to quit"), 391, 12,
                   restart_failed ? ORANGE : menu_muted);
}
}


game::game(const RoomCatalog& catalog) : room_catalog(catalog) { }

void game::UseLeaderItem() {
    if (state.currentScreen != STAGE || spawn_snake.IsDead() ||
        spawn_snake.body.front().stun_remaining > 0) return;
    if (!inventory.UseSelected()) return;
    switch (inventory.items[inventory.selected].effect) {
        case ItemEffect::None:
        case ItemEffect::DawnVeil:
        case ItemEffect::GraveShade:
        case ItemEffect::HollowNight: // Passive; UseSelected rejects auras.
            break;
        case ItemEffect::TestSignal:
            item_feedback = "Test item activated";
            item_feedback_time = 1.0f;
            break;
        case ItemEffect::Fireball: {
            const GridPosition aim = LeaderAim();
            SoldierAction action;
            action.projectiles.push_back({spawn_snake.GetHeadPosition(), {static_cast<float>(aim.x), static_cast<float>(aim.y)}, 20.0f, 8, LeaderSpellDamage(),
                                          ProjectileVisual::Fireball});
            ProcessSoldierAttack(action);
            break;
        }
        case ItemEffect::SaintsHalo:
        case ItemEffect::IceSpike:
        case ItemEffect::LightningChain:
        case ItemEffect::WaterWall:
        case ItemEffect::EarthPillar:
        case ItemEffect::GraveBloom:
            if (!CastSpell(inventory.items[inventory.selected].effect)) {
                inventory.items[inventory.selected].cooldown_remaining = 0;
                item_feedback = "No valid target or placement";
                item_feedback_time = 1;
            }
            break;
    }
}

void game::SpawnTestItem(ItemCategory category) {
    GridPosition cell;
    if (!FindRecruitSpawnCell(cell)) return;
    const auto& fillers = GetFillerItems();
    const Item item = category == ItemCategory::Aura ? GetAuraItems()[test_aura_sequence++ % GetAuraItems().size()] :
                      category == ItemCategory::Spell ? GetSpellItems()[test_spell_sequence++ % GetSpellItems().size()] :
                      fillers[static_cast<std::size_t>(test_item_sequence) % fillers.size()];
    if (category == ItemCategory::Filler)
        test_item_sequence = (test_item_sequence + 1) % static_cast<int>(fillers.size());
    ground_items.push_back({item, cell, false});
}

bool game::SpawnTestEnemy(EnemyType type) {
    GridPosition cell;
    if (!FindRecruitSpawnCell(cell)) return false;
    enemies.push_back(std::make_unique<Enemy>(cell, type));
    RecordEnemyEncounter(type);
    return true;
}

void game::UpdateGroundItemCooldowns(float delta_time) {
    for (auto& pickup : ground_items)
        pickup.item.cooldown_remaining = std::max(0.0f, pickup.item.cooldown_remaining - delta_time);
}

void game::CollectCombatItem() {
    const GridPosition head = spawn_snake.GetHeadPosition();
    for (auto& pickup : ground_items) {
        if (pickup.position != head) pickup.waiting_for_departure = false;
    }
    for (auto it = ground_items.begin(); it != ground_items.end(); ++it) {
        if (it->position != head || it->waiting_for_departure) continue;
        if (inventory.items.size() < inventory.Capacity()) {
            // New pickups do not disturb the current selection unless it is empty.
            if (inventory.items.empty()) inventory.selected = 0;
            inventory.items.push_back(it->item);
            ground_items.erase(it);
        } else if (!inventory.items.empty()) {
            inventory.selected = std::min(inventory.selected, inventory.items.size() - 1);
            if (inventory.items[inventory.selected].category == ItemCategory::Aura) {
                inventory.items[inventory.selected] = it->item;
                ground_items.erase(it); // Discarded auras vanish; no collectible remnant.
            } else {
                std::swap(inventory.items[inventory.selected], it->item);
                it->waiting_for_departure = true;
            }
        }
        return; // At most one pickup per leader movement step.
    }
}

bool game::InitGameObject() {
    restart_failed = false;
    exploration_rooms_visited = 1;
    last_guardian_room = -1;
    discovered_guardian_encounters.clear();
    final_door_discovered = false;
    current_room_id = 1;
    next_room_id = 2;
    boss_doors.clear(); saved_door_rooms.clear();
    menu_boss_door = active_boss_door = 0;
    boss_door_popup = suppress_boss_contact = in_boss_room = false;
    boss_feedback.clear();
    inventory = LeaderInventory{};
    ground_items.clear();
    menu_item = 0;
    item_feedback_time = 0.0f;
    item_feedback.clear();
    test_item_sequence = 0;
    test_enemy_sequence = 0;
    encountered_enemies.clear();
    menu_enemy = 0;
    test_spell_sequence = test_aura_sequence = 0;
    world_spells.clear();
    healing_shards = 0;
    healing_shard_active = false;
    selected_action = 0;
    menu_tab = 0;
    selected_soldier = 0;
    soldier_actions = false;
    confirm_detach = false;
    
    state = gamestate();
    state.currentScreen = MAIN_MENU;
    recruit_spawn_elapsed = 0.0f;
    detached_soldiers.clear();
    projectiles.clear();

    if (!room_template.LoadFromFile(room_catalog.GetStartRoom())) {
        TraceLog(LOG_ERROR, "Failed to load room template");
        return false;
    }
    TraceLog(LOG_INFO, "Loading room...");
    if (!room.Load(room_template, board)) {
        TraceLog(LOG_ERROR, "Failed to load room");
        return false;        
    }
    if (room_template.IsBossArena()) {
        TraceLog(LOG_ERROR,"start_room cannot be a boss arena");
        return false;
    }
    for (const auto& marker : room.GetObjectMarkers()) {
        if (marker.name=="guardian_door" || marker.name=="final_boss_door") {
            TraceLog(LOG_ERROR,"start_room must be a normal room without boss doors");
            return false;
        }
    }
    TraceLog(LOG_INFO, "Resetting snake...");
    spawn_snake.Reset(room);
    soldier_animation_elapsed = 0.0;
    TraceLog(LOG_INFO, "Initialization completed");

    InitRoomObject();

    return true;
}

void game::InitRoomObject() {
    world_spells.clear();
    ground_items.clear();
    enemies.clear();
    for (const auto& marker : room.GetObjectMarkers()) {
        const std::pair<const char*, EnemyType> types[] = {
            {"enemy",EnemyType::GraveZombie}, {"grave_zombie",EnemyType::GraveZombie},
            {"skeleton_archer",EnemyType::SkeletonArcher}, {"bone_hound",EnemyType::BoneHound},
            {"skull_crab",EnemyType::SkullCrab}, {"shield_skeleton",EnemyType::ShieldSkeleton},
            {"tombstone_skeleton",EnemyType::TombstoneSkeleton}, {"timid_ghost",EnemyType::TimidGhost},
            {"hostile_ghost",EnemyType::HostileGhost}, {"necromancer",EnemyType::Necromancer}};
        auto found = std::find_if(std::begin(types),std::end(types),[&](const std::pair<const char*,EnemyType>& entry) {
            return marker.name == entry.first;
        });
        if (found != std::end(types)) {
            const auto type = found->second;
            auto enemy = std::make_unique<Enemy>(marker.position, type);
            TraceLog(LOG_INFO, "Spawn %s from marker: %s", enemy->GetName(), marker.name.c_str());
            enemies.push_back(std::move(enemy));
            RecordEnemyEncounter(type);
        }
        else if (marker.name == "item") {
            // Create item at marker.position
        }
    }
    DiscoverBossDoors();
    if (!in_boss_room) SpawnHealingShard();
    else healing_shard_active = false;
}

void game::SpawnHealingShard() {
    // Reuse the bounded safe-ground scan after room enemies and squad are placed.
    healing_shard_active = false;
    healing_shard_active = FindRecruitSpawnCell(healing_shard_position);
}

void game::CollectHealingShard() {
    if (healing_shard_active && spawn_snake.GetHeadPosition() == healing_shard_position) {
        ++healing_shards;
        healing_shard_active = false;
    }
}

bool game::HealSoldier(std::size_t index) {
    if (index >= spawn_snake.body.size() || healing_shards <= 0) return false;
    Soldier& soldier = spawn_snake.body[index];
    if (soldier.hp <= 0 || soldier.hp >= soldier.stats.max_hp) return false;
    const int amount = inventory.HasAura(ItemEffect::DawnVeil) ? 2 : 1;
    soldier.hp += std::min(amount, soldier.stats.max_hp - soldier.hp);
    --healing_shards;
    return true;
}

bool game::Transition(DoorSide side) {
    const auto entrance = GetOppositeSide(side);
    auto selected = room_catalog.SelectForExploration(entrance, exploration_rooms_visited,
        last_guardian_room, discovered_guardian_encounters, final_door_discovered);
    RoomTemplate temp_template;
    Room next_room;
    Board next_board(cellcount_width, cellcount_height);
    const auto load = [&](const RoomCatalogEntry& entry, ExplorationRoomKind kind) {
        RoomTemplate candidate_template;
        Room candidate_room;
        Board candidate_board(cellcount_width,cellcount_height);
        if (entry.path.empty() || !candidate_template.LoadFromFile(entry.path) || candidate_template.IsBossArena() ||
            !candidate_room.Load(candidate_template,candidate_board)) return false;
        if (candidate_room.GetDoorSide(candidate_room.GetEntrance()) != entrance) return false;
        auto spawn=candidate_room.GetEntrance();
        switch (entrance) {
            case DoorSide::LEFT: ++spawn.x; break;
            case DoorSide::RIGHT: --spawn.x; break;
            case DoorSide::UP: ++spawn.y; break;
            case DoorSide::DOWN: --spawn.y; break;
            default: return false;
        }
        if (!candidate_board.IsWalkable(spawn) || candidate_board.IsLethal(spawn)) return false;
        int guardians=0, finals=0;
        for (const auto& marker : candidate_room.GetObjectMarkers()) {
            guardians += marker.name == "guardian_door";
            finals += marker.name == "final_boss_door";
        }
        if (kind==ExplorationRoomKind::Normal && (guardians || finals)) return false;
        if (kind==ExplorationRoomKind::GuardianDoor && (guardians!=1 || finals)) return false;
        if (kind==ExplorationRoomKind::FinalBossDoor && (guardians || finals!=1)) return false;
        temp_template=std::move(candidate_template);
        next_room=std::move(candidate_room);
        next_board=std::move(candidate_board);
        return true;
    };
    bool loaded = load(selected.entry,selected.kind);
    if (!loaded) {
        if (selected.kind != ExplorationRoomKind::Normal)
            TraceLog(LOG_WARNING,"Cannot load compatible door room %s; falling back to normal",selected.entry.path.c_str());
        // Missing, malformed, misclassified or incompatible special maps fall back safely.
        auto normal = room_catalog.Candidates(ExplorationRoomKind::Normal,entrance);
        while (!normal.empty() && !loaded) {
            const auto index=static_cast<std::size_t>(GetRandomValue(0,static_cast<int>(normal.size())-1));
            auto candidate=normal[index]; normal.erase(normal.begin()+index);
            loaded=load(candidate,ExplorationRoomKind::Normal);
            if (loaded) selected={ExplorationRoomKind::Normal,std::move(candidate)};
        }
    }
    if (!loaded) { TraceLog(LOG_ERROR,"No valid compatible exploration room available"); return false; }
    SaveDoorRoom();
    room = std::move(next_room);
    board = std::move(next_board);
    room_template = std::move(temp_template);
    current_room_id = next_room_id++;
    ++exploration_rooms_visited;
    if (selected.kind == ExplorationRoomKind::GuardianDoor) {
        last_guardian_room = exploration_rooms_visited;
        discovered_guardian_encounters.push_back(selected.entry.encounter_id);
    }
    const char* category = selected.kind == ExplorationRoomKind::GuardianDoor ? "guardian door" :
                           selected.kind == ExplorationRoomKind::FinalBossDoor ? "final boss door" : "normal";
    TraceLog(LOG_INFO,"Exploration room %d [%s]: %s",exploration_rooms_visited,category,selected.entry.path.c_str());
    in_boss_room = false;
    boss_door_popup = suppress_boss_contact = false;
    boss_feedback.clear();
    projectiles.clear();
    // Unrescued soldiers are left behind when the squad changes rooms.
    detached_soldiers.clear();
    // Move the attached squad into the new room.
    TraceLog(LOG_INFO, "Resetting snake..."); 
    spawn_snake.EnterRoom(room);

    InitRoomObject();

    return true;
}

DoorSide game::GetOppositeSide(DoorSide side) {
    switch (side) {
        case DoorSide::DOWN:
            return DoorSide::UP;
            break;
        case DoorSide::UP:
            return DoorSide::DOWN;
            break;
        case DoorSide::LEFT:
            return DoorSide::RIGHT;
            break;
        case DoorSide::RIGHT:
            return DoorSide::LEFT;
            break;
        default:
            return DoorSide::INVALID;
            break;
    }
}

void game::Draw(const GameTextures& textures) {
    Camera2D ui_camera{};
    ui_camera.zoom = render_scale;
    switch (state.currentScreen) {
        case MAIN_MENU: {
            BeginMode2D(ui_camera);
            DrawMenuScreen(false, false);
            EndMode2D();
        } break;
        case PAUSE_MENU:
        case PAUSED:
        case STAGE: {
            const GridPosition head = spawn_snake.body.empty() ? GridPosition{} : spawn_snake.GetHeadPosition();
            BeginMode2D(LeaderCamera(head, camera_zoom));
            board.Draw(textures);
            if (HasLivingEnemies()) {
                for (const auto& door : room.GetExit()) {
                    const int x = door.x * cellsize + cellsize / 2;
                    const int y = door.y * cellsize + cellsize / 2;
                    DrawRectangle(x - 4, y - 6, 8, 8, BLACK);
                    DrawRectangleLines(x - 3, y - 5, 6, 6, GOLD);
                    DrawRectangle(x - 6, y - 2, 12, 9, BLACK);
                    DrawRectangle(x - 5, y - 1, 10, 7, GOLD);
                    DrawRectangle(x - 1, y + 1, 2, 3, BLACK);
                }
            }
            DrawBossDoors();
            if (healing_shard_active) {
                const int x = healing_shard_position.x * cellsize;
                const int y = healing_shard_position.y * cellsize;
                DrawPoly({x + cellsize / 2.0f, y + cellsize / 2.0f}, 4, cellsize * 0.45f, 0, menu_accent);
                DrawRectangle(x + cellsize / 2 - 1, y + 4, 2, cellsize - 8, menu_background);
                DrawRectangle(x + 4, y + cellsize / 2 - 1, cellsize - 8, 2, menu_background);
            }
            for (const auto& pickup : ground_items) {
                const int x = pickup.position.x * cellsize;
                const int y = pickup.position.y * cellsize;
                DrawRectangle(x + 1, y + 1, cellsize - 2, cellsize - 2, GOLD);
                DrawText(TextFormat("%c", pickup.item.letter), x + 3, y + 2, 12, menu_background);
            }
            DrawSpellEffects();
            DrawDetachedSoldiers(textures);
            spawn_snake.Draw(textures, soldier_animation_elapsed, !MovementLocked(), squad_outline);
            for (const auto& enemy : enemies) {
                enemy->Draw(textures, soldier_animation_elapsed);
            }
            for (const auto& soldier : spawn_snake.body) {
                if (soldier.shield_charge) DrawCircleLines(soldier.position.x * cellsize + cellsize / 2,
                    soldier.position.y * cellsize + cellsize / 2, cellsize * 0.48f, GOLD);
            }
            DrawSoldierAttacks();
            for (const auto& projectile : projectiles) projectile.Draw();
            EndMode2D();
            BeginMode2D(ui_camera);
            DrawSquadHud();
            if (state.currentScreen == PAUSE_MENU) {
                if (boss_door_popup) DrawBossDoorPopup();
                else DrawPauseMenu(&textures);
            } else if (state.currentScreen == PAUSED) {
                DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.55f));
                constexpr int pause_font_size = 32;
                CenterMenuText("Pause", (screenHeight - pause_font_size) / 2, pause_font_size, RAYWHITE);
            }
            EndMode2D();
        } break;
        case GAMEOVER: {
            BeginMode2D(ui_camera);
            DrawMenuScreen(true, restart_failed);
            EndMode2D();
        } break;
        default:
            break;
    }
}

void game::DrawSquadHud() const {
    int basic = 0;
    int veteran = 0;
    int archer = 0;
    int mage = 0;
    // The leader is body[0] and is not included in follower capacity or roles.
    for (std::size_t i = 1; i < spawn_snake.body.size(); ++i) {
        switch (spawn_snake.body[i].type) {
            case SoldierType::Basic: ++basic; break;
            case SoldierType::Veteran: ++veteran; break;
            case SoldierType::Archer: ++archer; break;
            case SoldierType::Mage: ++mage; break;
        }
    }

    DrawRectangle(0, 0, screenWidth, squad_hud_height, menu_panel);
    DrawText(TextFormat("SQUAD %d/%d",
        static_cast<int>(spawn_snake.GetFollowerCount()),
        static_cast<int>(spawn_snake.max_followers)), 16, 14, 18, menu_accent);
    DrawText(TextFormat("Basic x%d", basic), 150, 16, 16, SKYBLUE);
    DrawText(TextFormat("Veteran x%d", veteran), 265, 16, 16, ORANGE);
    DrawText(TextFormat("Archer x%d", archer), 395, 16, 16, VIOLET);
    DrawText(TextFormat("Mage x%d", mage), 515, 16, 16, SKYBLUE);

    DrawText("CIPHER", 12, 40, 12, menu_muted);
    const auto matches = inventory.CipherMatches();
    for (std::size_t i = 0; i < matches.size(); ++i) {
        if (i >= 8) break; // Full inventory/cipher details remain available in the menu.
        const int x = 72 + static_cast<int>(i) * 17;
        DrawText(TextFormat("%c", inventory.cipher[i]), x, 40, 12, matches[i] ? menu_accent : menu_muted);
    }
    DrawText(TextFormat("ITEMS %d/%d", static_cast<int>(inventory.items.size()),
             static_cast<int>(inventory.Capacity())), 222, 40, 12, menu_muted);
    const std::size_t first_item = inventory.selected >= 6 ? inventory.selected - 5 : 0;
    for (std::size_t i = first_item; i < inventory.items.size() && i < first_item + 6; ++i) {
        const int x = 322 + static_cast<int>(i - first_item) * 22;
        DrawRectangleLines(x, 35, 19, 22, i == inventory.selected ? menu_accent : menu_muted);
        DrawText(TextFormat("%c", inventory.items[i].letter), x + 5, 40, 12,
                 inventory.items[i].cooldown_remaining > 0 ? menu_muted : RAYWHITE);
    }
    DrawText(TextFormat("HEAL x%d", healing_shards), 492, 40, 16, menu_accent);
    if (inventory.selected < inventory.items.size()) {
        const auto& item = inventory.items[inventory.selected];
        if (item.category == ItemCategory::Aura)
            DrawText(TextFormat("A/D: Select  %s  -  Aura active while carried", item.name.c_str()), 12, 63, 10, menu_accent);
        else if (item.effect == ItemEffect::None)
            DrawText(TextFormat("A/D: Select  %s  -  Passive cipher item", item.name.c_str()), 12, 63, 10, menu_muted);
        else DrawText(TextFormat("A/D: Select  SPACE: Use  %s  %.1fs", item.name.c_str(), item.cooldown_remaining),
                      12, 63, 10, menu_muted);
    } else DrawText("A/D: Select   SPACE: Use   TAB: Menu", 12, 63, 10, menu_muted);
    if (item_feedback_time > 0) DrawText(item_feedback.c_str(), 400, 63, 10, menu_accent);
    DrawLine(0, squad_hud_height - 1, screenWidth, squad_hud_height - 1,
             Fade(menu_accent, 0.45f));
}

namespace {
constexpr const char* pause_tabs[] = {"SQUAD", "ITEMS", "ENEMIES", "BOSS TRAVEL", "DISPLAY"};
constexpr int pause_tab_count = sizeof(pause_tabs) / sizeof(pause_tabs[0]);
constexpr int display_tab = 4;

void DrawDisplayMenu(const GameTextures* textures, const SquadOutline& outline, bool editing_thickness) {
    DrawText("SQUAD OUTLINE", 44, 150, 18, RAYWHITE);
    DrawText("Highlights the leader, followers and waiting soldiers.", 44, 182, 14, menu_muted);

    const int selected_y = editing_thickness ? 320 : 232;
    DrawRectangle(44, selected_y, 300, 64, Fade(menu_accent, 0.16f));
    DrawRectangle(44, selected_y, 3, 64, menu_accent);
    DrawText("Color", 60, 256, 16, editing_thickness ? RAYWHITE : menu_accent);
    DrawText("Thickness", 60, 344, 16, editing_thickness ? menu_accent : RAYWHITE);
    if (!editing_thickness || outline.thickness > 1)
        DrawText("<", 184, selected_y + 24, 16, menu_accent);
    if (!editing_thickness || outline.thickness < SquadOutline::max_thickness)
        DrawText(">", 316, selected_y + 24, 16, menu_accent);

    constexpr int value_center = 255;
    const Color tint = outline.Tint();
    const int color_x = value_center - MeasureText(outline.ColorName(), 16) / 2 + (tint.a ? 14 : 0);
    if (tint.a) {
        DrawRectangle(color_x - 28, 255, 18, 18, tint);
        DrawRectangleLines(color_x - 28, 255, 18, 18, menu_muted);
    }
    DrawText(outline.ColorName(), color_x, 256, 16, RAYWHITE);
    const char* width = TextFormat("%d px", outline.thickness);
    DrawText(width, value_center - MeasureText(width, 16) / 2, 344, 16, RAYWHITE);
    if (!tint.a) DrawText("Choose a color to show outlines.", 44, 412, 12, menu_muted);

    if (textures) {
        // Use the same floor tiles and leader outline as the expedition.
        for (int y = 0; y < 3; ++y) {
            for (int x = 0; x < 4; ++x) {
                const Rectangle tile{16, (x + y) % 2 ? 16.f : 32.f, 16, 16};
                const Rectangle dest{372.f + x * 56, 224.f + y * 56, 56, 56};
                DrawTexturePro(textures->GetMapTexture(), tile, dest, {}, 0, WHITE);
            }
        }
        textures->DrawOutlinePreview({484, 354}, 2.5f, outline);
        DrawRectangleLines(372, 224, 224, 168, Fade(menu_muted, 0.55f));
    }
}
}

void game::DrawPauseMenu(const GameTextures* textures) const {
    DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.8f));
    DrawRectangle(24, 36, screenWidth - 48, screenHeight - 72, menu_panel);
    DrawText("EXPEDITION MENU", 44, 54, 20, menu_accent);
    DrawText("PAUSED", screenWidth - 108, 58, 12, menu_muted);
    for (int i = 0; i < pause_tab_count; ++i) {
        const int center = 40 + (2 * i + 1) * (screenWidth - 80) / (2 * pause_tab_count);
        DrawText(pause_tabs[i], center - MeasureText(pause_tabs[i], 14) / 2, 98, 14,
                 menu_tab == i ? menu_accent : menu_muted);
        if (menu_tab == i) DrawRectangle(center - 50, 120, 100, 2, menu_accent);
    }
    if (menu_tab == 0) {
        const std::size_t first = selected_soldier >= 8 ? selected_soldier - 7 : 0;
        for (std::size_t i = first; i < spawn_snake.body.size() && i < first + 8; ++i) {
            const Soldier& soldier = spawn_snake.body[i];
            const char* role = SoldierRole(soldier.type);
            const int y = 150 + static_cast<int>(i - first) * 32;
            if (i == selected_soldier) DrawRectangle(40, y - 4, 204, 28, Fade(menu_accent, 0.16f));
            DrawText(i == 0 ? "Leader" : TextFormat("%d. %s", static_cast<int>(i), role),
                     52, y, 16, i == selected_soldier ? menu_accent : RAYWHITE);
        }
        if (selected_soldier < spawn_snake.body.size()) {
            const Soldier& soldier = spawn_snake.body[selected_soldier];
            DrawText(selected_soldier == 0 ? "LEADER" : "FOLLOWER", 274, 152, 18, RAYWHITE);
            DrawText(TextFormat("HP: %d / %d", soldier.hp, soldier.stats.max_hp), 274, 190, 18, menu_accent);
            const char* role = SoldierRole(soldier.type);
            DrawText(selected_soldier == 0 ? "Leader details coming later." : role, 274, 222, 14, menu_muted);
            const bool can_heal = healing_shards > 0 && soldier.hp > 0 && soldier.hp < soldier.stats.max_hp;
            if (soldier_actions)
                DrawRectangle(264, selected_action == 0 ? 270 : 302, 326, 28, Fade(menu_accent, 0.12f));
            DrawText(selected_soldier == 0 ? "Detach unavailable for leader" : "Detach selected follower",
                     274, 276, 14, selected_soldier == 0 ? menu_muted : menu_accent);
            DrawText(TextFormat("Heal +%d HP (%d shards)", inventory.HasAura(ItemEffect::DawnVeil) ? 2 : 1, healing_shards), 274, 308, 14,
                     can_heal ? menu_accent : menu_muted);
            if (soldier_actions && selected_action == 1)
                DrawText(soldier.hp >= soldier.stats.max_hp ? "Already at full health." :
                         healing_shards == 0 ? "Collect a healing shard first." : "Uses one shard. Space to heal.",
                         274, 402, 12, menu_muted);
            if (confirm_detach) {
                DrawText("Leave this soldier in the room?", 274, 354, 14, ORANGE);
                DrawText("Space: Confirm   Enter: Cancel", 274, 380, 12, RAYWHITE);
            } else if (soldier_actions) {
                DrawText("Up/Down: Action   Space: Use", 274, 354, 14, menu_muted);
            }
        }
    } else if (menu_tab == 1) {
        DrawText(TextFormat("LEADER ITEMS %d / %d", static_cast<int>(inventory.items.size()),
                 static_cast<int>(inventory.Capacity())), 44, 143, 16, RAYWHITE);
        const std::size_t first = menu_item >= 6 ? menu_item - 5 : 0;
        for (std::size_t i = first; i < inventory.items.size() && i < first + 6; ++i) {
            const int y = 178 + static_cast<int>(i - first) * 30;
            if (i == menu_item) DrawRectangle(40, y - 3, 220, 26, Fade(menu_accent, 0.16f));
            DrawText(TextFormat("%d. [%c] %s", static_cast<int>(i + 1), inventory.items[i].letter,
                     inventory.items[i].name.c_str()), 48, y, 12, i == inventory.selected ? menu_accent : RAYWHITE);
        }
        if (menu_item < inventory.items.size()) {
            const auto& item = inventory.items[menu_item];
            DrawText(item.name.c_str(), 284, 150, 16, RAYWHITE);
            DrawText(TextFormat("Letter: %c", item.letter), 284, 180, 18, menu_accent);
            if (item.category == ItemCategory::Aura)
                DrawText("Aura active - does not stack", 284, 214, 14, menu_accent);
            else if (item.effect == ItemEffect::None)
                DrawText("Passive cipher item", 284, 214, 14, menu_muted);
            else DrawText(TextFormat("Cooldown: %.1f / %.1f s", item.cooldown_remaining, item.cooldown),
                          284, 214, 14, menu_muted);
            DrawItemDescription(item.description, 284, 248, 300);
            if (item.id == "cryptbound_book")
                DrawText("Clue reveal: coming later.", 284, 328, 12, menu_muted);
            DrawText("Space: Select item", 284, 356, 12, RAYWHITE);
        } else {
            DrawText("J: Filler   U: Cycle auras", 48, 185, 14, menu_muted);
            DrawText("P: Cycle spells", 48, 215, 14, menu_muted);
        }
        DrawText(TextFormat("CONSUMABLES   Healing Shards: %d", healing_shards), 44, 393, 14, menu_accent);
        DrawText("Use Heal in the Squad tab. Shards use no item slots.", 44, 422, 12, menu_muted);
    } else if (menu_tab == 2) {
        DrawEnemyMenu();
    } else if (menu_tab == display_tab) {
        DrawDisplayMenu(textures, squad_outline, editing_outline_thickness);
    } else {
        DrawBossTravelMenu();
    }
    DrawText(menu_tab == display_tab ? "Q / W: Tabs     Up / Down: Select     Left / Right: Adjust" :
             menu_tab == 2 ? "Q / W: Tabs     Up / Down: Browse enemies" :
             "Q / W: Tabs     Up / Down: Select     Space: Actions", 44, screenHeight - 92, 12, menu_muted);
    DrawText("Tab: Resume     Enter: Back / Resume", 44, screenHeight - 66, 12, menu_muted);
}

void game::ReadPauseMenuInput() {
    if (boss_door_popup) { ReadBossDoorPopupInput(); return; }
    if (IsKeyPressed(KEY_TAB)) {
        state.currentScreen = STAGE;
        soldier_actions = confirm_detach = false;
        return;
    }
    if (IsKeyPressed(KEY_ENTER)) {
        if (confirm_detach) confirm_detach = false;
        else if (soldier_actions) soldier_actions = false;
        else state.currentScreen = STAGE;
        return;
    }
    if (IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_W)) {
        menu_tab = (menu_tab + (IsKeyPressed(KEY_Q) ? pause_tab_count - 1 : 1)) % pause_tab_count;
        soldier_actions = confirm_detach = false;
        editing_outline_thickness = false;
        return;
    }
    if (menu_tab == display_tab) {
        if (IsKeyPressed(KEY_UP)) editing_outline_thickness = false;
        if (IsKeyPressed(KEY_DOWN)) editing_outline_thickness = true;
        const int change = int(IsKeyPressed(KEY_RIGHT)) - int(IsKeyPressed(KEY_LEFT));
        if (editing_outline_thickness) {
            const int value = squad_outline.thickness + change;
            if (value >= 1 && value <= SquadOutline::max_thickness) squad_outline.thickness = value;
        } else {
            const int count = SquadOutline::color_count;
            squad_outline.color_index = (squad_outline.color_index + change + count) % count;
        }
        return;
    }
    if (menu_tab == 1) {
        if (inventory.items.empty()) return;
        menu_item = std::min(menu_item, inventory.items.size() - 1);
        if (IsKeyPressed(KEY_UP) && menu_item > 0) --menu_item;
        if (IsKeyPressed(KEY_DOWN) && menu_item + 1 < inventory.items.size()) ++menu_item;
        if (IsKeyPressed(KEY_SPACE)) inventory.selected = menu_item;
        return;
    }
    if (menu_tab == 3) {
        if (boss_doors.empty()) return;
        menu_boss_door = std::min(menu_boss_door, boss_doors.size() - 1);
        if (IsKeyPressed(KEY_UP) && menu_boss_door > 0) { --menu_boss_door; boss_feedback.clear(); }
        if (IsKeyPressed(KEY_DOWN) && menu_boss_door + 1 < boss_doors.size()) { ++menu_boss_door; boss_feedback.clear(); }
        if (IsKeyPressed(KEY_SPACE)) TravelToBossDoor(menu_boss_door);
        return;
    }
    if (menu_tab == 2) {
        if (encountered_enemies.empty()) return;
        menu_enemy = std::min(menu_enemy, encountered_enemies.size() - 1);
        if (IsKeyPressed(KEY_UP) && menu_enemy > 0) --menu_enemy;
        if (IsKeyPressed(KEY_DOWN) && menu_enemy + 1 < encountered_enemies.size()) ++menu_enemy;
        return;
    }
    if (menu_tab != 0 || spawn_snake.body.empty()) return;
    selected_soldier = std::min(selected_soldier, spawn_snake.body.size() - 1);
    if (!soldier_actions) {
        if (IsKeyPressed(KEY_UP) && selected_soldier > 0) --selected_soldier;
        if (IsKeyPressed(KEY_DOWN) && selected_soldier + 1 < spawn_snake.body.size()) ++selected_soldier;
        if (IsKeyPressed(KEY_SPACE)) {
            soldier_actions = true;
            selected_action = selected_soldier == 0 ? 1 : 0;
        }
    } else {
        if (!confirm_detach && (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_DOWN)))
            selected_action = 1 - selected_action;
        if (!IsKeyPressed(KEY_SPACE)) return;
        if (selected_action == 1) {
            HealSoldier(selected_soldier);
            return;
        }
        if (selected_soldier == 0) return;
        if (!confirm_detach) confirm_detach = true;
        else {
            Soldier detached;
            if (spawn_snake.DetachFollower(selected_soldier, detached))
                detached_soldiers.push_back(std::move(detached));
            selected_soldier = std::min(selected_soldier, spawn_snake.body.size() - 1);
            soldier_actions = confirm_detach = false;
        }
    }
}

void game::DrawDetachedSoldiers(const GameTextures& textures) const {
    for (const auto& soldier : detached_soldiers) {
        if (soldier.ghost_time > 0.0f && !soldier.IsPlayingHitAnimation()) {
            float elapsed = Soldier::initial_ghost_time - soldier.ghost_time;
            if (static_cast<int>(elapsed / 0.05f) % 2 != 0) continue;
        }
        const Color tint = soldier.hp >= 3 ? WHITE : (soldier.hp == 2 ? BLUE : RED);
        textures.DrawSoldier(soldier, tint, soldier_animation_elapsed, false, squad_outline);
    }
}

void game::ReadInput() {
    switch (state.currentScreen) {
        case MAIN_MENU: {
            if (MenuButtonPressed())
            {
                state.currentScreen = STAGE;
            }
        } break;
        case STAGE: {
            if (IsKeyPressed(KEY_ESCAPE)) {
                state.currentScreen = PAUSED;
            } else if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_ENTER)) {
                state.currentScreen = PAUSE_MENU;
                selected_soldier = 0;
                soldier_actions = confirm_detach = false;
            } else {
                spawn_snake.ReadInput();
                if (IsKeyPressed(KEY_ONE)) camera_zoom = std::min(4.0f, camera_zoom + 0.5f);
                if (IsKeyPressed(KEY_TWO)) camera_zoom = std::max(1.0f, camera_zoom - 0.5f);
                if (IsKeyPressed(KEY_A)) inventory.Cycle(-1);
                if (IsKeyPressed(KEY_D)) inventory.Cycle(1);
                if (IsKeyPressed(KEY_SPACE) && !spawn_snake.IsDead() &&
                    (spawn_snake.body.empty() || spawn_snake.body.front().stun_remaining <= 0)) UseLeaderItem();
                if (IsKeyPressed(KEY_J)) SpawnTestItem();
                if (IsKeyPressed(KEY_U)) SpawnTestItem(ItemCategory::Aura);
                if (IsKeyPressed(KEY_P)) SpawnTestItem(ItemCategory::Spell);
                if (IsKeyPressed(KEY_H)) SpawnTestEnemy();
                if (IsKeyPressed(KEY_N)) SpawnTestEnemy(EnemyType::BoneHound);
                if (IsKeyPressed(KEY_M)) {
                    const EnemyType types[] = {EnemyType::SkullCrab,EnemyType::ShieldSkeleton,
                        EnemyType::TombstoneSkeleton,EnemyType::TimidGhost,EnemyType::HostileGhost,EnemyType::Necromancer};
                    auto type = types[test_enemy_sequence++ % 6];
                    if (SpawnTestEnemy(type)) {
                        item_feedback = std::string("Spawned ") + enemies.back()->GetName();
                        item_feedback_time = 2;
                    }
                }
            }
        } break;
        case PAUSED:
            if (IsKeyPressed(KEY_ESCAPE)) state.currentScreen = STAGE;
            break;
        case PAUSE_MENU: {
            ReadPauseMenuInput();
        } break;
        case GAMEOVER: {
            if (MenuButtonPressed())
            {
                if (InitGameObject()) {
                    state.currentScreen = STAGE;
                } else {
                    state.currentScreen = GAMEOVER;
                    restart_failed = true;
                    TraceLog(LOG_ERROR, "Restart failed: unable to initialize game");
                }
            }
        } break;
        default: break;
    }

}

void game::FixUpdate(float interval) {
    if (state.currentScreen != STAGE) {
        return;
    }
    if (spawn_snake.IsDead()) {
        state.currentScreen = GAMEOVER;
        return;
    }
    if (OpenBossDoorAtHead()) return;
    UpdateSpellTimers(interval);
    inventory.UpdateCooldowns(interval);
    UpdateGroundItemCooldowns(interval);
    item_feedback_time = std::max(0.0f, item_feedback_time - interval);
    // Update snake movement base on interval
    const bool movement_locked = MovementLocked();
    // Capture the lock before ticking, so the expiry tick cannot move early.
    UpdateSoldierStatuses(interval);
    bool snake_moved = !movement_locked && spawn_snake.UpdateMovement(interval, &board, HasLivingEnemies());
    spawn_snake.ReduceGhostTime(interval);
    ReduceDetachedGhostTime(interval);
    soldier_animation_elapsed += interval;
    // check snake collision with wall
    if (snake_moved)
    {
        GridPosition head_pos = spawn_snake.GetHeadPosition();
        //// move to game over
        if (!board.IsWalkable(head_pos)) {
            state.currentScreen = GAMEOVER;
            return;
        }
        if (board.IsLethal(head_pos)) {
            state.currentScreen = GAMEOVER;
            return;
        }
        if (OpenBossDoorAtHead()) return;
        // Check snake move to exit door
        if (board.IsDoor(head_pos)) {
            // check door side
            DoorSide exit_side = room.GetDoorSide(head_pos);
            // call change room function
            if (exit_side != DoorSide::INVALID) {
                TraceLog(LOG_INFO, "Snake reached exit door %d", exit_side);
                
                // adding transition logic
                Transition(exit_side);
                return; // stop process other gameobject for prepare next room
            }
        }
        HandleSoldierRescue();
        CollectHealingShard();
        CollectCombatItem();

    }
    // process enemy
    // collect enemy attack
    std::vector<EnemyAction> actions_list;
    std::vector<std::pair<GridPosition,std::uint64_t>> summon_requests;
    Board enemy_board = board;
    for (int x = 0; x < board.GetWidth(); ++x)
        for (int y = 0; y < board.GetHeight(); ++y)
            if (SpellBlocksEnemy({x, y})) enemy_board.SetCell({x, y}, WALL);
    for(auto& enemy: enemies) {
        if (enemy->IsDead()) continue;
        enemy->SetDetectionReduction(inventory.HasAura(ItemEffect::GraveShade) ? 1 : 0);
        std::vector<GridPosition> occupied;
        for (const auto& other : enemies)
            if (other.get() != enemy.get() && !other->IsDead()) occupied.push_back(other->GetPosition());
        enemy->living_summons = std::count_if(enemies.begin(),enemies.end(),[&](const std::unique_ptr<Enemy>& other) {
            return !other->IsDead() && other->summon_owner == enemy->GetId();
        });
        EnemyAction action = enemy->Update(enemy_board, spawn_snake, detached_soldiers, interval, occupied);
        for (auto cell : action.summons) summon_requests.push_back({cell,enemy->GetId()});
        if (!action.attack_zone.empty() || !action.projectiles.empty() || !action.summons.empty()) {
            actions_list.push_back(action);
        }
    }
    for (const auto& request : summon_requests) {
        const auto cell = request.first;
        if (!enemy_board.IsWalkable(cell) || enemy_board.IsLethal(cell) ||
            std::any_of(enemies.begin(),enemies.end(),[&](const std::unique_ptr<Enemy>& e) {return !e->IsDead() && e->GetPosition()==cell;})) continue;
        auto summoned = std::make_unique<Enemy>(cell,EnemyType::ShieldSkeleton);
        summoned->summon_owner = request.second;
        RecordEnemyEncounter(summoned->GetType());
        enemies.push_back(std::move(summoned));
    }
    // Observe after enemy movement; collect both sides before applying damage.
    std::vector<SoldierAction> soldier_actions;
    for (std::size_t i = 1; i < spawn_snake.body.size(); ++i) {
        SoldierAction action = spawn_snake.body[i].UpdateCombat(enemies, true, interval);
        if (inventory.HasAura(ItemEffect::HollowNight) && spawn_snake.body[i].hp == 1) {
            if (action.damage > 0) ++action.damage;
            for (auto& shot : action.projectiles) ++shot.damage;
        }
        if (!action.attack_zone.empty() || !action.projectiles.empty()) soldier_actions.push_back(action);
    }
    for (auto& soldier : detached_soldiers) {
        SoldierAction action = soldier.UpdateCombat(enemies, false, interval);
        if (inventory.HasAura(ItemEffect::HollowNight) && soldier.hp == 1) {
            if (action.damage > 0) ++action.damage;
            for (auto& shot : action.projectiles) ++shot.damage;
        }
        if (!action.attack_zone.empty() || !action.projectiles.empty()) soldier_actions.push_back(action);
    }
    // process enemy attack
    for (const auto& action : actions_list) {
        ProcessEnemyAttack(action);
        if (state.currentScreen == GAMEOVER) {
            return;
        }
    }

    // Existing arrows move first; new arrows begin traveling next fixed update.
    UpdateProjectiles(interval);
    if (state.currentScreen != STAGE) return;
    // New enemy arrows, like follower arrows, begin moving next fixed update.
    for (const auto& action : actions_list) SpawnProjectiles(action.projectiles);
    // Released strikes survive an attacker's death, unless the leader's death ended the run.
    for (const auto& action : soldier_actions) ProcessSoldierAttack(action);

    UpdateBloomAttacks(interval);
    // remove dead enemies
    CleanupDeadEnemies();
    if (!in_boss_room) UpdateRecruitSpawning(interval);
}

void game::ProcessSoldierAttack(const SoldierAction& action) {
    if (state.currentScreen != STAGE) return;
    if (action.damage > 0) {
        for (const auto& cell : action.attack_zone) DamageEnemyAt(cell, action.damage, 0, action.origin);
    }
    SpawnProjectiles(action.projectiles);
}

void game::SpawnProjectiles(const std::vector<ProjectileSpawn>& spawns) {
    if (state.currentScreen != STAGE) return;
    for (const auto& spawn : spawns) {
        if (spawn.damage <= 0 || spawn.speed <= 0.0f || spawn.max_distance <= 0 ||
            !std::isfinite(spawn.speed * cellsize) || !std::isfinite(spawn.direction.x) ||
            !std::isfinite(spawn.direction.y) || !std::isfinite(Vector2LengthSqr(spawn.direction)) ||
            Vector2LengthSqr(spawn.direction) <= 0 || !std::isfinite(spawn.radius) || spawn.radius < 0 ||
            BlocksProjectile(spawn.position)) continue;
        projectiles.emplace_back(spawn);
    }
}

// Arrow terrain differs from walking: gaps can be crossed, empty/outside cells cannot.
bool game::BlocksProjectile(GridPosition cell) const {
    if (!board.IsInside(cell)) return true;
    CellType type = board.GetCellType(cell);
    return type == WALL || type == NONE || SpellBlocksEnemy(cell);
}

// Resolve one enemy hit without erasing during attack processing.
bool game::DamageEnemyAt(GridPosition cell, int damage, float slow_duration, GridPosition origin) {
    for (auto& enemy : enemies) {
        if (!enemy->IsDead() && enemy->GetPosition() == cell) {
            enemy->TakeDamage(damage, origin);
            if (slow_duration > 0 && !enemy->IsDead()) enemy->ApplySlow(slow_duration);
            return true;
        }
    }
    return false;
}

// Sweep the circular projectile over the whole frame segment, resolving the earliest hit.
void game::UpdateProjectiles(float delta_time) {
    if (delta_time <= 0 || !std::isfinite(delta_time)) return;
    for (auto it = projectiles.begin(); it != projectiles.end();) {
        if (it->remaining_distance <= 0) { it = projectiles.erase(it); continue; }
        const float distance = std::min(it->remaining_distance, it->speed * delta_time);
        const Vector2 end = Vector2Add(it->position, Vector2Scale(it->direction, distance));
        float earliest = 1;
        bool collision = false;
        Enemy* victim = nullptr;
        bool soldier_hit = false;
        GridPosition soldier_cell;
        const int left = std::max(-1, static_cast<int>(std::floor((std::min(it->position.x, end.x) - it->radius) / cellsize)));
        const int right = std::min(board.GetWidth(), static_cast<int>(std::floor((std::max(it->position.x, end.x) + it->radius) / cellsize)));
        const int top = std::max(-1, static_cast<int>(std::floor((std::min(it->position.y, end.y) - it->radius) / cellsize)));
        const int bottom = std::min(board.GetHeight(), static_cast<int>(std::floor((std::max(it->position.y, end.y) + it->radius) / cellsize)));
        for (int x = left; x <= right; ++x) for (int y = top; y <= bottom; ++y) {
            if (!BlocksProjectile({x, y})) continue;
            float hit;
            if (SweepCircleRect(it->position, end, it->radius,
                {static_cast<float>(x * cellsize), static_cast<float>(y * cellsize), static_cast<float>(cellsize), static_cast<float>(cellsize)}, hit) &&
                (!collision || hit <= earliest)) {
                earliest = hit; collision = true;
            }
        }
        if (it->hostile) {
            const auto check_soldiers = [&](const std::vector<Soldier>& soldiers) {
                for (const auto& soldier : soldiers) {
                    if (soldier.hp <= 0) continue;
                    const auto cell = soldier.position;
                    float hit;
                    if (SweepCircleRect(it->position, end, it->radius,
                        {static_cast<float>(cell.x * cellsize), static_cast<float>(cell.y * cellsize), static_cast<float>(cellsize), static_cast<float>(cellsize)}, hit) &&
                        (!collision || hit < earliest - 1e-6f)) {
                        earliest = hit; collision = true; soldier_hit = true; soldier_cell = cell;
                    }
                }
            };
            check_soldiers(spawn_snake.body); // Tied overlaps prefer attached head-to-tail order.
            check_soldiers(detached_soldiers);
        } else {
        for (const auto& enemy : enemies) {
            if (enemy->IsDead()) continue;
            const GridPosition cell = enemy->GetPosition();
            float hit;
            if (SweepCircleRect(it->position, end, it->radius,
                {static_cast<float>(cell.x * cellsize), static_cast<float>(cell.y * cellsize), static_cast<float>(cellsize), static_cast<float>(cellsize)}, hit) &&
                (!collision || hit < earliest - 1e-6f)) {
                earliest = hit; collision = true; victim = enemy.get();
            }
        }
        }
        it->position = Vector2Lerp(it->position, end, earliest);
        it->remaining_distance = std::max(0.0f, it->remaining_distance - distance * earliest);
        if (victim) {
            const GridPosition source{static_cast<int>(std::floor((it->position.x-it->direction.x*cellsize)/cellsize)),
                                      static_cast<int>(std::floor((it->position.y-it->direction.y*cellsize)/cellsize))};
            const int previous_hp = victim->GetHp();
            victim->TakeDamage(it->damage, source);
            if (it->hit_effect == HitEffect::Burn && !victim->IsDead() && victim->GetHp() < previous_hp)
                victim->ApplyBurn(source);
            if (it->slow_duration > 0 && !victim->IsDead()) victim->ApplySlow(it->slow_duration);
        }
        if (soldier_hit) {
            EnemyAction action;
            action.attack_zone={soldier_cell}; action.damage=it->damage; action.hit_effect=it->hit_effect;
            ProcessEnemyAttack(action);
        }
        if (collision || it->remaining_distance <= 0) it = projectiles.erase(it);
        else ++it;
        if (state.currentScreen == GAMEOVER) return;
    }
}

void game::DrawSoldierAttacks() const {
    for (const auto* group : {&spawn_snake.body,&detached_soldiers}) for (const auto& soldier : *group) {
        const char* label = soldier.stun_remaining>0 ? "ST" : soldier.attack_disabled_remaining>0 ? "X" :
                            soldier.binding_remaining>0 ? "B" : nullptr;
        if (label) DrawText(label,soldier.position.x*cellsize,soldier.position.y*cellsize-8,10,YELLOW);
    }
    for (std::size_t i = 1; i < spawn_snake.body.size(); ++i) {
        spawn_snake.body[i].DrawAttack();
    }
    for (const auto& soldier : detached_soldiers) {
        if (soldier.CanAttack(false)) soldier.DrawAttack();
    }
}

void game::ProcessEnemyAttack(const EnemyAction& action) {
    if (state.currentScreen != STAGE) return;

    for (const auto& cell : action.attack_zone) {
        const auto attached = std::find_if(spawn_snake.body.begin(),spawn_snake.body.end(),
            [&](const Soldier& soldier) {return soldier.hp>0 && soldier.position==cell;});
        const bool attached_at_cell = attached != spawn_snake.body.end();
        auto waiting = std::find_if(detached_soldiers.begin(),detached_soldiers.end(),
            [&](const Soldier& soldier) {return soldier.hp>0 && soldier.position==cell;});
        Soldier* victim = attached_at_cell ? &*attached : waiting!=detached_soldiers.end() ? &*waiting : nullptr;
        if (victim && action.damage>0 && victim->ghost_time<=0 && !victim->shield_charge &&
            (!attached_at_cell || !spawn_snake.IsInvicible())) {
            if (action.hit_effect==HitEffect::CrabStun) {
                if (attached_at_cell && attached==spawn_snake.body.begin()) {
                    for (auto& soldier : spawn_snake.body) {
                        soldier.stun_remaining=std::max(soldier.stun_remaining,2.f); soldier.CancelAttack();
                    }
                } else {
                    victim->attack_disabled_remaining=std::max(victim->attack_disabled_remaining,3.f);
                    victim->CancelAttack();
                }
            } else if (action.hit_effect==HitEffect::Binding) {
                victim->binding_remaining=std::max(victim->binding_remaining,2.f);
            }
        }
        if (attached_at_cell) {
            std::vector<Soldier> detached = spawn_snake.DamageNode(cell, action.damage);
            detached_soldiers.insert(detached_soldiers.end(), detached.begin(), detached.end());
        } else {
            DamageDetachedSoldier(cell, action.damage);
        }

        if (spawn_snake.IsDead()) {
            state.currentScreen = GAMEOVER;
            return;
        }
    }
}

void game::DamageDetachedSoldier(GridPosition position, int damage) {
    if (damage <= 0) return;

    for (auto it = detached_soldiers.begin(); it != detached_soldiers.end(); ++it) {
        if (it->hp <= 0 || !(it->position == position)) continue;
        if (it->ghost_time > 0.0f) return;
        if (it->shield_charge) {
            it->shield_charge = false;
            it->lost_hp_on_last_hit = false;
            it->ghost_time = Soldier::initial_ghost_time;
            return;
        }

        it->hp -= damage;
        if (it->hp <= 0) {
            detached_soldiers.erase(it);
        } else {
            it->lost_hp_on_last_hit = true;
            it->ghost_time = Soldier::initial_ghost_time;
        }
        return; // One victim per cell, including when that victim dies.
    }
}

void game::ReduceDetachedGhostTime(float delta_time) {
    for (auto& soldier : detached_soldiers) {
        soldier.ghost_time = std::max(0.0f, soldier.ghost_time - delta_time);
    }
}

void game::HandleSoldierRescue() {
    const GridPosition head_pos = spawn_snake.GetHeadPosition();
    for (auto it = detached_soldiers.begin(); it != detached_soldiers.end(); ++it) {
        if (it->hp > 0 && it->position == head_pos) {
            if (spawn_snake.AttachSoldier(*it)) {
                detached_soldiers.erase(it);
            }
            // Rescue at most one soldier per leader movement step.
            return;
        }
    }
}

// Reservoir sampling selects uniformly among valid cells without random retry loops.
bool game::FindRecruitSpawnCell(GridPosition& cell) const {
    int candidates = 0;
    for (int x = 0; x < board.GetWidth(); ++x) {
        for (int y = 0; y < board.GetHeight(); ++y) {
            GridPosition candidate = {x, y};
            if (board.GetCellType(candidate) != GROUND) continue;
            if (healing_shard_active && candidate == healing_shard_position) continue;
            if (std::any_of(boss_doors.begin(), boss_doors.end(), [&](const BossDoor& door) {
                return door.room_id == current_room_id && door.position == candidate;
            })) continue;
            if (SpellBlocksEnemy(candidate)) continue;
            if (std::any_of(world_spells.begin(), world_spells.end(), [candidate](const WorldSpell& spell) {
                return spell.effect == ItemEffect::GraveBloom && spell.cells.front() == candidate;
            })) continue;
            if (std::any_of(ground_items.begin(), ground_items.end(),
                [&](const GroundItem& item) { return item.position == candidate; })) continue;
            bool occupied = std::any_of(spawn_snake.body.begin(), spawn_snake.body.end(),
                [&](const Soldier& soldier) { return soldier.position == candidate; });
            occupied = occupied || std::any_of(detached_soldiers.begin(), detached_soldiers.end(),
                [&](const Soldier& soldier) { return soldier.hp > 0 && soldier.position == candidate; });
            occupied = occupied || std::any_of(enemies.begin(), enemies.end(),
                [&](const std::unique_ptr<Enemy>& enemy) {
                    return !enemy->IsDead() && enemy->GetPosition() == candidate;
                });
            if (!occupied && GetRandomValue(1, ++candidates) == 1) cell = candidate;
        }
    }
    return candidates > 0;
}

// Extend this terrain multiplier when recruit-friendly terrain is introduced.
float game::GetRecruitSpawnChance(GridPosition cell) const {
    float terrain_multiplier = board.GetCellType(cell) == GROUND ? 1.0f : 0.0f;
    return std::max(0.0f, std::min(1.0f,
        recruit_spawn.base_chance * terrain_multiplier * recruit_spawn.skill_multiplier));
}

bool game::HasLivingEnemies() const {
    return std::any_of(enemies.begin(), enemies.end(),
        [](const std::unique_ptr<Enemy>& enemy) { return !enemy->IsDead(); });
}

// One scheduled attempt, independent of pickup/death; blocked attempts never build a backlog.
void game::UpdateRecruitSpawning(float delta_time) {
    if (recruit_spawn.interval <= 0.0f) {
        recruit_spawn_elapsed = 0.0f;
        return;
    }
    recruit_spawn_elapsed += std::max(0.0f, delta_time);
    if (recruit_spawn_elapsed < recruit_spawn.interval) return;
    recruit_spawn_elapsed = 0.0f;

    if (!HasLivingEnemies() || !spawn_snake.HasFollowerCapacity()) return;
    const auto waiting = std::count_if(detached_soldiers.begin(), detached_soldiers.end(),
        [](const Soldier& soldier) { return soldier.hp > 0; });
    if (static_cast<std::size_t>(waiting) >= recruit_spawn.max_waiting) return;

    GridPosition cell;
    if (!FindRecruitSpawnCell(cell)) return;
    if (GetRandomValue(0, 9999) >= GetRecruitSpawnChance(cell) * 10000.0f) return;

    int total_weight = 0;
    for (const auto& entry : recruit_spawn.type_weights) total_weight += std::max(0, entry.second);
    if (total_weight <= 0) return;
    int roll = GetRandomValue(1, total_weight);
    for (const auto& entry : recruit_spawn.type_weights) {
        roll -= std::max(0, entry.second);
        if (roll <= 0) {
            Soldier recruit(entry.first);
            recruit.position = cell;
            detached_soldiers.push_back(recruit);
            return;
        }
    }
}

void game::CleanupDeadEnemies() {
    enemies.erase(
        std::remove_if(
            enemies.begin(),
            enemies.end(),
            [](const std::unique_ptr<Enemy>& enemy) {
                return enemy->IsDead();
            }
        ),
        enemies.end()
    );
}




bool game::MovementLocked() const {
    return std::any_of(spawn_snake.body.begin(),spawn_snake.body.end(),[](const Soldier& s) {
        return s.hp>0 && (s.stun_remaining>0 || s.binding_remaining>0);
    });
}
void game::UpdateSoldierStatuses(float dt) {
    for (auto* group : {&spawn_snake.body,&detached_soldiers}) for (auto& s : *group) {
        s.stun_remaining=std::max(0.f,s.stun_remaining-dt);
        s.attack_disabled_remaining=std::max(0.f,s.attack_disabled_remaining-dt);
        s.binding_remaining=std::max(0.f,s.binding_remaining-dt);
    }
}

void game::RecordEnemyEncounter(EnemyType type) {
    if (std::find(encountered_enemies.begin(), encountered_enemies.end(), type) == encountered_enemies.end())
        encountered_enemies.push_back(type);
}

void game::DrawEnemyMenu() const {
    DrawText(TextFormat("ENCOUNTERED %d", static_cast<int>(encountered_enemies.size())), 44, 143, 16, RAYWHITE);
    if (encountered_enemies.empty()) {
        DrawText("No enemies encountered yet.", 52, 190, 16, menu_muted);
        DrawText("Explore rooms to discover enemy information.", 52, 222, 12, menu_muted);
        return;
    }
    constexpr std::size_t visible_rows = 6;
    const std::size_t selected = std::min(menu_enemy, encountered_enemies.size() - 1);
    const std::size_t first = selected >= visible_rows ? selected - visible_rows + 1 : 0;
    DrawLine(270, 143, 270, 442, Fade(menu_muted, .3f));
    for (std::size_t i = first; i < encountered_enemies.size() && i < first + visible_rows; ++i) {
        const auto& info = GetEnemyInfo(encountered_enemies[i]);
        const int y = 182 + static_cast<int>(i - first) * 36;
        if (i == selected) DrawRectangle(40, y - 6, 220, 30, Fade(menu_accent, .16f));
        DrawRectangle(48, y, 12, 12, info.color);
        DrawText(info.name, 70, y, 12, i == selected ? menu_accent : RAYWHITE);
    }
    DrawText(TextFormat("%d / %d", static_cast<int>(selected + 1), static_cast<int>(encountered_enemies.size())),
             48, 408, 12, menu_muted);
    if (encountered_enemies.size() > visible_rows)
        DrawText("Up / Down to scroll", 48, 430, 12, menu_muted);

    const auto& info = GetEnemyInfo(encountered_enemies[selected]);
    DrawRectangle(284, 149, 14, 14, info.color);
    DrawText(info.name, 306, 148, 16, RAYWHITE);
    DrawText(TextFormat("Base HP: %d", info.base_hp), 284, 180, 16, menu_accent);
    // Sections wrap and return their height so longer entries cannot overlap.
    const auto section = [](const char* label, const char* text, int y) {
        DrawText(label, 284, y, 12, menu_accent);
        y += 18;
        std::istringstream words(text);
        std::string word, line;
        while (words >> word) {
            const auto candidate = line.empty() ? word : line + " " + word;
            if (!line.empty() && MeasureText(candidate.c_str(), 12) > 300) {
                DrawText(line.c_str(), 284, y, 12, menu_muted);
                y += 16;
                line = word;
            } else line = candidate;
        }
        if (!line.empty()) { DrawText(line.c_str(), 284, y, 12, menu_muted); y += 16; }
        return y + 10;
    };
    int y = section("ATTACK", info.attack, 212);
    y = section("EFFECTS / DEFENSE", info.effects, y);
    section("WEAKNESS", info.weakness, y);
}
