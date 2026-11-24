#include "include/game_textures.h"
#include "include/soldier.h"
#include <cmath>

namespace {
enum ArcherClip { Idle, Run, ReadyBow, Charge, Release, Hit };
struct ArcherSheet {
    const char* path;
    int frames;
};

constexpr ArcherSheet sheets[] = {
    {"sprite/Character Pack 10/Archer/idle.png", 5},
    {"sprite/Character Pack 10/Archer/run.png", 4},
    {"sprite/Character Pack 10/Archer/attack ready.png", 2},
    {"sprite/Character Pack 10/Archer/attack charge.png", 4},
    {"sprite/Character Pack 10/Archer/attack release.png", 4},
    {"sprite/Character Pack 10/Archer/hit.png", 2}
};
constexpr int frame_width = 81;
constexpr int frame_height = 76;
constexpr int swordsman_frame_size = 64;
// Vertical export order: idea 2, run 2, attack.
constexpr int swordsman_idle_frames = 3;
constexpr int swordsman_run_frames = 6;
constexpr int swordsman_prepare_frames = 2;
constexpr int swordsman_swing_frames = 5;
constexpr int swordsman_attack_start = swordsman_idle_frames + swordsman_run_frames;
constexpr int swordsman_total_frames = swordsman_attack_start +
                                      swordsman_prepare_frames + swordsman_swing_frames;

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
    for (std::size_t i = 0; i < archer_sheets.size(); ++i) {
        auto& texture = archer_sheets[i];
        const auto& sheet = sheets[i];
        texture = LoadTexture(sheet.path);
        if (!IsTextureValid(texture) || texture.width != frame_width ||
            texture.height != sheet.frames * frame_height) {
            TraceLog(LOG_ERROR, "Invalid Archer animation sheet: %s", sheet.path);
            UnLoadAll();
            return false;
        }
        SetTextureFilter(texture, TEXTURE_FILTER_POINT);
    }
    swordsman_sheet = LoadTexture("sprite/swordsman.png");
    if (!IsTextureValid(swordsman_sheet) || swordsman_sheet.width != swordsman_frame_size ||
        swordsman_sheet.height != swordsman_frame_size * swordsman_total_frames) {
        TraceLog(LOG_ERROR, "Invalid swordsman animation sheet: sprite/swordsman.png");
        UnLoadAll();
        return false;
    }
    SetTextureFilter(swordsman_sheet, TEXTURE_FILTER_POINT);
    return true;
}
void GameTextures::UnLoadAll() {
    if (IsTextureValid(gametexture)) UnloadTexture(gametexture);
    gametexture = {};
    for (auto& texture : archer_sheets) {
        if (IsTextureValid(texture)) UnloadTexture(texture);
        texture = {};
    }
    if (IsTextureValid(swordsman_sheet)) UnloadTexture(swordsman_sheet);
    swordsman_sheet = {};
}

void GameTextures::DrawSoldier(const Soldier& soldier, Color tint, double elapsed, bool moving) const {
    if (soldier.type == SoldierType::Archer) {
        DrawArcher(soldier, tint, elapsed, moving);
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
        frame = start + int(std::fmod(elapsed / 0.10, frames));
    }

    // The authored pose faces left. Mirror both the sprite and its feet anchor.
    constexpr float crop_width = 26.0f;
    constexpr float crop_height = 29.0f;
    constexpr float feet_x = 16.5f;
    constexpr float scale = 0.75f;
    const Rectangle source = {
        15.0f, 14.0f + frame * swordsman_frame_size, face_left ? crop_width : -crop_width, crop_height
    };
    const Rectangle destination = {
        (soldier.position.x + 0.5f) * cellsize, (soldier.position.y + 1.0f) * cellsize,
        crop_width * scale, crop_height * scale
    };
    const Vector2 origin = {(face_left ? feet_x : crop_width - feet_x) * scale, destination.height};
    DrawTexturePro(swordsman_sheet, source, destination, origin, 0.0f, tint);
}

void GameTextures::DrawArcher(const Soldier& soldier, Color tint, double elapsed, bool moving) const {
    ArcherClip clip = moving ? Run : Idle;
    int frame = 0;
    bool face_left = soldier.cur_dir == dir_left;
    if (soldier.IsPlayingHitAnimation()) {
        clip = Hit;
        frame = PhaseFrame(Soldier::initial_ghost_time - soldier.ghost_time,
                           Soldier::hit_animation_duration, sheets[Hit].frames);
    } else if (soldier.attack_phase == AttackPhase::Prepare) {
        const int ready_frames = sheets[ReadyBow].frames;
        frame = PhaseFrame(soldier.phase_elapsed, soldier.stats.prepare_duration,
                           ready_frames + sheets[Charge].frames);
        clip = ReadyBow;
        if (frame >= ready_frames) {
            clip = Charge;
            frame -= ready_frames;
        }
    } else if (soldier.attack_phase == AttackPhase::Attack) {
        clip = Release;
        frame = PhaseFrame(soldier.phase_elapsed, soldier.stats.attack_duration, sheets[Release].frames);
    } else {
        const double frame_time = moving ? 0.10 : 0.15;
        frame = int(std::fmod(elapsed / frame_time, sheets[clip].frames));
    }
    if ((clip == ReadyBow || clip == Charge || clip == Release) &&
        soldier.ranged_aim.x != 0.0f) {
        face_left = soldier.ranged_aim.x < 0.0f;
    }

    // One crop and feet anchor for all clips, including the extended bow.
    constexpr float crop_width = 31.0f;
    constexpr float crop_height = 28.0f;
    constexpr float feet_x = 12.5f;
    constexpr float scale = 0.75f;
    const Rectangle source = {
        15.0f, 48.0f + frame * frame_height, face_left ? -crop_width : crop_width, crop_height
    };
    const Rectangle destination = {
        (soldier.position.x + 0.5f) * cellsize, (soldier.position.y + 1.0f) * cellsize,
        crop_width * scale, crop_height * scale
    };
    const Vector2 origin = {(face_left ? crop_width - feet_x : feet_x) * scale, destination.height};
    DrawTexturePro(archer_sheets[clip], source, destination, origin, 0.0f, tint);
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
