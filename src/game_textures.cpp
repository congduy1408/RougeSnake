#include "include/game_textures.h"
#include "include/soldier.h"
#include <cmath>

namespace {
constexpr int soldier_frame_size = 64;
constexpr double idle_walk_fps = 7.0;
// At 2x room zoom, each character pixel covers 3 x 3 render pixels.
constexpr float character_scale = 1.5f / render_scale;
struct SoldierSheetLayout {
    int idle_frames;
    int run_frames;
    int prepare_frames;
    int release_frames;
    int hit_frames;
    float feet_x;
    float feet_y;

    constexpr int AttackStart() const { return idle_frames + run_frames; }
    constexpr int HitStart() const { return AttackStart() + prepare_frames + release_frames; }
    constexpr int TotalFrames() const { return HitStart() + hit_frames; }
};

// Vertical export order: idle, run, attack, hit.
// leader.aseprite frames 3-12 skip the tmp tag.
constexpr SoldierSheetLayout leader_layout{3, 5, 0, 0, 2, 31.0f, 46.0f};
constexpr SoldierSheetLayout archer_layout{3, 5, 2, 2, 2, 33.0f, 45.0f};
constexpr SoldierSheetLayout mage_layout{3, 4, 1, 2, 2, 30.0f, 46.0f};
// Vertical export order: idea 2, run 2, attack.
constexpr int swordsman_idle_frames = 3;
constexpr int swordsman_run_frames = 6;
constexpr int swordsman_prepare_frames = 2;
constexpr int swordsman_swing_frames = 5;
constexpr int swordsman_attack_start = swordsman_idle_frames + swordsman_run_frames;
constexpr int swordsman_total_frames = swordsman_attack_start +
                                      swordsman_prepare_frames + swordsman_swing_frames;

bool LoadCharacterSheet(Texture2D& sheet, const char* path, int frames) {
    sheet = LoadTexture(path);
    if (!IsTextureValid(sheet) || sheet.width != soldier_frame_size ||
        sheet.height != soldier_frame_size * frames) {
        TraceLog(LOG_ERROR, "Invalid character animation sheet: %s", path);
        return false;
    }
    SetTextureFilter(sheet, TEXTURE_FILTER_POINT);
    return true;
}

int PhaseFrame(float elapsed, float duration, int frames) {
    const float progress = duration > 0.0f ? elapsed / duration : 0.0f;
    return std::min(frames - 1, int(progress * frames));
}
}

bool GameTextures::LoadAll() {
    gametexture = LoadTexture("sprite/game_sprite.png");
    if (!IsTextureValid(gametexture)) {
        UnLoadAll();
        return false;
    }
    SetTextureFilter(gametexture, TEXTURE_FILTER_POINT);
    map_texture = LoadTexture("sprite/maptile.png");
    if (!IsTextureValid(map_texture) || map_texture.width < 64 || map_texture.height < 48) {
        TraceLog(LOG_ERROR, "Invalid map atlas: sprite/maptile.png");
        UnLoadAll();
        return false;
    }
    SetTextureFilter(map_texture, TEXTURE_FILTER_POINT);
    if (!LoadCharacterSheet(bone_hound_sheet, "sprite/bone_hound.png", 15) ||
        !LoadCharacterSheet(skeleton_archer_sheet, "sprite/skeleton_archer.png", 16) ||
        !LoadCharacterSheet(undead_sheet, "sprite/undead.png", 18) ||
        !LoadCharacterSheet(leader_sheet, "sprite/leader.png", leader_layout.TotalFrames()) ||
        !LoadCharacterSheet(archer_sheet, "sprite/archer.png", archer_layout.TotalFrames()) ||
        !LoadCharacterSheet(mage_sheet, "sprite/mage.png", mage_layout.TotalFrames()) ||
        !LoadCharacterSheet(swordsman_sheet, "sprite/swordsman.png", swordsman_total_frames)) {
        UnLoadAll();
        return false;
    }
    return true;
}
void GameTextures::UnLoadAll() {
    if (IsTextureValid(gametexture)) UnloadTexture(gametexture);
    gametexture = {};
    if (IsTextureValid(map_texture)) UnloadTexture(map_texture);
    map_texture = {};
    if (IsTextureValid(bone_hound_sheet)) UnloadTexture(bone_hound_sheet);
    bone_hound_sheet = {};
    if (IsTextureValid(skeleton_archer_sheet)) UnloadTexture(skeleton_archer_sheet);
    skeleton_archer_sheet = {};
    if (IsTextureValid(undead_sheet)) UnloadTexture(undead_sheet);
    undead_sheet = {};
    if (IsTextureValid(leader_sheet)) UnloadTexture(leader_sheet);
    leader_sheet = {};
    if (IsTextureValid(archer_sheet)) UnloadTexture(archer_sheet);
    archer_sheet = {};
    if (IsTextureValid(mage_sheet)) UnloadTexture(mage_sheet);
    mage_sheet = {};
    if (IsTextureValid(swordsman_sheet)) UnloadTexture(swordsman_sheet);
    swordsman_sheet = {};
}

static void DrawEnemyFrame(Texture2D sheet, GridPosition position, int frame, bool face_left,
                           float feet_x, float feet_y, float scale = character_scale) {
    constexpr float size = soldier_frame_size;
    const Rectangle source{0, frame * size, face_left ? size : -size, size};
    const Rectangle destination{(position.x + 0.5f) * cellsize, (position.y + 1.0f) * cellsize,
                                size * scale, size * scale};
    const Vector2 origin{(face_left ? feet_x : size - feet_x) * scale,
                         feet_y * scale};
    DrawTexturePro(sheet, source, destination, origin, 0, WHITE);
}

void GameTextures::DrawUndead(GridPosition position, int frame, bool face_left) const {
    DrawEnemyFrame(undead_sheet, position, frame, face_left, 32, 48);
}

void GameTextures::DrawBoneHound(GridPosition position, int frame, bool face_left) const {
    DrawEnemyFrame(bone_hound_sheet, position, frame, face_left, 32, 41);
}

void GameTextures::DrawSkeletonArcher(GridPosition position, int frame, bool face_left) const {
    // Scale the 23-pixel idle pose to roughly 31 pixels, keeping the feet fixed.
    constexpr float skeleton_scale = character_scale * (4.0f / 3.0f);
    DrawEnemyFrame(skeleton_archer_sheet, position, frame, face_left, 31, 44, skeleton_scale);
}

void GameTextures::DrawLeader(const Soldier& leader, Color tint, double elapsed, bool moving) const {
    constexpr auto layout = leader_layout;
    const int frames = moving ? layout.run_frames : layout.idle_frames;
    int frame = (moving ? layout.idle_frames : 0) + int(std::fmod(elapsed * idle_walk_fps, frames));
    if (leader.IsPlayingHitAnimation(true)) {
        frame = layout.HitStart() +
                PhaseFrame(Soldier::initial_ghost_time - leader.ghost_time,
                           Soldier::hit_animation_duration, layout.hit_frames);
    }
    constexpr float size = soldier_frame_size;
    const bool face_left = leader.cur_dir == dir_left;
    const Rectangle source{0, frame * size, face_left ? size : -size, size};
    const Rectangle destination{(leader.position.x + 0.5f) * cellsize,
                                (leader.position.y + 1.0f) * cellsize,
                                size * character_scale, size * character_scale};
    const Vector2 origin{(face_left ? layout.feet_x : size - layout.feet_x) * character_scale,
                         layout.feet_y * character_scale};
    DrawTexturePro(leader_sheet, source, destination, origin, 0, tint);
}

void GameTextures::DrawSoldier(const Soldier& soldier, Color tint, double elapsed, bool moving) const {
    if (soldier.type == SoldierType::Archer || soldier.type == SoldierType::Mage) {
        DrawRangedSoldier(soldier, tint, elapsed, moving);
    } else {
        DrawSwordsman(soldier, tint, elapsed, moving);
    }
}

void GameTextures::DrawSwordsman(const Soldier& soldier, Color tint, double elapsed, bool moving) const {
    const bool preparing = soldier.attack_phase == AttackPhase::Prepare;
    const bool swinging = soldier.attack_phase == AttackPhase::Attack;
    const int aim_x = soldier.attack_direction.x;
    const bool face_left = (preparing || swinging) && aim_x != 0
        ? aim_x < 0 : soldier.cur_dir == dir_left;
    int frame;
    if (preparing) {
        frame = swordsman_attack_start +
                PhaseFrame(soldier.phase_elapsed, soldier.stats.prepare_duration, swordsman_prepare_frames);
    } else if (swinging) {
        frame = swordsman_attack_start + swordsman_prepare_frames +
                PhaseFrame(soldier.phase_elapsed, soldier.stats.attack_duration, swordsman_swing_frames);
    } else {
        const int frames = moving ? swordsman_run_frames : swordsman_idle_frames;
        const int start = moving ? swordsman_idle_frames : 0;
        frame = start + int(std::fmod(elapsed * idle_walk_fps, frames));
    }

    // The authored pose faces left. Mirror both the sprite and its feet anchor.
    constexpr float crop_width = 26.0f;
    constexpr float crop_height = 29.0f;
    constexpr float feet_x = 16.0f;
    const Rectangle source = {
        15.0f, 14.0f + frame * soldier_frame_size, face_left ? crop_width : -crop_width, crop_height
    };
    const Rectangle destination = {
        (soldier.position.x + 0.5f) * cellsize, (soldier.position.y + 1.0f) * cellsize,
        crop_width * character_scale, crop_height * character_scale
    };
    const Vector2 origin = {(face_left ? feet_x : crop_width - feet_x) * character_scale, destination.height};
    DrawTexturePro(swordsman_sheet, source, destination, origin, 0.0f, tint);
}

void GameTextures::DrawRangedSoldier(const Soldier& soldier, Color tint, double elapsed, bool moving) const {
    const bool is_mage = soldier.type == SoldierType::Mage;
    const auto& layout = is_mage ? mage_layout : archer_layout;
    const auto& sheet = is_mage ? mage_sheet : archer_sheet;
    const bool playing_hit = soldier.IsPlayingHitAnimation();
    const bool preparing = soldier.attack_phase == AttackPhase::Prepare;
    const bool releasing = soldier.attack_phase == AttackPhase::Attack;
    const float aim_x = soldier.ranged_aim.x;
    const bool face_left = !playing_hit && (preparing || releasing) && aim_x != 0.0f
        ? aim_x < 0.0f : soldier.cur_dir == dir_left;

    int frame;
    if (playing_hit) {
        frame = layout.HitStart() +
                PhaseFrame(Soldier::initial_ghost_time - soldier.ghost_time,
                           Soldier::hit_animation_duration, layout.hit_frames);
    } else if (preparing) {
        frame = layout.AttackStart() +
                PhaseFrame(soldier.phase_elapsed, soldier.stats.prepare_duration, layout.prepare_frames);
    } else if (releasing) {
        frame = layout.AttackStart() + layout.prepare_frames +
                PhaseFrame(soldier.phase_elapsed, soldier.stats.attack_duration, layout.release_frames);
    } else {
        const int frames = moving ? layout.run_frames : layout.idle_frames;
        const int start = moving ? layout.idle_frames : 0;
        frame = start + int(std::fmod(elapsed * idle_walk_fps, frames));
    }

    // Keep the full frame for authored effects and anchor each character at its feet.
    constexpr float frame_size = soldier_frame_size;
    const Rectangle source = {0.0f, frame * frame_size, face_left ? frame_size : -frame_size, frame_size};
    const Rectangle destination = {
        (soldier.position.x + 0.5f) * cellsize, (soldier.position.y + 1.0f) * cellsize,
        frame_size * character_scale, frame_size * character_scale
    };
    const Vector2 origin = {(face_left ? layout.feet_x : frame_size - layout.feet_x) * character_scale,
                            layout.feet_y * character_scale};
    DrawTexturePro(sheet, source, destination, origin, 0.0f, tint);
}

const Texture2D& GameTextures::GetTexture() const{
    return gametexture;
}
Rectangle GameTextures::GetSpriteRect(SpriteID id) const{
    switch (id) {
        case SpriteID::SNAKE_HEAD:
            return {32, 0, 16, 16};
        case SpriteID::SNAKE_BODY:
            return {16, 0, 16, 16};
        case SpriteID::SNAKE_TAIL:
            return {0, 0, 16, 16};
        case SpriteID::SNAKE_TURN:
            return {48, 0, 16, 16};
        case SpriteID::WALL:
            return {0, 16, 16, 16};
        case SpriteID::GROUND:
            return {16, 16, 16, 16};
        case SpriteID::GAP:
            return {32, 16, 16, 16};
        case SpriteID::DOOR:
            return {0, 64, 16, 16};
        case SpriteID::ENTRANCE:
            return {0, 64, 16, 16};
        case SpriteID::FOOD:
            return {16, 32, 16, 16};
        default:
            return {0, 0, 0, 0};
    }
}
