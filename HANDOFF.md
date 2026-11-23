# Rouge Snake development handoff

Updated: 2026-11-10. This document transfers project context between computers and Codex chats. It does not synchronize chat history or files automatically.

## Start here

1. Read `AGENTS.md`, this file, and `GAME_DESIGN.md` in this directory.
2. Inspect the actual source and `git status` before making recommendations or changes.
3. Discuss design before implementation. The user normally prefers to implement C++ personally; direct requests to implement authorize the specified change.
4. Present UI layouts for review before implementing them.
5. Work on one agreed milestone at a time. Do not treat proposals as approved mechanics.

The Git repository root is currently the parent of this directory. The active project is `Untitled/`, not the old files in the repository's last commit.

## Current prototype

- C++14 and raylib. JSON room templates and a room catalog supply the map.
- Continuous grid movement with a leader and individual typed followers. Self-overlap is allowed. Walls/gaps are lethal; ordinary enemy contact causes no combat damage.
- Leader death ends the run. Followers have individual HP and protection. A killed follower is removed; surviving followers behind them detach and wait on the map.
- Leader contact rescues one waiting soldier per movement step if capacity allows. HP, type, identity, protection, and recruitment history persist.
- Basic and Veteran soldiers use automatic melee. Previously recruited Veterans can fight detached; fresh waiting recruits cannot. Archer cannot fight detached.
- Random recruitment replaces active food, score, and combo. Defaults: attempts every 5 gameplay seconds, base chance 50%, no spawn at 2 or more waiting soldiers, Basic/Veteran/Archer weights 60/20/20. Recruitment does not heal. Healing uses separately collected shards.
- Current capacity is **20 followers plus the leader**, increased from 8 to test menu scrolling. This is a testing setting, not a final balance decision.
- Successful room transitions preserve the attached squad and clear waiting soldiers/projectiles. Recruitment timing carries across rooms.

## Recent changes not fully reflected in older documents

### Archer targeting

`src/soldier.cpp` refreshes a list of live, in-range target positions in enemy-vector order. The Archer selects the first, not the nearest. During preparation, aim follows the selected enemy's current position relative to the Archer's current position. Dead/out-of-range enemies drop out; the next eligible enemy becomes first. Empty targeting cancels preparation. Own-cell targets are excluded.

Arrows use eight grid directions, fixed after launch. This replaces the old perpendicular-to-movement rule. It is not arbitrary-angle aiming, a persistent enemy identity queue, or homing.

### Main menu and Game Over

Dark squad-themed prototype, Start/Retry buttons, Enter or mouse support. Failed restart stays at Game Over, logs failure, and displays an error. Successful initialization enters gameplay.

### Gameplay HUD

Window: 640 × 560. An 80-pixel top panel sits above the original 640 × 480 room. A Camera2D drawing offset preserves logical grid coordinates.

The HUD shows follower count/capacity and Basic/Veteran/Archer totals, excluding the leader and waiting soldiers. No HUD HP: sprite appearance shows health. Cipher/item HUD now reflects leader inventory. A separate HEAL counter displays collected consumable shards.

### Paused expedition menu

- Tabs: Squad, Items, Enemies, Boss Travel. Items shows carried leader items and consumable shards; Enemies and Boss Travel remain placeholders. Combat effects are not designed yet.
- Gameplay, attacks, arrows, protection, and recruitment timers stop while `PAUSE_MENU` is active.
- Squad list includes leader and followers, with selected member HP/details. Leader information can expand when leader types are designed.
- Eight rows are visible at a time; selection scrolls through a larger squad. User tested capacity 20 and reported scrolling works.
- Only followers can Detach. Leader selection is allowed for future healing/info, never detachment.
- Detach removes only the selected follower, preserves their position/HP/type/identity/protection, cancels unfinished combat, and places them in waiting storage. Followers behind them remain attached. This is distinct from casualty detachment.
- Detach uses confirmation. Heal consumes one shard to restore 1 HP to the selected living leader/follower, without exceeding max HP.
- User originally imagined a horizontal chain of selectable soldiers, but agreed to test the vertical list first. Do not replace the layout without discussion.

## Controls

| Context | Controls |
| --- | --- |
| Main menu / Game Over | Enter or click Start/Retry; Esc quits |
| Gameplay | Arrow keys steer; A/D cycles items; Space uses equipped item; Tab or Esc opens paused menu |
| Paused menu | Q/W previous/next tab, wrapping at ends |
| Squad list | Up/Down selects member; Enter opens actions |
| Follower actions | Up/Down chooses Detach/Heal; Enter heals or selects Detach, then Enter confirms |
| Back / resume | Esc cancels confirmation, backs out of actions, then resumes; Tab resumes directly |
| Development shortcuts | K/L/O adds Basic/Veteran/Archer while playing; I damages node index 2; J spawns a filler item pickup; U spawns Dawn Veil; P spawns Fireball |

The window close button still exits. Automatic raylib Esc-to-exit is disabled so Esc can operate the pause menu.

## Healing Shards (implemented)

- One shard spawns per room visit on randomly selected unoccupied ground, after squad/enemy placement. No eligible cell means no spawn. No timed respawn within a visit.
- Exclude attached squad, living enemies, living waiting soldiers, entrances, exits and hazards. Recruitment also excludes an active shard's cell.
- Only leader contact collects it. Pickup adds one shared shard, not HP. The ground marker is a mint diamond with a dark cross.
- Start each run with zero collected shards. Collected supply persists through room transitions and resets on restart. A successful transition replaces the uncollected room shard; early failed transitions retain it.
- Menu: select member, Enter for actions, Up/Down selects Detach or Heal, Enter applies. Leader defaults to Heal and cannot detach. Heal is visually disabled at full HP or zero supply. Dead/invalid targets are rejected without consuming supply.
- Items tab has a distinct Consumables section. Healing is separate from equipment/item slots. The HUD shows HEAL xN.
- Release and Debug macOS builds passed. Temporary headless checks covered placement, exhausted cells, leader-only one-time collection, healing limits and resource use, menu healing, transition persistence, restart reset, and recruit exclusion. Visual pickup/healing playtest remains pending.
- Next: playtest shard visibility, pickup, and menu operation. Future balance and actual item/enemy/boss systems still need design. No rare-drop probability or three-charge starting supply was implemented.

## Leader inventory and item controls (implemented after healing)

- The leader owns and uses combat items; future effects may affect squad/enemies/environment. Real effect designs remain pending.
- Capacity is cipher length + 2. Current test cipher is STAR, giving six slots. Cipher matching reads item letters, ignores order, and consumes each matching item once for duplicate letters. No boss gate or clue-reveal mechanics yet.
- A/D cycles selection with wrapping. Space activates a ready item. Individual cooldowns continue while another item is selected, including dropped items while in the room; all pause with the menu.
- Empty inventory at run start. Normal item reward sources are not implemented. J cycles through the 14 real filler items on safe ground. Fillers are passive: Space does not activate them or start a cooldown. Diagnostic TestSignal remains only as a framework test effect, not in the filler pool.
- Leader contact collects at most one ground item per movement step. With free slots, append it and preserve the existing selection (first item equips automatically). At capacity, swap into the equipped slot and leave the old item at that cell with its cooldown intact.
- Dropped items require leaving their cell before pickup eligibility returns. Ground items clear on successful room transition; carried inventory/cooldowns persist. Restart clears inventory and selection.
- HUD shows inventory letters, selected item and remaining cooldown, cipher matches, and separate HEAL supply. In Items menu, Up/Down inspects and Enter equips; resume before using Space.
- Debug shortcuts: I damages follower index 2; J spawns a filler pickup; K/L/O adds Basic/Veteran/Archer. A is no longer a debug damage key.
- Release/Debug builds and temporary headless inventory/integration checks passed. Tests covered duplicate matching, wrapping, cooldowns, pause, equipping, swaps, drop lock, transition persistence, safe spawning and restart. User reported inventory operation works. Filler-specific visual playtest remains pending.
- General Item now has stable id, name, category, letter, description, effect and per-instance cooldown. The 14 GDD fillers are defined in GetFillerItems() in src/item.cpp. Descriptions are flavor-only and do not repeat cipher letters; letters have a separate UI field. Cryptbound Book is passive with clue reveal explicitly deferred.
- Persistent catalog tests: tests/filler_items_test.cpp. Mac Release/Debug builds and temporary game-level pickup/swap/transition regressions passed after the filler change.
- Next: playtest filler UI, then design a small set of actual leader-usable combat items before enemy redesign.

## Build and run

### Latest spell/aura decisions (2026-11-13)

Air Bounce, Void Echo, Rift Mark, Blood Oath, and Bone Mantle are removed from Rouge Snake's planned roster. Remaining spells: Fireball, Water Wall, Earth Pillar, Lightning Chain, Shadow Blink, Ice Spike, Grave Bloom. Remaining auras: Saint's Halo, Dawn Veil, Grave Shade, Hollow Night.

Auras now have NO timed expiry or remnants. They are passive while carried and disappear permanently when dropped/replaced, losing both effect and cipher credit. Fresh aura ground pickups remain collectible. Identical effects do not stack; multiple copies still occupy slots and contribute separate letters. Dawn Veil is implemented: one shard heals 2 HP instead of 1, capped at maximum, on selected leader/follower. Removing the last copy immediately returns healing to 1 HP. U spawns a safe-ground Dawn Veil for testing (also in remote-play development buttons). Other auras/spells remain unimplemented. Release/Debug builds and persistent aura/filler/gameplay tests passed; visual verification is pending. See tests/aura_items_test.cpp and tests/aura_gameplay_test.cpp. Next: playtest then design Fireball.

### Separate native remote-play companion

`../tools/remote-play/` contains a Mac-only window capture/input helper and Python HTTP server with a responsive browser client. It streams the actual native executable; gameplay/build files were not modified for it. See its README for startup, Tailscale Serve, and permission steps.

Use `sh tools/remote-play/run.sh --launch-game` from the repository root (omit launch flag when already running). Default loopback port 8787, 20 fps JPEG frames, token-authenticated access, one controller, keyboard/touch buttons and disconnect key release. Tailscale Serve proxies this privately. Screen Recording and Accessibility permissions must be approved on the Mac. No audio or Windows hosting. A locked/sleeping Mac can block capture/control. Do not claim end-to-end streaming is verified solely from compilation or HTTP tests.

Always launch with this directory as the working directory: `map/` and `sprite/` paths are relative.

macOS prerequisites: Apple Command Line Tools, Homebrew raylib. These were already installed on the Mac used in this chat.

```sh
make -j4
./RougeSnake
make -j4 BUILD_MODE=DEBUG PROJECT_NAME=RougeSnakeDebug
```

Windows uses the existing raylib/w64devkit configuration. From this directory:

```powershell
& 'C:\raylib\w64devkit\bin\mingw32-make.exe'
.\RougeSnake.exe
```

Check the installed Windows toolchain paths first. Windows has not been rebuilt since these changes. The Makefile defaults to `C:/raylib/raylib-min`; IntelliSense has separate paths that may need alignment with the actual installation.

VS Code has platform-specific tasks/configurations in both the repository root and this directory. On Mac, choose `Launch RougeSnake (macOS)` for debug. Actual F5 debugger launch remains unverified.

Objects are isolated by OS and build mode under `obj/`. Automatic header dependencies are enabled. `.gitignore` excludes compiler outputs, libraries/debug symbols, and the packaged game ZIP. The macOS executable links Homebrew raylib dynamically and is not a standalone release package.

## Verification and remaining work

- Release/Debug macOS builds passed for the HUD and paused menu. Release passed after increasing capacity to 20.
- Temporary headless regression checks passed for restart failure/retry, Archer priority/range/death/cancellation, menu input, HUD counts/dimensions, paused updates, leader detach guard, confirmation, selected-only detach, preserved state, and selection bounds.
- Those checks were in `/tmp`, not committed reusable test files. Do not claim they are available or rerun on another computer.
- Earlier design notes record 71 regression scenarios for older recruitment/combat behavior; they were not rerun as a complete suite in this chat.
- User approved the displayed HUD and reported expanded-squad scrolling works. Broad combat/recruitment/transition playtesting remains useful. Do not infer complete visual verification from builds or headless tests.
- Existing virtual-method and unused-field warnings remain. Room-load atomicity and malformed-map handling need review. Actual combat item effects, full cipher/clue progression and gates, enemy types/encyclopedia, bosses, and teleport gating remain future work. Healing and inventory are implemented.

## Documentation drift

`GAME_DESIGN.md` was reconciled on 2026-11-14 with current source and agreed decisions: targeting, capacity, menus/HUD, detachment, healing, inventory/fillers, all current spell/aura behavior, controls, builds/remote play and verification boundaries. Prefer its current sections over older incremental notes in this handoff; historical tests remain historical. Recheck source before changing behavior and follow AGENTS.md.

`RougeSnake_Implementation_Tracker.xlsx` was revised for squad gameplay earlier in this chat. Later menus, targeting, HUD, and capacity changes have not been reconciled into it. Do not use its older task statuses as proof that these newer changes are missing.

## Switching devices

Use Git to transfer source/assets/docs. Build outputs remain local. Signing into Codex does not by itself transfer local repository changes.

1. Check `git status` and review changes.
2. Commit the intended changes and push the working branch before switching.
3. Pull that branch on the other device before editing.
4. For simultaneous development, use different branches for separate tasks; merge deliberately.
5. Update this handoff after each milestone: decisions, verification, unresolved issues, next task.

**Current Git issue:** the working tree shows old root project files as deleted, the active `Untitled/` tree as untracked, modified root VS Code files, and untracked generated spreadsheet exports in `outputs/`. Review this migration and choose intended files before staging. Do not blindly stage everything, restore old files, or discard work. No commit or push was performed in this chat.

Suggested opening prompt on the other device:

> Continue Rouge Snake. Read Untitled/AGENTS.md, Untitled/HANDOFF.md, and Untitled/GAME_DESIGN.md. Inspect current source and Git status. Follow the design-first workflow. Healing Shards are implemented; review the handoff and discuss the next milestone before changing gameplay.

## Fireball (implemented 2026-11-14)

- Leader spell item: Fireball, letter F. P spawns a safe-ground pickup for testing, including via the remote-play development controls. Collect, select with A/D or the Items menu, and press Space during gameplay.
- Initial tunable defaults: damage 1, speed 20 grid cells/second, range 8 cells, per-instance cooldown 2 seconds. No explosion, piercing, burning, or mana.
- Launches from the leader's current cell, travels ahead along current movement (not queued movement or enemy targeting), with fixed direction after launch. Orange/yellow fireball visual is distinct from Archer arrows.
- Reuses existing crossed-cell checks: first living enemy absorbs the hit; walls/empty/outside cells block; gaps are crossed. Attached/waiting soldiers are not targets. Range expiry and successful room transition clear the projectile.
- Carried cooldowns continue while another item is selected, persist across room changes, and pause with the menu. Restart clears inventory and projectiles.
- Release/Debug builds and persistent tests/fireball_gameplay_test.cpp passed, including four directions, cooldown gates/independence, first-hit collision, wall/gap behavior, range, pause, transition/restart and Arrow visual default. Existing aura gameplay tests also passed. Visual playtest remains pending.
- Next: playtest/tune Fireball before choosing the next spell or redesigning enemies.

## Expanded spell/aura batch (latest source behavior)

Saint's Halo is now a spell (S, cooldown 180s), not an aura. Shadow Blink is removed. All seven spells and three remaining auras are implemented. The current table in GAME_DESIGN.md supersedes earlier partial-roster/design-pending notes above.

- P cycles Fireball, Saint's Halo, Ice Spike, Lightning Chain, Water Wall, Earth Pillar, Grave Bloom ground pickups. U cycles Dawn Veil, Grave Shade, Hollow Night. Collect/select/use normally. Remote-play button labels now say Cycle spells / Cycle auras; key mapping is unchanged.
- Halo charges belong to each attached soldier, including leader, never stack, survive detachment/rescue/room changes, and are consumed before HP on an unprotected attack. New recruits don't inherit them.
- Lightning's six-cell detection square chooses nearest first, then up to two three-cell jumps without repeat victims. Water Wall is three cells across, five ahead, lasts five seconds. Pillar targets nearest within six cells and lasts three seconds. Both block enemy movement and all projectiles but let the squad through.
- Grave Bloom is one stationary attacker within three cells of the squad, lasts twenty seconds, strikes nearest within four cells for one damage each second. This prototype directly attacks; no skeleton summons or autonomous allied actors were added.
- Ice Spike slows only movement (50%, two seconds). Grave Shade reduces attached-target detection by one, minimum one, so the basic enemy's current radius is unchanged. Hollow Night adds one damage for attackers at one HP; Grave Bloom has no HP and stays at base damage.
- Target/placement failures refund the attempted cooldown. World spell effects clear on successful room changes/restart, not early failed transition. All gameplay timers pause in the menu.
- Added src/spell.cpp and tests/spell_catalog_gameplay_test.cpp, tests/enemy_spell_effects_test.cpp. Six standalone executables passed: filler, aura item, aura gameplay, fireball gameplay, expanded spell gameplay, enemy-effect timing/detection. Release/Debug builds passed. Visual verification is pending. Next: playtest these effects and tune before enemy redesign.

## Grave Zombie baseline (2026-11-15)

The generic Enemy now has EnemyType::GraveZombie and GetType()/GetName(), defaulting existing constructors to Grave Zombie. `enemy` and `grave_zombie` map markers both spawn it. Stats and behavior are unchanged: 3 HP, random safe movement, adjacent/diagonal targeting, 0.5-second warning, 1 damage, 0.08-second Attack, 1-second recovery, no contact damage. Placeholder body is muted green. No loot, chasing, respawn, new enemy subclass or encyclopedia was added.

Release/Debug and grave_zombie_test.cpp passed, plus four existing gameplay regressions. Visual playtesting remains pending. Next: design Skeleton Archer before implementing it. User clarified only projectiles might move freely later; squad grid movement stays and that projectile refactor is deferred.

## Continuous projectiles (2026-11-17; supersedes earlier grid-arrow notes)

Characters stay on the existing grid. Projectile runtime position/direction are Vector2 in pixels; spawn origins remain grid cells, speed/range inputs are converted from tile-width units. Arrows aim at the exact selected enemy center when released, with no homing. Fireball/Ice Spike keep leader-forward aim. Arrows are 160 px/s; Fireball/Ice Spike 320 px/s; range is Euclidean 128 px for all.

A 2-pixel circular hitbox is swept along the full frame path against enemy and blocked-tile rectangles, including exact rounded corners. Earliest contact wins; terrain beats enemy ties, enemy-vector order breaks equal enemy contacts. Empty/outside terrain, walls and temporary barriers block; gaps and soldiers do not. This replaces discrete cell stepping and makes diagonal speed/range consistent. Pause, item cooldowns and room cleanup stay unchanged.

New tests/continuous_projectile_test.cpp and updated Fireball pixel assertions pass, along with existing spell/aura/enemy gameplay checks. Visual review of continuous arrows/fireballs/ice is still needed before Skeleton Archer design.

## Skeleton Archer (2026-11-17; current enemy milestone)

Implemented EnemyType::SkeletonArcher and `skeleton_archer` room markers alongside legacy Zombie markers. H spawns a safe-ground test Archer, including a remote-play development button (restart/rebuild companion to load new H forwarding). Existing maps were not changed.

Stationary, 3 HP, radius-6 detection including diagonals, nearest living attached/waiting target, attached-first ties. Refresh nearest current target during 0.7-second yellow warning; cancel into recovery if no eligible target remains. Fires one arbitrary-angle non-homing red arrow: 1 damage, 240 px/s, 160 px range, 2 px radius. 0.08-second Attack and 1.5-second recovery. Close-range stab/retreat not implemented.

Projectile requests carry hostile allegiance. Enemy arrows ignore enemies and collide with the earliest living soldier, reusing shields/protection/detachment/head-death behavior. Protected targets still absorb shots. Terrain/barriers block and gaps pass. New arrows begin moving next fixed update; shots survive shooter death. Leader death stops subsequent projectile and Bloom processing. Current frame order spawns enemy arrows after advancing old projectiles and before follower releases.

Release/Debug and the persistent skeleton_archer_test.cpp passed; six existing gameplay regression executables also passed. Full fixed-update emission, marker alias loading, waiting interception, owner death and transition cleanup were checked. Visual playtest remains pending. Next: test warning/aim/interception, then design another enemy or enemy-info menu.

## Skeleton Archer bounded roaming (2026-11-18)

Replaces the earlier stationary baseline. Archer home is its spawn cell, radius 3 (7 x 7 square), with a random legal cardinal step every 0.3 seconds while Ready with no target or during recovery. Aiming/firing are stationary. Outside-home displacement causes movement back toward home before target acquisition; blocked direct returns wait, without teleport/pathfinding. Moves avoid hazards, temporary barriers, living soldiers and other living enemies. Slowing affects movement only; pause freezes it. Existing attack timing/projectile behavior and Zombie movement remain unchanged.

Release/Debug and eight gameplay executables passed, including the new tests/archer_roaming_test.cpp for bounds, movement phases, slow timing, blocked paths/occupancy and returning home. Visual playtesting remains pending. H still spawns the Archer for testing.

## Bone Hound and upcoming enemy rules (latest)

Bone Hound implemented: N spawns it; bone_hound map marker supported. 3 HP, radius-six nearest target, 0.08-second safe pursuit steps, 0.45-second locked warning, at most three-cell rush for one damage, 0.08-second display, 1.2-second recovery. Rush never extends beyond its warned cells, rechecks hazards/barriers/occupancy, and bites the first soldier without occupying their cell. No contact damage/loot/pathfinding/retreat. Nine gameplay test executables passed, including new tests/bone_hound_test.cpp; visual testing remains pending.

Skull Crab and reusable stun are design-only: leader hit stuns whole squad for two seconds; follower hit prevents that member attacking for three seconds while following continues. Detailed shield/protection, interruption/refresh and detached handling must be settled before status implementation.

Timid Ghost redesign is design-only: no attacks, teleports when attacked, at most three teleports then disappears. The old movement-triggered disappearance is superseded. Safe destinations, hit/lethal ordering, final disappearance timing and reward handling need discussion. See GAME_DESIGN.md; do not claim either future enemy/status system exists yet.

## Default wandering policy (2026-11-18)

User instruction: enemies wander around the map by default; stationary types require explicit user specification. Saved in AGENTS.md and GAME_DESIGN.md for future chats. Existing Skeleton Archer radius-three home bound is preserved. Bone Hound now randomly wanders on safe cardinal neighbors every 0.3 seconds without a detected target, then pursues at its existing 0.08-second interval. Warned rush and stationary attack/recovery behavior are unchanged. Avoid hazards/barriers/living soldiers/other enemies; boxed-in Hounds wait. Release/Debug and four enemy regression programs passed. N remains the Hound test key.

## Bone Hound target memory (latest 2026-11-18)

Hounds now remember their initially detected individual soldier and resume chasing after attack/recovery even beyond detection range. A nearer decoy does not cause retargeting. Each Soldier gets a unique runtime_id on creation; transfer/copy preserves it through body-vector changes, detachment and rescue. Optional story character_id is unchanged. Dead/removed target clears memory; reacquire nearest eligible target in detection range or return to wandering. Room replacement/restart recreates Hounds with empty memory. Existing greedy pursuit still waits if blocked; no new pathfinding was added.

Release/Debug and ten gameplay executables passed, including new tests/hound_target_memory_test.cpp for post-attack pursuit beyond range, decoys, detach/rescue, vector reallocation/index changes, target death and own-cell overlap safety. Visual review remains pending.

## Hound range correction (supersedes unlimited pursuit)

User clarified target memory must not bypass detection range. Bone Hound now keeps remembered identity only while within radius six (five for attached targets under Grave Shade). After attack/recovery and on Ready pursuit updates, dead/removed/out-of-range targets are forgotten. Reacquire another in-range member or switch to safe wandering. Locked rush warning/release is unchanged. Release/Debug builds and five enemy regression executables passed; the memory test now covers post-attack escape, wandering and reduced detection radius.

## Bone Hound detection tuning

Detection radius increased from six to eight cells, seven against attached members under Grave Shade. Keep the range-limited memory/reacquisition/wandering rule. Release/Debug builds and both Hound test programs passed after the change. Next enemy discussion: Skull Crab and its reusable stun effects.

## Regular enemies, cone vision, patrols and Crab stun (2026-11-19; latest)

This milestone supersedes older enemy movement/detection notes and the three-teleport Timid Ghost concept. GAME_DESIGN.md has not yet been synchronized with this milestone; use these approved rules and source as the current implementation reference. Bosses (Old Gravekeeper, Ancient Cult) and rewards remain deferred.

All nine regular types use spawn-centered square patrol bounds, safe cardinal steps, and a walk/pause/look cycle: walk for 2 movement seconds, stop for 1.6, turning 90 degrees every 0.4 seconds. New acquisition uses a 120-degree cone, Euclidean distance, and supercover wall/empty-terrain visibility (closed corners block). Temporary spell barriers also block acquisition. Initial facing is right. Draw short cone edges and facing line, rather than filling the map with detection overlays. Grave Shade subtracts one cell for attached targets, minimum one; waiting detection is unchanged.

Nearest visible living soldier is acquired (attached-first ties). Every combat type now remembers that soldier's runtime_id while within its detection distance, even behind its facing or behind a wall. Death/removal/out-of-range forgets and requires a new cone acquisition. Released projectiles still collide with walls. Pursuit/retreat/rush cannot leave patrol bounds. Displaced enemies return toward home before engaging; no pathfinding detours. Existing Archer bound remains three cells. Idle movement is at least 0.3 seconds per step; slow affects movement/search progress, not attack clocks. Pause freezes all timers.

Prototype defaults (HP / detection radius / patrol radius): Zombie 3/1/3, Archer 3/6/3, Hound 3/8/8, Crab 5/6/4, Shield Skeleton 3/5/5, Tombstone Skeleton 6/5/5, Timid Ghost 3/5/4, Hostile Ghost 3/6/5, Necromancer 8/7/5. Existing Archer arrows and Hound rush timing/damage remain, but their acquisition/search now uses the common vision/patrol rules.

- Skull Crab: completely immune while closed; open during one-second Prepare and one-second Attack. Fires one 1-damage rock halfway through that two-second window, 160 px/s, 160 px range, then two-second closed recovery. Repositions away from nearby targets during recovery, within home bounds.
- Shield Skeleton: approaches, short-sword strike (one damage, 0.6-second warning). First frontal hit consumes shield without HP loss. Side/rear bypass; shield does not regrow.
- Tombstone Skeleton: six body HP, ten frontal hits absorbed regardless of damage per hit. Side/rear bypass armor. Two-damage adjacent strike; armored movement 0.6 seconds and warning one second. Broken tombstone stays broken: movement 0.15 seconds, warning 0.45 seconds, fist strike still two damage. Front is the facing half-plane; direct effects and all allied projectile/melee paths now supply their source.
- Timid Ghost: never attacks, three HP. First damaging hit starts one random 1–1.5 second countdown; remains stationary and vulnerable, flashes as a temporary escape cue. Later hits do not reset the timer. Kill before expiry or it disappears permanently from that room without a reward. No relocation or teleport counter.
- Hostile Ghost: one-hit kill while never alerted; once alerted, ordinary three HP. Approaches for a two-damage melee strike with a 0.8-second counter warning. During that warning, the first incoming hit is blocked and a nearby attacker is counter-targeted; further hits damage normally. Counter cannot damage a distant shooter remotely. Magenta ring marks counter stance. No contact damage.
- Necromancer: cycles Fireball, Binding, Summon; 1.2-second casting, two-second recovery. Fireball/binding deal one damage, 240 px/s, 160 px range. Binding stops movement for two seconds but leaves attacks enabled; an attached bound soldier holds the following column. Damage during casting interrupts into recovery and stuns caster for 1.5 seconds. Summons one Shield Skeleton at a safe adjacent cell, maximum four living minions per caster. Game inserts requests after iteration and tracks ownership by stable enemy ID; minions remain after caster death. Crowded casts can fail safely.

Reusable HitEffect travels from hostile projectile requests through collision resolution. Crab rock hits: leader stops attached squad movement and attacks (including leader item use) for two seconds; follower or waiting soldier cannot attack for three seconds but following continues. Cancel active preparations on stun; already released projectiles continue. Repeat valid hits refresh to at least the full duration, do not add durations. Shield, individual damage protection, and room-entry invulnerability prevent the status. Timers live on individual soldiers and survive detach/rescue; pause freezes timers, restart creates fresh soldiers. Status sprite labels: ST full stun, X attack disabled, B bound. No squad-HP HUD added.

Room markers: skull_crab, shield_skeleton, tombstone_skeleton, timid_ghost, hostile_ghost, necromancer; existing enemy/grave_zombie/skeleton_archer/bone_hound remain compatible. Existing authored maps stay unchanged. M cycles the six new types on safe ground, with a short spawned-name message. H and N still spawn Archer/Hound. Remote-play M allowlists/button added; helper rebuilt. Restart server and helper to load the changed controls.

Validation: Release and Debug builds passed. Thirteen C++ test executables passed, including new tests/regular_enemies_test.cpp for vision, occlusion/corners, memory, every type's bounds/search rotation, return behavior, defense direction, Crab exposure/projectile effects, Ghost timing/death, Necromancer interruption/cycle/cap/owner death, all authored marker names, protected/stunned/bound soldiers, pause, and actual rock collision. Existing enemy tests were updated only for intentional cone/range/acquisition changes. Six remote-play server tests and native helper build passed. Visual gameplay/animation/balance review remains for the user; detailed character animation is deferred. Recommend synchronizing GAME_DESIGN.md with this milestone after user approval.

## Design synchronization and proposed next milestone (2026-11-19)

GAME_DESIGN.md now reflects all nine regular enemies, cone vision/range-limited memory, bounded stop/look patrols, directional defenses, permanent timed Timid Ghost escape, Crab stun, Necromancer binding/summons, prototype colors/debug spawn order, and recorded verification. This supersedes the prior note that the design file was awaiting synchronization. Bosses/rewards remain deferred. No gameplay source changed and no builds/tests were rerun for this documentation-only step. Proposed next gameplay work: replace the Enemies menu placeholder with an encountered-enemy encyclopedia; discovery rules and layout should be agreed before coding.

## In-game encountered-enemy menu (2026-11-19; latest)

Implemented the approved Enemies pause-menu tab. Left pane shows six scrolling rows with shared sprite colors and enemy names, plus selection count/scroll hint; right pane shows base HP, attack, effects/defense and weakness. Up/Down browses, Q/W switches tabs, Tab/Esc resumes. No Enter action on this read-only tab. Empty discovery history has an explanatory state. Boss Travel remains a placeholder.

Game stores each encountered EnemyType once, in discovery order, when successfully spawned from room markers, debug controls or Necromancer summoning. History and selection persist across rooms and enemy death; InitGameObject clears history/selection before recording the starting room's actual enemies. Failed debug placement records nothing. Discovery is per run, not saved across app restarts. No changes to rewards, boss progression, enemy AI or combat timing.

GetEnemyInfo is the shared identity/presentation source for Enemy::GetName, sprite color, initial HP and encyclopedia copy. Constructor uses the shared base HP; existing type values/colors remain unchanged. This avoids separate sprite/menu identity tables. Informational HP is a species baseline, not a living enemy's current HP. Hostile Ghost's unalerted one-hit weakness is explained separately.

Release/Debug builds passed. New tests/enemy_menu_test.cpp passed against production discovery/spawn/transition/summon/menu handlers, including duplicate prevention, persistence, reset, failed spawn, bounds, empty history, tab switching and pause. regular_enemies_test, skeleton_archer_test and aura_gameplay_test also passed. Native hidden-window rendering of all nine entries plus empty state was visually checked at 640x560; no clipping/overlap. Tests optionally render with --render; they substitute keyboard input only in the standalone harness. Gameplay source remains the normal native build. Recommend updating GAME_DESIGN.md's menu/roadmap sections to replace the Enemies placeholder with this completed milestone after user approval.

## Boss doors, paused entry and return travel (2026-11-20; latest)

Implemented the approved guardian_door and final_boss_door map markers without changing the existing exploration maps. User is adding markers. README.md now has the JSON field/placement/control guide. New map/boss_placeholder.json is an empty, labeled test destination with a normal entrance; actual bosses/rewards/completion remain deferred. It has no natural recruitment or Healing Shard spawn. Optional destination maps are supported, but these are still prototype boss rooms with no boss-combat lifecycle yet.

RoomCellData/ObjectMarker preserve optional required_letters, destination and label strings. Guardian default is unlocked; required_letters is a case-sensitive multiset of carried item letters, including filler/spell/aura letters (not consumables). Repeated letters require separate items. Final door always uses current inventory.cipher, ignoring a per-marker requirement override. No items/letters are consumed. Default destination is map/boss_placeholder.json, relative to Untitled working directory. Boss markers can replace wall/ground or overlay ground, including edge walls; Room::Load supplies ground and rejects duplicate boss cells or overlap with gaps/normal exits/entrance. Normal exits keep their old edge rules. New spawns and temporary spell placements exclude boss-door cells.

On leader contact, open a small popup inside PAUSE_MENU before further enemy/projectile processing. Show label, Locked/Ready, required/missing letters, Enter/Cancel. Arrows select, Enter confirms, Esc/Tab cancels; locked entry cannot be selected. All gameplay is frozen and attack resolution rejects damage while paused. Entry rechecks items and loads/validates the destination before replacing active data; load failure leaves the popup paused with an error. Cancellation turns the leader back along its approach, resets only movement readiness/queue, and suppresses repeat contact until leaving the tile; no fresh damage immunity/healing is granted. This handles edge-door cancellation safely.

Boss Travel now lists discovered doors (six scrolling rows), current lock status, requirements/missing letters, and Enter-to-return action. Discover on room load. Locked doors remain travelable; landing is near the door, not inside the boss room or on the door. Same-room travel is disabled to prevent repeatedly refreshing room-entry immunity. A new run clears discovery/room snapshots. Existing per-run enemy encyclopedia remains implemented; older GAME_DESIGN.md menu/roadmap placeholder claims are stale.

Each ordinary room load gets a unique visit ID; repeated templates are distinct rooms. Only discovered door rooms are snapshotted on departure: RoomTemplate/Room/Board, living Enemy values (identity, HP, AI phases and minion ownership), exact shard presence/position, natural-recruit timer and boss-room flag. Dead enemies stay dead; collected shards stay collected. Absent rooms are frozen. Snapshot updates on each later departure. Travel restores snapshots directly, without InitRoomObject/spawn rerolls. Inventory/cooldowns, healing supply, attached soldier identity/HP/shields/statuses persist; Snake::EnterAt safely places/reorients the attached squad and cancels unfinished attacks. As with existing room changes, detached soldiers, ground items, projectiles and temporary world spells clear. Stable ID counters prevent copied enemy identities from colliding with future spawns.

Landing chooses nearest safe ground with a safe next step, preferring a longer clear forward run for ties, excluding living enemies, all boss markers and any uncollected shard. Failed/no-space travel leaves active state intact. Boss entry also verifies that a safe return landing exists before committing, so the empty placeholder cannot strand a player. Regular transitions now load into temporary Room/Board before saving/replacing active state, so invalid authored maps cannot partially overwrite it.

Validation: Release/Debug builds and 13 C++ test executables passed: boss_door_test, enemy_menu_test, regular_enemies_test, skeleton_archer_test, aura_gameplay_test, spell_catalog_gameplay_test, continuous_projectile_test, bone_hound_test, hound_target_memory_test, grave_zombie_test, archer_roaming_test, fireball_gameplay_test, enemy_spell_effects_test. New boss tests cover real JSON parsing/defaults, multiset locks/final cipher/recheck/non-consumption, full paused simulation, movement contact/cancel, edge markers, missing destination, return-space rejection, snapshot HP/death/identity/shard retention, same-template distinct visits, snapshot vector growth, locked travel, no-space failures, invalid overlaps, selection bounds/tab persistence and new-run reset. Hidden native render checks visually inspected locked/ready/final popups, normal/scrolled-long-label travel lists and empty state at 640x560. Existing exploration JSON was not edited. Windows build and live user gameplay remain to be verified. Recommend syncing GAME_DESIGN.md's menus, doors, travel, room persistence and roadmap sections with the last two implementation milestones after user approval.

## Configurable exploration pools and boss-door appearance (2026-11-21; latest)

Implemented the approved separate normal/Guardian-door/Final-door/arena organization. Original testmap_*.json files moved to map/normal/ without terrain/object edits. The placeholder moved to map/boss_arenas/boss_placeholder.json and is tagged boss_arena:true. Default destinations, start path, current README examples and persistent test references were updated. Eight new quiet approach maps (four entrance orientations for Guardian, four Final) contain matching boss markers plus ordinary exits; Guardian requires R and Final uses current cipher. Arenas still contain no implemented boss fight/reward flow.

map/map_manifest.json now defines start_room, normal, guardian_doors, final_boss_doors and generation. Each pool retains room_left/right/up/down arrays by required entrance. Entries accept strings or {path,encounter_id}. Guardian samples share crypt_guardian_01 across all layouts: each encounter ID can appear once per run, regardless of which entrance/layout was used. Different encounters need different IDs. String-only Guardian entries fall back to path identity and cannot link distinct paths semantically; README explicitly recommends stable IDs. The sample set currently contains one Guardian encounter. Final-door generation stops after the first actual final-door discovery, regardless of selected layout.

Defaults: guardian_min_rooms=5, guardian_chance=.15, guardian_min_spacing=5, final_min_rooms=12, final_chance=.10. Start counts as visited room 1; earliest Guardian approach is room 6, earliest Final approach room 13. After a Guardian appears, visit five further exploration rooms before another Guardian roll. Approach rooms count; Boss Travel and arena entry do not change exploration counters, Guardian spacing or encounter history. All generation state resets on InitGameObject and otherwise persists through returning to saved rooms.

Selection uses one category roll, giving exact configured eligible-category weights (10% Final + 15% Guardian + 75% normal when all eligible), then uniformly selects a matching template. Missing/exhausted/ineligible special pools return their probability to normal. These are probabilities, without a forced-spawn deadline. Candidates filter seen Guardian IDs. After choosing, validate actual entrance, safe spawn ground and category marker count: normal has no boss markers; special rooms contain exactly one matching boss marker and none of the other kind. Arena-tagged templates and boss-door start rooms are rejected as exploration/start content. Catalogs explicitly list assets; directories are not scanned automatically.

Special load/malformed/geometry/category failures fall back through normal candidates, without spending encounter IDs or cooldowns. Each load attempt uses fresh temporary Room/Board/RoomTemplate to avoid stale entrance leakage. Failure of every fallback leaves active state and counters intact. Normal fallback does not bypass eligibility by accepting misplaced boss markers. Terminal logs actual committed room number/category/path, plus a warning when a special map cannot be used. Manifest loading is transactional and replaces old pools rather than appending on reload. Old root-level direction manifests remain accepted as normal-only catalogs. Settings validate finite nonnegative chances summing to <=1 and nonnegative integer counts within int range. At least one normal room is required.

Validation: Release/Debug builds passed. Fourteen C++ programs passed for this milestone: new room_generation_test plus boss_door_test, enemy_menu_test, regular_enemies_test, skeleton_archer_test, aura_gameplay_test, spell_catalog_gameplay_test, continuous_projectile_test, bone_hound_test, hound_target_memory_test, grave_zombie_test, archer_roaming_test, fireball_gameplay_test, enemy_spell_effects_test. The generation test checks exact category bands/proportions over 1000 deterministic rolls, thresholds/off-by-one, spacing, all entrance orientations, duplicate Guardian IDs/variants, Final once-per-run, Boss Travel/arena counter invariance, restart, sparse/legacy/reloaded catalogs, bad settings, wrong/missing/misclassified files, normal-pool gate bypass, arena exclusion, bad start maps, stale-entrance fallback and transactional complete failure. The door persistence test now uses a temporary zero-chance manifest to isolate its earlier fixture assumptions from newly enabled random approach rooms. No actual manifest defaults were changed by tests. No UI changed; native live gameplay and Windows build still need user verification. README.md:154 documents folder/manifest setup, rates, ID rules and immediate-test settings. Recommend syncing GAME_DESIGN.md's room-generation and recent menu/door milestone sections after user approval.
