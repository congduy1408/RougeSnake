#include "include/enemy.h"
#include <cmath>
#include <limits>

namespace {
int Distance(GridPosition a, GridPosition b) {
    return std::max(std::abs(a.x-b.x), std::abs(a.y-b.y));
}
const GridPosition steps[] = {{1,0},{0,1},{-1,0},{0,-1}};
}

const EnemyInfo& GetEnemyInfo(EnemyType type) {
    static const EnemyInfo entries[] = {
        {"Grave Zombie", {116,145,83,255}, 3,
         "Locks a nearby cell, then strikes for 1 damage.",
         "No special hit effect.",
         "Move out of the yellow warning cell before it strikes."},
        {"Skeleton Archer", {218,213,190,255}, 3,
         "Aims for 0.7s, then fires a 1-damage arrow.",
         "Arrows can hit any soldier along their path.",
         "Dodge after release. Walls and barriers stop arrows."},
        {"Bone Hound", {183,122,82,255}, 3,
         "Chases, then rushes up to 3 cells for 1 damage.",
         "Rush direction locks during its 0.45s warning.",
         "Step out of the warned lane. Attack during recovery."},
        {"Skull Crab", {150,105,90,255}, 5,
         "Opens for 2s, throwing a 1-damage rock halfway through.",
         "Leader hit: squad stun 2s. Other soldier: no attacks 3s.",
         "Closed shell blocks all damage. Attack while it is open."},
        {"Shield Skeleton", {170,190,200,255}, 3,
         "Approaches and strikes with a sword for 1 damage.",
         "Its shield blocks the first frontal hit without HP loss.",
         "Attack from the side or rear, or break its single block."},
        {"Tombstone Skeleton", {110,115,125,255}, 6,
         "Slow, heavy melee strikes deal 2 damage.",
         "Blocks 10 frontal hits. Then moves and attacks faster.",
         "Side and rear hits bypass the tombstone. Dodge its windup."},
        {"Timid Ghost", {150,230,230,255}, 3,
         "Passive. It never attacks the squad.",
         "First hit starts a 1-1.5s escape timer. It flashes in place.",
         "Kill it before it escapes. More hits do not reset the timer."},
        {"Hostile Ghost", {195,125,220,255}, 3,
         "Once alerted, approaches for a 2-damage melee attack.",
         "Magenta counter stance blocks one hit and can strike back.",
         "One hit kills it before alert. Bait its counter, then attack."},
        {"Necromancer", {120,65,175,255}, 8,
         "Cycles fireball, binding shot and skeleton summoning.",
         "Binding holds movement 2s. Up to 4 minions; they outlive it.",
         "Hit during casting to interrupt and stun it for 1.5s."}
    };
    const auto index = static_cast<std::size_t>(type);
    return entries[index < sizeof(entries)/sizeof(entries[0]) ? index : 0];
}

Enemy::Enemy(GridPosition position, EnemyType type)
    : GameObject(position), type(type), home_position(position) {
    static std::uint64_t next_id = 1;
    runtime_id = next_id++;
    hp = GetEnemyInfo(type).base_hp;
    movement_interval = .3f;
    switch (type) {
        case EnemyType::GraveZombie: observation_radius=1; break;
        case EnemyType::SkeletonArcher:
            observation_radius=6; prepare_duration=.7f; recovery_duration=1.5f; break;
        case EnemyType::BoneHound:
            observation_radius=8; roam_radius=8; movement_interval=.08f;
            prepare_duration=.45f; recovery_duration=1.2f; break;
        case EnemyType::SkullCrab:
            observation_radius=6; roam_radius=4;
            prepare_duration=1; attack_duration=1; recovery_duration=2; break;
        case EnemyType::ShieldSkeleton:
            observation_radius=5; roam_radius=5; armor_hits=1; prepare_duration=.6f; break;
        case EnemyType::TombstoneSkeleton:
            observation_radius=5; roam_radius=5; armor_hits=10;
            movement_interval=.6f; prepare_duration=1; recovery_duration=1.5f; break;
        case EnemyType::TimidGhost:
            observation_radius=5; roam_radius=4; break;
        case EnemyType::HostileGhost:
            observation_radius=6; roam_radius=5; prepare_duration=.8f; recovery_duration=1.5f; break;
        case EnemyType::Necromancer:
            observation_radius=7; roam_radius=5; prepare_duration=1.2f; recovery_duration=2; break;
    }
}

const char* Enemy::GetName() const { return GetEnemyInfo(type).name; }

// Zero-based rows in the full undead.aseprite export. The old attack and
// variant poses remain in the sheet so the original timeline order is preserved.
int Enemy::GraveZombieFrame(double elapsed) const {
    constexpr int attack2 = 12;
    constexpr int hit = 16;
    if (hit_animation_remaining > 0.0f)
        return hit_animation_remaining > 0.1f ? hit : hit + 1;
    if (attack_phase == AttackPhase::Prepare)
        return phase_elapsed < prepare_duration * 0.5f ? attack2 : attack2 + 1;
    if (attack_phase == AttackPhase::Attack) return attack2 + 2;
    if (attack_phase == AttackPhase::End && phase_elapsed < 0.1f) return attack2 + 3;

    const bool running = run_remaining > 0 && !looking && stun_remaining <= 0;
    return (running ? 6 : 0) + int(std::fmod(elapsed * 10.0, 3.0));
}

// Zero-based rows: idle 0-2, run 3-7, attack 8-13, hit 14-15.
int Enemy::SkeletonArcherFrame(double elapsed) const {
    if (hit_animation_remaining > 0.0f)
        return hit_animation_remaining > 0.1f ? 14 : 15;
    if (attack_phase == AttackPhase::Prepare)
        return 8 + std::min(3, int(4 * phase_elapsed / prepare_duration));
    // UpdateAttack spawns the arrow when entering Attack.
    if (attack_phase == AttackPhase::Attack) return 12;
    if (attack_phase == AttackPhase::End && phase_elapsed < 0.1f) return 13;
    const bool running = run_remaining > 0 && !looking && stun_remaining <= 0;
    return running ? 3 + int(std::fmod(elapsed * 10.0, 5.0))
                   : int(std::fmod(elapsed * 10.0, 3.0));
}

bool Enemy::HasAnimatedSprite() const {
    return type == EnemyType::GraveZombie || type == EnemyType::SkeletonArcher ||
           type == EnemyType::BoneHound || type == EnemyType::SkullCrab ||
           type == EnemyType::ShieldSkeleton;
}

// Both sheets share zero-based rows. Show the breaking shield even though
// its block is consumed immediately. Further damage still applies normally.
int Enemy::ShieldSkeletonFrame(double elapsed) const {
    if (block_animation_remaining > 0) return block_animation_remaining > .14f ? 14 : 15;
    if (hit_animation_remaining > 0) return hit_animation_remaining > .10f ? 16 : 17;
    if (attack_phase == AttackPhase::Prepare) {
        // Fit the first four poses (700 ms authored) into the 600 ms warning.
        const float t = phase_elapsed / prepare_duration * .70f;
        return t < .10f ? 8 : t < .28f ? 9 : t < .48f ? 10 : 11;
    }
    if (attack_phase == AttackPhase::Attack) return 12;
    if (attack_phase == AttackPhase::End && phase_elapsed < .16f)
        return phase_elapsed < .04f ? 12 : 13;
    if (run_remaining > 0 && !looking && stun_remaining <= 0)
        return 3 + int(std::fmod(elapsed * 10, 5.0));
    const double t = std::fmod(elapsed, .47);
    return t < .10 ? 0 : t < .30 ? 1 : 2;
}

// Each half of the throw follows the authored frame holds. The projectile
// takes over the rock at the transition from Prepare to Attack.
int Enemy::SkullCrabFrame(double elapsed) const {
    if (hit_animation_remaining > 0) return hit_animation_remaining > .12f ? 22 : 23;
    if (attack_phase == AttackPhase::Prepare || attack_phase == AttackPhase::Attack) {
        constexpr float windup[] = {.22f, .42f, .60f, .80f};
        constexpr float release[] = {.08f, .18f, .40f, .66f};
        const bool preparing = attack_phase == AttackPhase::Prepare;
        const float* ends = preparing ? windup : release;
        const float progress = phase_elapsed / (preparing ? prepare_duration : attack_duration);
        return (preparing ? 12 : 17) + int(std::upper_bound(ends, ends + 4, progress) - ends);
    }
    if (run_remaining > 0 && !looking && stun_remaining <= 0)
        return 4 + int(std::fmod(elapsed / .09, 8.0));
    const double t = std::fmod(elapsed, .76);
    return t < .22 ? 0 : t < .40 ? 1 : t < .58 ? 2 : 3;
}

// Zero-based sheet rows. Hold the crouch until the last 200 ms of the warning.
int Enemy::BoneHoundFrame(double elapsed) const {
    if (hit_animation_remaining > 0.0f)
        return hit_animation_remaining > 0.1f ? 13 : 14;
    if (attack_phase == AttackPhase::Prepare) {
        const float remaining = prepare_duration - phase_elapsed;
        if (remaining <= 0.1f) return 10;
        if (remaining <= 0.2f) return 9;
        return phase_elapsed < 0.1f ? 7 : 8;
    }
    if (attack_phase == AttackPhase::Attack) return 11;
    if (attack_phase == AttackPhase::End && phase_elapsed < 0.1f) return 12;
    if (run_remaining > 0 && stun_remaining <= 0)
        return 3 + int(std::fmod(elapsed / 0.08, 4.0));
    return int(std::fmod(elapsed / 0.1, 3.0));
}

void Enemy::Draw(const GameTextures& textures, double elapsed) const {
    Color color = GetEnemyInfo(type).color;
    if (escape_remaining >= 0) color = static_cast<int>(escape_remaining*10)%2 ? WHITE : SKYBLUE;
    const bool animated = HasAnimatedSprite();
    if (!animated)
        DrawRectangle(position.x*cellsize, position.y*cellsize, cellsize, cellsize, color);
    const Vector2 center{(position.x+.5f)*cellsize, (position.y+.5f)*cellsize};
    if (burn_remaining > 0.0f) DrawCircleLines(center.x, center.y, cellsize * 0.7f, ORANGE);
    const Vector2 forward = Vector2Normalize({float(facing.x),float(facing.y)});
    // Short cone edges make facing readable without filling the playfield.
    for (float angle : {-60.f,60.f}) {
        const Vector2 edge = Vector2Rotate(forward,angle*DEG2RAD);
        DrawLineV(center,Vector2Add(center,Vector2Scale(edge,cellsize*1.3f)),Fade(YELLOW,.5f));
    }
    DrawLineEx(center,Vector2Add(center,Vector2Scale(forward,cellsize*.6f)),2,YELLOW);
    if (type == EnemyType::GraveZombie) {
        textures.DrawUndead(position, GraveZombieFrame(elapsed), facing.x < 0);
    } else if (type == EnemyType::SkeletonArcher) {
        textures.DrawSkeletonArcher(position, SkeletonArcherFrame(elapsed), facing.x < 0);
    } else if (type == EnemyType::BoneHound) {
        textures.DrawBoneHound(position, BoneHoundFrame(elapsed), facing.x < 0);
    } else if (type == EnemyType::SkullCrab) {
        textures.DrawSkullCrab(position, SkullCrabFrame(elapsed), facing);
    } else if (type == EnemyType::ShieldSkeleton) {
        textures.DrawShieldSkeleton(position, ShieldSkeletonFrame(elapsed), facing.x < 0,
                                    armor_hits > 0 || block_animation_remaining > 0);
    }
    if ((type==EnemyType::TombstoneSkeleton && armor_hits>0) || (type==EnemyType::SkullCrab && attack_phase!=AttackPhase::Prepare && attack_phase!=AttackPhase::Attack))
        DrawCircleLines(center.x,center.y,cellsize*.65f,GRAY);
    if (type==EnemyType::HostileGhost && attack_phase==AttackPhase::Prepare)
        DrawCircleLines(center.x,center.y,cellsize*.8f,MAGENTA);
    const int hp_offset = animated ? 2 * cellsize : cellsize;
    DrawText(TextFormat("%d",hp),position.x*cellsize,position.y*cellsize-hp_offset,14,darkGreen);
    for (const auto cell : attack_phase==AttackPhase::Prepare ? pending_target : visible_attack_zone)
        DrawRectangle(cell.x*cellsize,cell.y*cellsize,cellsize,cellsize,
                      Fade(attack_phase==AttackPhase::Prepare ? YELLOW : RED,.45f));
    if (type==EnemyType::Necromancer && attack_phase==AttackPhase::Prepare)
        DrawCircleLines(center.x,center.y,cellsize,spell_cycle==2 ? PURPLE : ORANGE);
}

void Enemy::TakeDamage(int damage) { TakeDamage(damage,position); }
void Enemy::TakeDamage(int damage, GridPosition source) {
    if (damage<=0 || IsDead()) return;
    if (type==EnemyType::SkullCrab && attack_phase!=AttackPhase::Prepare && attack_phase!=AttackPhase::Attack) return;
    const int dx=source.x-position.x, dy=source.y-position.y;
    if (armor_hits>0 && dx*facing.x+dy*facing.y>0) {
        --armor_hits;
        if (type == EnemyType::ShieldSkeleton) block_animation_remaining = .22f;
        if (type==EnemyType::TombstoneSkeleton && armor_hits==0) {
            movement_interval=.15f; prepare_duration=.45f;
        }
        return;
    }
    if (type==EnemyType::HostileGhost && alerted && attack_phase==AttackPhase::Prepare && !counter_triggered) {
        counter_triggered=true; counter_target=source;
        pending_target = Distance(position,source)<=1 ? std::vector<GridPosition>{source} : std::vector<GridPosition>{};
        return;
    }
    if (type==EnemyType::HostileGhost && !alerted) hp=0;
    else hp=std::max(0,hp-damage);
    if (hp > 0 && HasAnimatedSprite())
        hit_animation_remaining = type == EnemyType::ShieldSkeleton ? .18f : .2f;
    if (type==EnemyType::TimidGhost && escape_remaining<0) escape_remaining=GetRandomValue(1000,1500)/1000.f;
    if (type==EnemyType::Necromancer && attack_phase==AttackPhase::Prepare) {
        stun_remaining=1.5f;
        pending_target.clear(); ChangeAttackPhase(AttackPhase::End);
    }
}
bool Enemy::IsDead() const { return hp<=0 || escaped; }
void Enemy::ApplySlow(float duration) { slow_remaining=std::max(slow_remaining,duration); }
void Enemy::ApplyBurn(GridPosition source) {
    if (burn_remaining > 0.0f) return;
    burn_remaining = 1.0f;
    burn_source = source;
}
void Enemy::OnSnakeEnter(Snake&) {}
void Enemy::ChangeAttackPhase(AttackPhase next) { attack_phase=next; phase_elapsed=0; }
bool Enemy::InPatrol(GridPosition cell) const { return Distance(cell,home_position)<=roam_radius; }

bool Enemy::CanSee(const Board& board, GridPosition target, int radius) const {
    const float dx=target.x-position.x, dy=target.y-position.y;
    const float length=std::sqrt(dx*dx+dy*dy);
    if (length<=0 || length>radius) return false;
    const float facing_length=std::sqrt(float(facing.x*facing.x+facing.y*facing.y));
    if (dx*facing.x+dy*facing.y < .5f*length*facing_length) return false;
    // Supercover ray: closed corners cannot be seen through.
    int x=position.x,y=position.y;
    const int sx=(dx>0)-(dx<0), sy=(dy>0)-(dy<0);
    const float tx=dx ? 1/std::abs(dx) : 1e9f, ty=dy ? 1/std::abs(dy) : 1e9f;
    float nx=tx*.5f,ny=ty*.5f;
    const auto opaque=[&](GridPosition c) { return !board.IsInside(c) || board.GetCellType(c)==WALL || board.GetCellType(c)==NONE; };
    while (x!=target.x || y!=target.y) {
        if (std::abs(nx-ny)<1e-6f) {
            if (opaque({x+sx,y}) || opaque({x,y+sy})) return false;
            x+=sx; y+=sy; nx+=tx; ny+=ty;
        } else if (nx<ny) { x+=sx; nx+=tx; }
        else { y+=sy; ny+=ty; }
        if (opaque({x,y})) return false;
    }
    return true;
}

bool Enemy::FindNearestSoldier(const Board& board,const Snake& snake,const std::vector<Soldier>& waiting,GridPosition& target) {
    const auto valid=[&](const Soldier& soldier,int radius) {
        const int dx=soldier.position.x-position.x,dy=soldier.position.y-position.y;
        return soldier.hp>0 && dx*dx+dy*dy<=radius*radius;
    };
    for (const auto* group : {&snake.body,&waiting}) {
        const int radius=group==&snake.body ? std::max(1,observation_radius-detection_reduction) : observation_radius;
        for (const auto& soldier : *group)
            if (tracked_soldier_id && soldier.runtime_id==tracked_soldier_id && valid(soldier,radius)) {
                target=soldier.position; return true;
            }
    }
    tracked_soldier_id=0;
    int best=std::numeric_limits<int>::max();
    for (const auto* group : {&snake.body,&waiting}) {
        const int radius=group==&snake.body ? std::max(1,observation_radius-detection_reduction) : observation_radius;
        for (const auto& soldier : *group) {
            if (!valid(soldier,radius) || !CanSee(board,soldier.position,radius)) continue;
            const int dx=soldier.position.x-position.x,dy=soldier.position.y-position.y;
            if (dx*dx+dy*dy<best) { best=dx*dx+dy*dy; target=soldier.position; tracked_soldier_id=soldier.runtime_id; }
        }
    }
    if (tracked_soldier_id) alerted=true;
    return tracked_soldier_id!=0;
}

bool Enemy::SafeStep(const Board& board,const Snake& snake,const std::vector<Soldier>& waiting,
                     const std::vector<GridPosition>& occupied,GridPosition cell) const {
    if ((!InPatrol(cell) && (InPatrol(position) || Distance(cell,home_position)>=Distance(position,home_position))) ||
        !board.IsWalkable(cell) || board.IsLethal(cell) || board.BlocksTerraceCrossing(position, cell) ||
        std::find(occupied.begin(),occupied.end(),cell)!=occupied.end()) return false;
    const auto at=[&](const Soldier& s){return s.hp>0 && s.position==cell;};
    return !std::any_of(snake.body.begin(),snake.body.end(),at) && !std::any_of(waiting.begin(),waiting.end(),at);
}

void Enemy::Patrol(const Board& board,const Snake& snake,const std::vector<Soldier>& waiting,
                   const std::vector<GridPosition>& occupied,float dt) {
    if (looking) {
        look_elapsed+=dt; look_turn_elapsed+=dt;
        if (look_turn_elapsed>=.4f) { facing={-facing.y,facing.x}; look_turn_elapsed=0; }
        if (look_elapsed>=1.6f) { looking=false; look_elapsed=0; patrol_elapsed=0; }
        return;
    }
    patrol_elapsed+=dt;
    if (patrol_elapsed>=2) { looking=true; look_elapsed=look_turn_elapsed=0; movement_elapsed=0; return; }
    movement_elapsed+=dt;
    if (movement_elapsed<std::max(.3f,movement_interval)) return;
    movement_elapsed=0;
    std::vector<GridPosition> options;
    for (auto step:steps) {
        GridPosition cell{position.x+step.x,position.y+step.y};
        if (SafeStep(board,snake,waiting,occupied,cell)) options.push_back(cell);
    }
    if (!options.empty()) {
        const auto next=options[GetRandomValue(0,int(options.size())-1)];
        facing={next.x-position.x,next.y-position.y}; position=next;
        run_remaining = std::max(.3f, movement_interval);
    }
}

void Enemy::MoveToward(const Board& board,const Snake& snake,const std::vector<Soldier>& waiting,
                       const std::vector<GridPosition>& occupied,GridPosition target,float dt,bool retreat) {
    movement_elapsed+=dt;
    if (movement_elapsed<movement_interval) return;
    movement_elapsed=0;
    std::vector<GridPosition> options;
    int best=std::abs(position.x-target.x)+std::abs(position.y-target.y);
    for (auto step:steps) {
        GridPosition next{position.x+step.x,position.y+step.y};
        if (!SafeStep(board,snake,waiting,occupied,next)) continue;
        int d=std::abs(next.x-target.x)+std::abs(next.y-target.y);
        if (retreat ? d<best : d>best) continue;
        if (d!=best) { options.clear(); best=d; }
        options.push_back(next);
    }
    if (!options.empty()) {
        position=options[GetRandomValue(0,int(options.size())-1)];
        run_remaining = movement_interval;
    }
}

EnemyAction Enemy::Update(const Board& board,const Snake& snake,const std::vector<Soldier>& waiting,
                          float dt,const std::vector<GridPosition>& occupied) {
    if (IsDead() || dt<0) return {};
    block_animation_remaining = std::max(0.0f, block_animation_remaining - dt);
    hit_animation_remaining = std::max(0.0f, hit_animation_remaining - dt);
    if (burn_remaining > 0.0f) {
        burn_remaining = std::max(0.0f, burn_remaining - dt);
        if (burn_remaining <= 0.0f) TakeDamage(1, burn_source);
        if (IsDead()) return {};
    }
    if (escape_remaining>=0) {
        escape_remaining-=dt;
        if (escape_remaining<=0) escaped=true;
        return {};
    }
    if (stun_remaining>0) { stun_remaining=std::max(0.f,stun_remaining-dt); return {}; }
    const float slowed=std::min(dt,slow_remaining);
    slow_remaining=std::max(0.f,slow_remaining-dt);
    const float move_time=dt-slowed*.5f;
    run_remaining = std::max(0.f, run_remaining - move_time);
    if (!InPatrol(position)) {
        tracked_soldier_id=0; pending_target.clear();
        if (attack_phase==AttackPhase::Prepare) ChangeAttackPhase(AttackPhase::End);
        MoveToward(board,snake,waiting,occupied,home_position,move_time);
        return {};
    }
    if (type==EnemyType::TimidGhost) { Patrol(board,snake,waiting,occupied,move_time); return {}; }
    if (type==EnemyType::BoneHound) return UpdateHound(board,snake,waiting,occupied,dt,move_time);
    if (attack_phase==AttackPhase::Prepare) {
        if (type==EnemyType::SkeletonArcher || type==EnemyType::SkullCrab || type==EnemyType::Necromancer) {
            GridPosition target;
            if (!FindNearestSoldier(board,snake,waiting,target)) {
                pending_target.clear(); ChangeAttackPhase(AttackPhase::End); return {};
            }
            pending_target={target}; facing={target.x-position.x,target.y-position.y};
        }
        if (type==EnemyType::Necromancer && spell_cycle==2) {
            phase_elapsed+=dt;
            if (phase_elapsed<prepare_duration) return {};
            EnemyAction action;
            if (living_summons<4) {
                for (auto step:steps) {
                    GridPosition cell{position.x+step.x,position.y+step.y};
                    if (SafeStep(board,snake,waiting,occupied,cell)) { action.summons.push_back(cell); break; }
                }
            }
            spell_cycle=0; ChangeAttackPhase(AttackPhase::Attack); return action;
        }
        return UpdateAttack(dt);
    }
    if (attack_phase!=AttackPhase::Ready) {
        if (attack_phase==AttackPhase::End && type!=EnemyType::SkullCrab) Patrol(board,snake,waiting,occupied,move_time);
        if (attack_phase==AttackPhase::End && type==EnemyType::SkullCrab) {
            GridPosition target;
            if (FindNearestSoldier(board,snake,waiting,target) && Distance(position,target)<4)
                MoveToward(board,snake,waiting,occupied,target,move_time,true);
            else Patrol(board,snake,waiting,occupied,move_time);
        }
        return UpdateAttack(dt);
    }
    GridPosition target;
    if (!FindNearestSoldier(board,snake,waiting,target)) { Patrol(board,snake,waiting,occupied,move_time); return {}; }
    facing={target.x-position.x,target.y-position.y};
    const bool ranged=type==EnemyType::SkeletonArcher || type==EnemyType::SkullCrab || type==EnemyType::Necromancer;
    if (!ranged && Distance(position,target)>1) {
        MoveToward(board,snake,waiting,occupied,target,move_time); return {};
    }
    if (target==position) return {}; // No contact damage.
    pending_target={target}; movement_elapsed=0; looking=false; counter_triggered=false;
    ChangeAttackPhase(AttackPhase::Prepare);
    return {};
}

EnemyAction Enemy::UpdateAttack(float dt) {
    phase_elapsed+=dt;
    switch (attack_phase) {
        case AttackPhase::Prepare: {
            if (phase_elapsed<prepare_duration) return {};
            EnemyAction action;
            if (pending_target.empty()) { ChangeAttackPhase(AttackPhase::End); return {}; }
            const auto target=pending_target.front();
            if (type==EnemyType::SkeletonArcher || type==EnemyType::SkullCrab || type==EnemyType::Necromancer) {
                ProjectileSpawn shot;
                shot.position=position; shot.direction={float(target.x-position.x),float(target.y-position.y)};
                shot.speed=15; shot.max_distance=10; shot.hostile=true;
                if (type==EnemyType::SkullCrab) { shot.visual=ProjectileVisual::Rock; shot.hit_effect=HitEffect::CrabStun; shot.speed=10; }
                if (type==EnemyType::Necromancer) {
                    shot.visual=spell_cycle==0 ? ProjectileVisual::Fireball : ProjectileVisual::Binding;
                    shot.hit_effect=spell_cycle==0 ? HitEffect::None : HitEffect::Binding;
                    spell_cycle=(spell_cycle+1)%3;
                }
                action.projectiles.push_back(shot);
            } else {
                action.attack_zone=pending_target;
                action.damage=type==EnemyType::TombstoneSkeleton || type==EnemyType::HostileGhost ? 2 : 1;
                if (type==EnemyType::HostileGhost && counter_triggered) {
                    // The counter is a short-range strike, never a remote damage hit.
                    action.attack_zone.clear();
                    if (Distance(position,counter_target)<=1) action.attack_zone.push_back(counter_target);
                }
                visible_attack_zone=action.attack_zone;
            }
            ChangeAttackPhase(AttackPhase::Attack); return action;
        }
        case AttackPhase::Attack:
            if (phase_elapsed>=attack_duration) { visible_attack_zone.clear(); pending_target.clear(); ChangeAttackPhase(AttackPhase::End); }
            return {};
        case AttackPhase::End:
            if (phase_elapsed>=recovery_duration) ChangeAttackPhase(AttackPhase::Ready);
            return {};
        case AttackPhase::Ready: return {};
    }
    return {};
}
EnemyAction Enemy::UpdateHound(const Board& board, const Snake& snake, const std::vector<Soldier>& waiting,
                               const std::vector<GridPosition>& occupied, float delta_time, float movement_time) {
    const auto blocked = [&](GridPosition cell) {
        return !InPatrol(cell) || !board.IsWalkable(cell) || board.IsLethal(cell) ||
               std::find(occupied.begin(), occupied.end(), cell) != occupied.end();
    };
    const auto soldier_at = [&](GridPosition cell) {
        const auto at = [cell](const Soldier& soldier) { return soldier.hp > 0 && soldier.position == cell; };
        return std::any_of(snake.body.begin(), snake.body.end(), at) || std::any_of(waiting.begin(), waiting.end(), at);
    };
    const auto rush_path = [&](GridPosition direction, int limit) {
        std::vector<GridPosition> path;
        GridPosition from = position;
        for (int step = 0; step < limit; ++step) {
            const GridPosition next{from.x + direction.x, from.y + direction.y};
            if (blocked(next) || board.BlocksTerraceCrossing(from, next)) break;
            if (direction.x && direction.y) {
                const GridPosition across{next.x, from.y};
                const GridPosition down{from.x, next.y};
                if (blocked(across) || blocked(down) ||
                    board.BlocksTerraceCrossing(from, across) || board.BlocksTerraceCrossing(across, next) ||
                    board.BlocksTerraceCrossing(from, down) || board.BlocksTerraceCrossing(down, next)) break;
            }
            path.push_back(next);
            if (soldier_at(next)) break;
            from = next;
        }
        return path;
    };
    if (attack_phase == AttackPhase::Prepare) {
        phase_elapsed += delta_time;
        if (phase_elapsed < prepare_duration) return {};
        // Direction stays locked, but obstacles/occupants are rechecked at release.
        EnemyAction action;
        action.attack_zone = rush_path(rush_direction, static_cast<int>(pending_target.size()));
        action.damage = 1;
        for (const auto cell : action.attack_zone) {
            if (soldier_at(cell)) break; // Bite without ending inside the victim.
            position = cell;
        }
        visible_attack_zone = action.attack_zone;
        ChangeAttackPhase(AttackPhase::Attack);
        return action;
    }
    if (attack_phase != AttackPhase::Ready) return UpdateAttack(delta_time);
    GridPosition target;
    if (!FindNearestSoldier(board, snake, waiting, target)) {
        Patrol(board, snake, waiting, occupied, movement_time);
        return {};
    }
    facing = {target.x - position.x, target.y - position.y};
    const int dx = target.x - position.x, dy = target.y - position.y;
    if (dx == 0 && dy == 0) return {}; // Remember an overlapping target without contact damage.
    const GridPosition facing{(dx > 0) - (dx < 0), (dy > 0) - (dy < 0)};
    if (std::max(std::abs(dx), std::abs(dy)) <= 3 &&
        (dx == 0 || dy == 0 || std::abs(dx) == std::abs(dy))) {
        const auto path = rush_path(facing, 3);
        if (std::find(path.begin(), path.end(), target) != path.end()) {
            run_remaining = 0.0f;
            rush_direction = facing;
            pending_target = path;
            movement_elapsed = 0;
            ChangeAttackPhase(AttackPhase::Prepare);
            return {};
        }
    }
    movement_elapsed = std::min(movement_interval, movement_elapsed + movement_time);
    if (movement_elapsed < movement_interval) return {};
    movement_elapsed = 0;
    std::vector<GridPosition> options;
    int best = std::abs(dx) + std::abs(dy);
    for (const auto offset : {GridPosition{1, 0}, GridPosition{-1, 0}, GridPosition{0, 1}, GridPosition{0, -1}}) {
        const GridPosition next{position.x + offset.x, position.y + offset.y};
        const int distance = std::abs(next.x - target.x) + std::abs(next.y - target.y);
        if (distance >= std::abs(dx) + std::abs(dy) || distance > best) continue;
        if (!SafeStep(board, snake, waiting, occupied, next)) continue;
        if (distance < best) { options.clear(); best = distance; }
        options.push_back(next);
    }
    if (!options.empty()) {
        position = options[GetRandomValue(0, static_cast<int>(options.size()) - 1)];
        run_remaining = movement_interval;
    }
    return {};
}

