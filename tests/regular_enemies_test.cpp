#include "include/common.h"
#include "include/snake.h"
#include "include/gamestate.h"
#include "include/board.h"
#include "include/room_template.h"
#include "include/room.h"
#include "include/game_textures.h"
#include "include/item.h"
#define private public
#define protected public
#include "include/game.h"
#undef protected
#undef private
#include <cassert>
#include <iostream>
#include <fstream>
#include <iterator>
#include <unistd.h>
#include <cstdio>

int main() {
    Board board(40,30);
    for (int x=0;x<40;++x) for(int y=0;y<30;++y) board.SetCell({x,y},GROUND);
    Snake squad; squad.body.emplace_back(); squad.body[0].position={13,10};
    std::vector<Soldier> waiting;
    Enemy vision({10,10},EnemyType::SkeletonArcher);
    assert(vision.CanSee(board,{13,10},6));
    assert(!vision.CanSee(board,{7,10},6));
    assert(!vision.CanSee(board,{10,13},6));
    assert(vision.CanSee(board,{12,13},6)); // Inside 60 degrees of forward.
    assert(!vision.CanSee(board,{15,14},6)); // Circular distance, not square.
    board.SetCell({11,10},WALL); assert(!vision.CanSee(board,{13,10},6));
    board.SetCell({11,10},GROUND); board.SetCell({11,10},WALL);
    assert(!vision.CanSee(board,{12,12},6)); // Closed diagonal corner.
    board.SetCell({11,10},GROUND);
    vision.Update(board,squad,waiting,0);
    const auto id=squad.body[0].runtime_id;
    assert(vision.tracked_soldier_id==id);
    squad.body[0].position={7,10};
    assert(vision.FindNearestSoldier(board,squad,waiting,squad.body[0].position));
    squad.body[0].position={25,10}; GridPosition target;
    assert(!vision.FindNearestSoldier(board,squad,waiting,target));
    assert(vision.tracked_soldier_id==0);
    squad.body[0].position={13,10};
    Enemy shade({10,10},EnemyType::BoneHound);
    squad.body[0].position={18,10}; shade.Update(board,squad,waiting,0);
    assert(shade.tracked_soldier_id); shade.SetDetectionReduction(1);
    shade.Update(board,squad,waiting,0); assert(!shade.tracked_soldier_id);
    // Every regular type is bounded and periodically stops to rotate.
    squad.body[0].position={35,25};
    for (int i=0;i<9;++i) {
        Enemy enemy({10,10},static_cast<EnemyType>(i));
        bool saw_look=false,turned=false;
        for (int tick=0;tick<1200;++tick) {
            const auto before=enemy.GetPosition(), before_face=enemy.facing;
            const bool was_looking=enemy.looking;
            enemy.Update(board,squad,waiting,1.f/60);
            assert(enemy.InPatrol(enemy.GetPosition()));
            if (was_looking && enemy.looking) {
                saw_look=true; assert(enemy.GetPosition()==before);
                if (enemy.facing!=before_face) turned=true;
            }
        }
        assert(saw_look && turned);
        enemy.SetPosition({20,10});
        enemy.Update(board,squad,waiting,1);
        assert(enemy.GetPosition().x==19); // Return if displaced outside patrol.
    }
    squad.body[0].position={13,10};
    Enemy crab({10,10},EnemyType::SkullCrab);
    crab.TakeDamage(20,{11,10}); assert(crab.hp==5);
    assert(crab.HasAnimatedSprite() && crab.SkullCrabFrame(0)==0);
    crab.run_remaining=.3f;
    for (int i=0;i<8;++i) assert(crab.SkullCrabFrame(.09*i+.01)==4+i);
    crab.run_remaining=0;
    crab.Update(board,squad,waiting,0); crab.TakeDamage(1,{11,10}); assert(crab.hp==4);
    assert(crab.SkullCrabFrame(0)==22);
    crab.Update(board,squad,waiting,.125f);
    assert(crab.SkullCrabFrame(0)==23);
    crab.Update(board,squad,waiting,.75f);
    assert(crab.SkullCrabFrame(0)==16);
    auto rock=crab.Update(board,squad,waiting,.125f);
    assert(crab.SkullCrabFrame(0)==17);
    assert(rock.projectiles.size()==1 && rock.projectiles[0].hit_effect==HitEffect::CrabStun);
    assert(rock.projectiles[0].visual==ProjectileVisual::Rock);
    crab.TakeDamage(1,{11,10}); assert(crab.hp==3);
    crab.Update(board,squad,waiting,1); crab.TakeDamage(10,{11,10}); assert(crab.hp==3);
    Enemy shield({10,10},EnemyType::ShieldSkeleton);
    shield.TakeDamage(3,{11,10}); assert(shield.hp==3 && shield.armor_hits==0);
    shield.TakeDamage(1,{11,10}); assert(shield.hp==2);
    Enemy bypass({10,10},EnemyType::ShieldSkeleton);
    bypass.TakeDamage(1,{9,10}); assert(bypass.hp==2 && bypass.armor_hits==1);
    assert(bypass.ShieldSkeletonFrame(0)==16);
    Enemy guard({10,10},EnemyType::ShieldSkeleton);
    assert(guard.HasAnimatedSprite() && guard.ShieldSkeletonFrame(0)==0);
    guard.run_remaining=.3f;
    for(int i=0;i<5;++i) assert(guard.ShieldSkeletonFrame(.1*i+.01)==3+i);
    guard.TakeDamage(5,{11,10});
    assert(guard.hp==3 && guard.armor_hits==0 && guard.ShieldSkeletonFrame(0)==14);
    guard.Update(board,squad,waiting,.1f);
    assert(guard.ShieldSkeletonFrame(0)==15);
    guard.Update(board,squad,waiting,.13f);
    assert(guard.block_animation_remaining==0 && guard.armor_hits==0);
    guard.TakeDamage(1,{11,10});
    assert(guard.hp==2 && guard.ShieldSkeletonFrame(0)==16);
    guard.Update(board,squad,waiting,.1f);
    assert(guard.ShieldSkeletonFrame(0)==17);
    guard.Update(board,squad,waiting,.1f);
    assert(guard.ShieldSkeletonFrame(0)<16);
    guard.ChangeAttackPhase(AttackPhase::Prepare);
    guard.pending_target={{11,10}};
    assert(guard.ShieldSkeletonFrame(0)==8);
    guard.UpdateAttack(.55f);
    assert(guard.ShieldSkeletonFrame(0)==11);
    assert(guard.UpdateAttack(.06f).attack_zone.size()==1 && guard.ShieldSkeletonFrame(0)==12);
    guard.UpdateAttack(.09f);
    guard.UpdateAttack(.06f);
    assert(guard.ShieldSkeletonFrame(0)==13);
    Enemy tomb({10,10},EnemyType::TombstoneSkeleton);
    for(int i=0;i<10;++i) tomb.TakeDamage(100,{11,10});
    assert(tomb.hp==6 && tomb.armor_hits==0 && tomb.movement_interval==.15f);
    tomb.TakeDamage(1,{9,10}); assert(tomb.hp==5);
    Enemy timid({10,10},EnemyType::TimidGhost);
    timid.TakeDamage(1); const float deadline=timid.escape_remaining;
    assert(timid.hp==2 && deadline>=1 && deadline<=1.5f);
    timid.Update(board,squad,waiting,.4f); timid.TakeDamage(1);
    assert(timid.hp==1 && timid.escape_remaining<deadline);
    assert(timid.GetPosition()==GridPosition({10,10}));
    timid.Update(board,squad,waiting,1.2f); assert(timid.IsDead() && timid.hp==1);
    Enemy killable({10,10},EnemyType::TimidGhost);
    killable.TakeDamage(3); assert(killable.IsDead());
    Enemy unaware({10,10},EnemyType::HostileGhost);
    unaware.TakeDamage(1,{9,10}); assert(unaware.IsDead());
    Enemy hostile({10,10},EnemyType::HostileGhost);
    squad.body[0].position={11,10}; hostile.Update(board,squad,waiting,0);
    assert(hostile.alerted); hostile.TakeDamage(1,{11,10}); assert(hostile.hp==3);
    auto counter=hostile.Update(board,squad,waiting,.8f);
    assert(counter.damage==2 && counter.attack_zone.front()==GridPosition({11,10}));
    hostile.TakeDamage(1,{11,10}); assert(hostile.hp==2);
    Enemy necro({10,10},EnemyType::Necromancer);
    squad.body[0].position={13,10}; necro.Update(board,squad,waiting,0);
    necro.TakeDamage(1,{13,10}); assert(necro.hp==7 && necro.stun_remaining==1.5f);
    assert(necro.Update(board,squad,waiting,1).projectiles.empty());
    necro.stun_remaining=0; necro.attack_phase=AttackPhase::Ready;
    necro.Update(board,squad,waiting,0);
    auto fire=necro.Update(board,squad,waiting,1.2f);
    assert(fire.projectiles.size()==1 && fire.projectiles[0].visual==ProjectileVisual::Fireball);
    necro.attack_phase=AttackPhase::Ready; necro.Update(board,squad,waiting,0);
    auto bind=necro.Update(board,squad,waiting,1.2f);
    assert(bind.projectiles[0].hit_effect==HitEffect::Binding);
    necro.attack_phase=AttackPhase::Ready; necro.Update(board,squad,waiting,0);
    auto summon=necro.Update(board,squad,waiting,1.2f);
    assert(summon.summons.size()==1 && summon.summons[0]!=squad.body[0].position);
    necro.spell_cycle=2; necro.living_summons=4; necro.attack_phase=AttackPhase::Ready;
    necro.Update(board,squad,waiting,0);
    assert(necro.Update(board,squad,waiting,1.2f).summons.empty());
    // Reusable statuses: attached leader vs follower, shield and protection rejection.
    RoomCatalog catalog; assert(catalog.LoadAll("map/map_manifest.json")); game g(catalog);
    assert(g.InitGameObject()); g.state.currentScreen=STAGE; g.enemies.clear();
    EnemyAction protected_hit;
    protected_hit.attack_zone={g.spawn_snake.GetHeadPosition()}; protected_hit.damage=1;
    protected_hit.hit_effect=HitEffect::CrabStun;
    g.ProcessEnemyAttack(protected_hit);
    assert(g.spawn_snake.body[0].hp==3 && g.spawn_snake.body[0].stun_remaining==0);
    g.spawn_snake.UpdateMovement(1); g.spawn_snake.UpdateMovement(1); g.spawn_snake.UpdateMovement(1);
    g.spawn_snake.body.clear(); g.spawn_snake.body.emplace_back(); g.spawn_snake.body.emplace_back();
    g.spawn_snake.body[0].position={10,10}; g.spawn_snake.body[1].position={11,10};
    EnemyAction stun; stun.attack_zone={{10,10}}; stun.damage=1; stun.hit_effect=HitEffect::CrabStun;
    g.ProcessEnemyAttack(stun);
    assert(g.spawn_snake.body[0].hp==2 && g.MovementLocked());
    assert(g.spawn_snake.body[0].stun_remaining==2 && g.spawn_snake.body[1].stun_remaining==2);
    g.inventory.items={GetFireball()}; g.inventory.selected=0;
    g.UseLeaderItem(); assert(g.projectiles.empty() && g.inventory.items[0].cooldown_remaining==0);
    g.state.currentScreen=PAUSE_MENU; g.FixUpdate(10); assert(g.spawn_snake.body[0].stun_remaining==2);
    g.state.currentScreen=STAGE; g.UpdateSoldierStatuses(2); assert(!g.MovementLocked());
    stun.attack_zone={{11,10}}; g.ProcessEnemyAttack(stun);
    assert(g.spawn_snake.body[1].attack_disabled_remaining==3 && !g.MovementLocked());
    g.spawn_snake.body[1].attack_disabled_remaining=0;
    g.spawn_snake.body[1].ghost_time=0; g.spawn_snake.body[1].shield_charge=true;
    g.ProcessEnemyAttack(stun); assert(g.spawn_snake.body[1].attack_disabled_remaining==0);
    assert(!g.spawn_snake.body[1].shield_charge);
    g.ProcessEnemyAttack(stun); assert(g.spawn_snake.body[1].attack_disabled_remaining==0);
    g.detached_soldiers.emplace_back(SoldierType::Veteran); auto& veteran=g.detached_soldiers.back();
    veteran.position={12,10}; veteran.has_joined_squad=true;
    stun.attack_zone={{12,10}}; g.ProcessEnemyAttack(stun);
    assert(veteran.attack_disabled_remaining==3 && !veteran.CanAttack(false));
    g.spawn_snake.body[0].ghost_time=0;
    stun.attack_zone={{10,10}}; stun.hit_effect=HitEffect::Binding; g.ProcessEnemyAttack(stun);
    assert(g.MovementLocked() && g.spawn_snake.body[0].binding_remaining==2);
    // Actual rock projectile carries its status through collision resolution.
    g.UpdateSoldierStatuses(3); g.spawn_snake.body[0].hp=3; g.spawn_snake.body[0].ghost_time=0;
    ProjectileSpawn projectile; projectile.position={7,10}; projectile.direction={1,0};
    projectile.hostile=true; projectile.hit_effect=HitEffect::CrabStun; projectile.visual=ProjectileVisual::Rock;
    for(int x=6;x<=12;++x) g.board.SetCell({x,10},GROUND);
    g.SpawnProjectiles({projectile}); g.UpdateProjectiles(.5f);
    assert(g.spawn_snake.body[0].stun_remaining==2 && g.projectiles.empty());
    // All regular types can be placed by debug controls.
    for(int i=0;i<9;++i) { g.SpawnTestEnemy(static_cast<EnemyType>(i)); assert(g.enemies.back()->GetType()==static_cast<EnemyType>(i)); }
    // Authored marker names run through the real JSON/room/spawn path.
    const char* markers[]={"grave_zombie","skeleton_archer","bone_hound","skull_crab","shield_skeleton",
        "tombstone_skeleton","timid_ghost","hostile_ghost","necromancer"};
    std::ifstream original("map/normal/testmap_down.json");
    const std::string original_json((std::istreambuf_iterator<char>(original)),std::istreambuf_iterator<char>());
    assert(!original_json.empty());
    for(int i=0;i<9;++i) {
        std::string json=original_json;
        std::size_t offset=0;
        while((offset=json.find("\"enemy\"",offset))!=std::string::npos) {
            const std::string replacement=std::string("\"")+markers[i]+"\"";
            json.replace(offset,7,replacement); offset+=replacement.size();
        }
        char path[]="/tmp/rougesnake-enemy-map-XXXXXX";
        int fd=mkstemp(path); assert(fd>=0); close(fd);
        {std::ofstream out(path); out<<json; assert(out.good());}
        RoomTemplate room; assert(room.LoadFromFile(path)); std::remove(path);
        assert(g.room.Load(room,g.board)); g.InitRoomObject(); assert(!g.enemies.empty());
        for(const auto& enemy:g.enemies) assert(enemy->GetType()==static_cast<EnemyType>(i));
    }
    // Game owns minions, inserts safely after AI iteration, and enforces per-owner limit.
    g.enemies.clear(); g.projectiles.clear(); g.detached_soldiers.clear();
    for(int x=0;x<40;++x) for(int y=0;y<30;++y) g.board.SetCell({x,y},GROUND);
    g.spawn_snake.body[0].position={13,10}; g.spawn_snake.body[0].hp=3;
    g.spawn_snake.body[1].position={30,20}; g.spawn_snake.SetMovementInterval(1000);
    g.enemies.push_back(std::make_unique<Enemy>(GridPosition{10,10},EnemyType::Necromancer));
    auto* caster=g.enemies[0].get(); caster->spell_cycle=2;
    caster->attack_phase=AttackPhase::Prepare; caster->phase_elapsed=1.19f;
    g.FixUpdate(.02f);
    assert(g.enemies.size()==2 && g.enemies[1]->summon_owner==caster->GetId());
    for(int i=0;i<3;++i) {
        auto minion=std::make_unique<Enemy>(GridPosition{20+i,20},EnemyType::ShieldSkeleton);
        minion->summon_owner=caster->GetId(); g.enemies.push_back(std::move(minion));
    }
    caster->spell_cycle=2; caster->attack_phase=AttackPhase::Prepare; caster->phase_elapsed=1.19f;
    g.FixUpdate(.02f); assert(g.enemies.size()==5 && caster->living_summons==4);
    caster->TakeDamage(100); g.FixUpdate(.02f); assert(g.enemies.size()==4);
    for(const auto& minion:g.enemies) assert(minion->GetType()==EnemyType::ShieldSkeleton);
    std::cout << "Regular enemy behavior and status tests passed\n";
}
