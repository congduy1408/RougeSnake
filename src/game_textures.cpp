#include "include/game_textures.h"
#include "include/soldier.h"
#include <cmath>

constexpr int SquadOutline::color_count;
constexpr int SquadOutline::max_thickness;

namespace {
struct OutlineColor {
    const char* name;
    Color tint;
};
constexpr OutlineColor outline_colors[SquadOutline::color_count] = {
    {"Off", BLANK}, {"White", WHITE}, {"Mint", {101, 225, 174, 255}},
    {"Cyan", {0, 255, 255, 255}}, {"Gold", GOLD}, {"Black", BLACK}
};

constexpr int soldier_frame_size = 64;
constexpr int padding = SquadOutline::max_thickness;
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
    int x = 0;
    int y = 0;
    int width = soldier_frame_size;
    int height = soldier_frame_size;

    constexpr int PaddedWidth() const { return width + 2 * padding; }
    constexpr int PaddedHeight() const { return height + 2 * padding; }
    constexpr int AttackStart() const { return idle_frames + run_frames; }
    constexpr int HitStart() const { return AttackStart() + prepare_frames + release_frames; }
    constexpr int TotalFrames() const { return HitStart() + hit_frames; }
};

// Vertical export order: idle, run, attack, hit.
// leader.aseprite frames 3-12 skip the tmp tag.
constexpr SoldierSheetLayout leader_layout{3, 5, 0, 0, 2, 31.0f, 46.0f};
constexpr SoldierSheetLayout archer_layout{3, 5, 2, 2, 2, 33.0f, 45.0f};
constexpr SoldierSheetLayout mage_layout{3, 4, 1, 2, 2, 30.0f, 46.0f};
// Vertical export order: idea 2, run 2, attack. Only the visible crop casts an outline.
constexpr SoldierSheetLayout swordsman_layout{3, 6, 2, 5, 0, 16.0f, 29.0f, 15, 14, 26, 29};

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

// Expand the previous column by one pixel in the four cardinal directions.
// The original is padded by the maximum thickness, so only the final mask can
// reach the outermost pixels. Never paint over the original sprite's silhouette.
void BuildOutlineMasks(Color* frame, int width, int height, int stride) {
    for (int t = 1; t <= SquadOutline::max_thickness; ++t) {
        Color* mask = frame + t * width;
        const Color* previous = mask - width;
        for (int y = 1; y < height - 1; ++y) {
            for (int x = 1; x < width - 1; ++x) {
                const int center = y * stride + x;
                if (!previous[center].a) continue;
                for (int offset : {0, -1, 1, -stride, stride}) {
                    const int pixel = center + offset;
                    if (!frame[pixel].a) mask[pixel] = WHITE;
                }
            }
        }
    }
}

// Each atlas row holds a padded sprite followed by its white masks, thinnest first.
// Keeping them on one texture lets raylib batch the outline and sprite together.
bool LoadSquadSheet(Texture2D& sheet, const char* path, const SoldierSheetLayout& layout) {
    Image image = LoadImage(path);
    if (!IsImageValid(image) || image.width != soldier_frame_size ||
        image.height != soldier_frame_size * layout.TotalFrames()) {
        TraceLog(LOG_ERROR, "Invalid squad animation sheet: %s", path);
        UnloadImage(image);
        return false;
    }
    ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    const auto* pixels = static_cast<const Color*>(image.data);
    const int stride = layout.PaddedWidth() * (1 + SquadOutline::max_thickness);
    const int height = layout.PaddedHeight() * layout.TotalFrames();
    std::vector<Color> atlas(stride * height, BLANK);
    for (int frame = 0; frame < layout.TotalFrames(); ++frame) {
        const int src = (frame * soldier_frame_size + layout.y) * image.width + layout.x;
        Color* row = atlas.data() + frame * layout.PaddedHeight() * stride;
        for (int y = 0; y < layout.height; ++y) {
            std::copy_n(pixels + src + y * image.width, layout.width, row + (y + padding) * stride + padding);
        }
        BuildOutlineMasks(row, layout.PaddedWidth(), layout.PaddedHeight(), stride);
    }
    UnloadImage(image);
    sheet = LoadTextureFromImage({atlas.data(), stride, height, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8});
    if (!IsTextureValid(sheet)) return false;
    SetTextureFilter(sheet, TEXTURE_FILTER_POINT);
    return true;
}

Vector2 FeetPosition(const Soldier& soldier) {
    return {(soldier.position.x + 0.5f) * cellsize, (soldier.position.y + 1.0f) * cellsize};
}

void DrawSquadFrame(Texture2D sheet, const SoldierSheetLayout& layout, int frame, bool face_left,
                    Vector2 feet, Color tint, const SquadOutline& outline, float scale = character_scale) {
    const float w = layout.PaddedWidth();
    const float h = layout.PaddedHeight();
    const Rectangle source{0, frame * h, face_left ? w : -w, h};
    const Rectangle destination{feet.x, feet.y, w * scale, h * scale};
    const Vector2 origin{(padding + (face_left ? layout.feet_x : layout.width - layout.feet_x)) * scale,
                         (padding + layout.feet_y) * scale};
    const Color color = outline.Tint();
    if (color.a) {
        Rectangle mask = source;
        mask.x = w * std::max(1, std::min(outline.thickness, SquadOutline::max_thickness));
        DrawTexturePro(sheet, mask, destination, origin, 0, color);
    }
    DrawTexturePro(sheet, source, destination, origin, 0, tint);
}

int PhaseFrame(float elapsed, float duration, int frames) {
    const float progress = duration > 0.0f ? elapsed / duration : 0.0f;
    return std::min(frames - 1, int(progress * frames));
}
}

Color SquadOutline::Tint() const { return outline_colors[color_index].tint; }
const char* SquadOutline::ColorName() const { return outline_colors[color_index].name; }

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
    if (!LoadCharacterSheet(shielded_sheet, "sprite/skeleton_shield.png", 18) ||
        !LoadCharacterSheet(unshielded_sheet, "sprite/skeleton_un_shield.png", 18) ||
        !LoadCharacterSheet(skull_crab_sheet, "sprite/skull_crab.png", 24) ||
        !LoadCharacterSheet(bone_hound_sheet, "sprite/bone_hound.png", 15) ||
        !LoadCharacterSheet(skeleton_archer_sheet, "sprite/skeleton_archer.png", 16) ||
        !LoadCharacterSheet(undead_sheet, "sprite/undead.png", 18) ||
        !LoadSquadSheet(leader_sheet, "sprite/leader.png", leader_layout) ||
        !LoadSquadSheet(archer_sheet, "sprite/archer.png", archer_layout) ||
        !LoadSquadSheet(mage_sheet, "sprite/mage.png", mage_layout) ||
        !LoadSquadSheet(swordsman_sheet, "sprite/swordsman.png", swordsman_layout)) {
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
    if (IsTextureValid(shielded_sheet)) UnloadTexture(shielded_sheet);
    shielded_sheet = {};
    if (IsTextureValid(unshielded_sheet)) UnloadTexture(unshielded_sheet);
    unshielded_sheet = {};
    if (IsTextureValid(skull_crab_sheet)) UnloadTexture(skull_crab_sheet);
    skull_crab_sheet = {};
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

void GameTextures::DrawSkullCrab(GridPosition position, int frame, GridPosition facing) const {
    // The top-down crab faces down in the sheet. Pivot around its shell, even during hits.
    const float angle = std::atan2(-float(facing.x), float(facing.y)) * RAD2DEG;
    constexpr float crab_scale = character_scale * (4.0f / 3.0f);
    constexpr float size = soldier_frame_size * crab_scale;
    const Rectangle dest{(position.x + .5f) * cellsize, (position.y + .5f) * cellsize, size, size};
    DrawTexturePro(skull_crab_sheet, {0, frame * 64.f, 64, 64}, dest,
                   {32 * crab_scale, 35 * crab_scale}, angle, WHITE);
}

void GameTextures::DrawBoneHound(GridPosition position, int frame, bool face_left) const {
    DrawEnemyFrame(bone_hound_sheet, position, frame, face_left, 32, 41);
}

void GameTextures::DrawShieldSkeleton(GridPosition position, int frame, bool face_left, bool shielded) const {
    DrawEnemyFrame(shielded ? shielded_sheet : unshielded_sheet, position, frame, face_left,
                   31, 44, character_scale * (4.0f / 3.0f));
}

void GameTextures::DrawSkeletonArcher(GridPosition position, int frame, bool face_left) const {
    // Scale the 23-pixel idle pose to roughly 31 pixels, keeping the feet fixed.
    constexpr float skeleton_scale = character_scale * (4.0f / 3.0f);
    DrawEnemyFrame(skeleton_archer_sheet, position, frame, face_left, 31, 44, skeleton_scale);
}

void GameTextures::DrawOutlinePreview(Vector2 feet, float pixel_scale, const SquadOutline& outline) const {
    DrawSquadFrame(leader_sheet, leader_layout, 0, true, feet, WHITE, outline, pixel_scale);
}

void GameTextures::DrawLeader(const Soldier& leader, Color tint, double elapsed, bool moving,
                              const SquadOutline& outline) const {
    constexpr auto layout = leader_layout;
    const int frames = moving ? layout.run_frames : layout.idle_frames;
    int frame = (moving ? layout.idle_frames : 0) + int(std::fmod(elapsed * idle_walk_fps, frames));
    if (leader.IsPlayingHitAnimation(true)) {
        frame = layout.HitStart() +
                PhaseFrame(Soldier::initial_ghost_time - leader.ghost_time,
                           Soldier::hit_animation_duration, layout.hit_frames);
    }
    DrawSquadFrame(leader_sheet, layout, frame, leader.cur_dir == dir_left, FeetPosition(leader), tint, outline);
}

void GameTextures::DrawSoldier(const Soldier& soldier, Color tint, double elapsed, bool moving,
                               const SquadOutline& outline) const {
    if (soldier.type == SoldierType::Archer || soldier.type == SoldierType::Mage) {
        DrawRangedSoldier(soldier, tint, elapsed, moving, outline);
    } else {
        DrawSwordsman(soldier, tint, elapsed, moving, outline);
    }
}

void GameTextures::DrawSwordsman(const Soldier& soldier, Color tint, double elapsed, bool moving,
                                 const SquadOutline& outline) const {
    constexpr auto layout = swordsman_layout;
    const bool preparing = soldier.attack_phase == AttackPhase::Prepare;
    const bool swinging = soldier.attack_phase == AttackPhase::Attack;
    const int aim_x = soldier.attack_direction.x;
    const bool face_left = (preparing || swinging) && aim_x != 0
        ? aim_x < 0 : soldier.cur_dir == dir_left;
    int frame;
    if (preparing) {
        frame = layout.AttackStart() +
                PhaseFrame(soldier.phase_elapsed, soldier.stats.prepare_duration, layout.prepare_frames);
    } else if (swinging) {
        frame = layout.AttackStart() + layout.prepare_frames +
                PhaseFrame(soldier.phase_elapsed, soldier.stats.attack_duration, layout.release_frames);
    } else {
        const int frames = moving ? layout.run_frames : layout.idle_frames;
        const int start = moving ? layout.idle_frames : 0;
        frame = start + int(std::fmod(elapsed * idle_walk_fps, frames));
    }

    DrawSquadFrame(swordsman_sheet, layout, frame, face_left, FeetPosition(soldier), tint, outline);
}

void GameTextures::DrawRangedSoldier(const Soldier& soldier, Color tint, double elapsed, bool moving,
                                     const SquadOutline& outline) const {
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

    DrawSquadFrame(sheet, layout, frame, face_left, FeetPosition(soldier), tint, outline);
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
