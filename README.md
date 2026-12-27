For current implementation, controls, pending decisions, and switching-device instructions, read [HANDOFF.md](HANDOFF.md).

## macOS development

Open `main.code-workspace` in VS Code. Apple Command Line Tools and Homebrew raylib are required:

```sh
xcode-select --install  # only if Command Line Tools are missing
brew install raylib   # only if raylib is missing
```

From this directory:

```sh
make -j4
./RougeSnake
make -j4 BUILD_MODE=DEBUG PROJECT_NAME=RougeSnakeDebug
```

From the parent repository directory, use `make -C Untitled -j4` and run with
`cd Untitled && ./RougeSnake`. The working directory must contain `map/` and `sprite/`.

VS Code: install Microsoft's C/C++ extension (`ms-vscode.cpptools`), then select
**Launch RougeSnake (macOS)** and press F5. This builds the debug executable and
uses LLDB. The default build task produces the release executable.

macOS objects are isolated under `obj/OSX/DEBUG` and `obj/OSX/RELEASE`, so copied
Windows objects are not reused. Header dependencies rebuild automatically.
`make clean` removes only the selected configuration's objects and executable;
for debug cleanup use `make clean BUILD_MODE=DEBUG PROJECT_NAME=RougeSnakeDebug`.
Homebrew's installed raylib is dynamically linked; this is a local development
build, not a standalone distribution.

---

# Raylib-CPP Starter Template for VS Code

![Language](https://img.shields.io/badge/language-C%2B%2B-brightgreen)
![Raylib](https://img.shields.io/badge/raylib-6.0-00d4aa)
![Platform](https://img.shields.io/badge/platform-Windows%2010%20%7C%2011-blue)
![Editor](https://img.shields.io/badge/editor-VS%20Code-007ACC)

A minimal C++ project scaffold for Visual Studio Code on Windows — includes a bouncing ball demo and zero boilerplate friction.

<p align="center">
  <a href="https://youtu.be/acvgbKRaxDI">
    <img src="preview.jpg" alt="Preview of the bouncing ball demo — click to watch tutorial" width="800">
  </a>
</p>

<p align="center">
  <a href="https://youtu.be/acvgbKRaxDI">
    <img src="https://img.shields.io/badge/▶%20Watch%20the%20Video%20Tutorial-FF0000?style=for-the-badge&logo=youtube&logoColor=white" alt="Watch the Video Tutorial on YouTube">
  </a>
</p>

---

## Get started in 3 steps

**1.** Double-click `main.code-workspace` to open the project in VS Code.

**2.** In the Explorer panel, navigate to the `src/` folder and open `main.cpp`.

**3.** Press `F5` to compile and run.

---

## What's inside

| | Feature | Details |
|---|---|---|
| 📁 | **Clean folder structure** | All source code lives in `src/` for clear organisation |
| 🎱 | **Bouncing ball demo** | Ready-to-run example using raylib's core 2D drawing API |
| ⚙️ | **VS Code tasks** | Pre-configured build tasks — no manual setup required |
| ✅ | **Tested on Win 10/11** | Works with raylib 6.0 on both platforms out of the box |

---

## Quick look

```cpp
#include <raylib.h>
#include "ball.h"

int main()
{
    const Color darkGreen = {20, 160, 133, 255};

    constexpr int screenWidth = 800;
    constexpr int screenHeight = 600;

    Ball ball;

    InitWindow(screenWidth, screenHeight, "My first RAYLIB program!");
    SetTargetFPS(60);

    while (!WindowShouldClose())
    {
        ball.Update();

        BeginDrawing();
            ClearBackground(darkGreen);
            ball.Draw();
        EndDrawing();
    }

    CloseWindow();
}
```

---

## What's changed

The template now uses folders for better organisation. All source code lives in the `src/` folder.

---

## Resources

🎥 [Video Tutorial on YouTube](https://youtu.be/acvgbKRaxDI)
&nbsp;&nbsp;|&nbsp;&nbsp;
📺 [My YouTube Channel](https://www.youtube.com/channel/UC3ivOTE5EgpmF2DHLBmWIWg)

## Boss-door map markers (prototype)

Place these objects in a layer's `cells` array, in a map registered under the matching Guardian/Final pool described below. Normal and starting maps must not contain boss-door markers. Existing maps do not receive boss doors automatically.

```json
{"name":"guardian_door","x":10,"y":8,"required_letters":"R","label":"R Seal"}
```

```json
{"name":"final_boss_door","x":20,"y":8}
```

- `guardian_door` defaults to unlocked. Optional `required_letters` specifies carried letters; repeated letters require separate items. Letters are case-sensitive (the current catalog uses uppercase).
- `final_boss_door` always checks the current full cipher, currently STAR. Its `required_letters` field is ignored. Items are never consumed.
- Optional `label` changes the displayed name.
- Optional `destination` specifies a boss-room JSON path relative to the game's working directory (Untitled), e.g. `"destination":"map/boss_arenas/my_guardian_room.json"`. Destination maps need a normal edge `entrance` and safe ground immediately inside it.
- Without `destination`, both door types lead to `map/boss_arenas/boss_placeholder.json`. It is a clearly labeled empty room for testing; boss combat/rewards are not implemented. Use the Boss Travel menu to return. This placeholder does not spawn Healing Shards or natural recruits.
- A marker can replace a ground/wall tile (including an edge wall) or overlay ground in an object layer. It supplies walkable ground itself. Do not overlap gaps, normal `door` exits, `entrance`, or another boss door. Normal exits retain their existing edge-only rules; boss markers may be inside rooms.

Touch the marker with the leader to open a small paused popup. Arrows select Enter/Cancel, Enter confirms, Esc/Tab cancels. Locked entry is disabled. Cancel turns the leader back along its approach without healing or resetting hit protection. While the popup is open, enemies/projectiles/timers stop and the squad cannot be damaged.

The Boss Travel tab automatically records doors in visited rooms. Up/Down selects; Enter returns near the selected door, without entering its boss room. Locked destinations are still visitable. Same-room travel is disabled. HP, soldier identity, shields, statuses, items, cooldowns and collected consumables survive travel. Discovered doors and snapshots reset on a new run.

Door rooms are retained by unique visit ID: surviving enemies keep HP/AI state, defeated enemies stay dead, and a collected shard stays collected. Absent rooms are frozen. As with normal transitions, dropped items, detached soldiers, projectiles and temporary world spells are cleared. Travel requires a safe landing with a clear next step, avoiding enemies, door markers and uncollected shards; failed entry/load/travel leaves the current room intact. Entry also checks that a safe return landing exists.

Restart the native game after editing map files. Add boss markers to the matching door-room pool, not to ordinary exploration maps. See the generation setup below.


## Generate editable crypt rooms

From the game directory, run `python3 tools/generate_rooms.py --seed 2` to create eight
40 × 30 JSON rooms in `map/normal`. Seed 1 is already registered. Each seed varies
the dimensions or placement of features within four layout families, two exits,
and enemy positions. Every room has three zombies, one archer and one hound.

To include a batch in random exploration, run `python3 tools/generate_rooms.py --seed 2 --register`
and restart the game. Register before editing in Room Maker. Repeating a seed skips
identical rooms and stops if a file has been edited. To register an edited draft,
add its path manually under the matching entrance side in the manifest.

## Exploration room pools and appearance rates

`map/map_manifest.json` controls room selection. Folders organize the assets; adding a file to a folder does **not** automatically register it. List each file in its category and under its actual entrance side:

```text
map/normal/             Ordinary exploration rooms
map/guardian_doors/     Rooms containing one guardian_door
map/final_boss_doors/   Rooms containing one final_boss_door
map/boss_arenas/        Fight destinations, entered through confirmed boss doors
```

Existing normal maps were moved without changing their terrain/objects. The placeholder arena moved to `map/boss_arenas/boss_placeholder.json`; default door destinations and source/test references were updated. Sample quiet door-room layouts cover all four entrance sides. Their ordinary exits allow continued exploration without entering the boss arena. Guardian examples require R; Final examples require the full cipher. Boss combat/rewards remain deferred.

The manifest has `start_room`, `normal`, `guardian_doors`, `final_boss_doors`, and `generation`. Each pool uses `room_left`, `room_right`, `room_up`, `room_down` lists. These indicate the **entrance**, not the exit just used. Exiting right requires a left-entrance destination. A new map must have the matching normal edge entrance and safe ground just inside it. Normal rooms have no boss markers; special door-room templates must contain exactly one matching boss marker and none of the other kind. Mark arena JSON with top-level `"boss_arena": true` to prevent accidental selection as an exploration/start room. Arenas are not listed in exploration pools.

Guardian entries should include a stable `encounter_id`:

```json
{"path":"map/guardian_doors/left.json","encounter_id":"crypt_guardian_01"}
```

Use the same ID for every layout/entrance variant leading to the same Guardian. Once that encounter's door appears, all its variants are excluded for the rest of the run. For another Guardian, use a different ID. String-only entries are accepted, with the path used as their identity; they cannot deduplicate distinct paths for the same encounter. The sample pool currently contains one Guardian encounter with four layouts, so it can appear only once per run. Final door appearance is limited once per run across all Final templates.

Default settings:

```json
"generation": {
  "guardian_min_rooms": 5,
  "guardian_chance": 0.15,
  "guardian_min_spacing": 5,
  "final_min_rooms": 12,
  "final_chance": 0.10
}
```

The starting room counts as visited room 1. After five exploration rooms have been visited, the next exit can roll a Guardian room (earliest room 6). The Final door becomes eligible after twelve have been visited (earliest room 13). Door approach rooms count as exploration; boss arenas and Boss Travel do not advance the count. After a Guardian appears, at least five further exploration rooms must be visited before another Guardian roll is eligible. All counters/encounter limits reset on a new run and persist through Boss Travel.

One category roll per normal exit preserves the configured rates: when both categories are eligible and have matching unused maps, Final is 10%, Guardian is 15%, normal is 75%. These are probabilities, not guarantees or a pity timer. Ineligible, exhausted or unavailable categories contribute no chance; their probability returns to normal rooms. Chance values must be nonnegative and sum to at most 1; room thresholds/spacing must be nonnegative integers.

After choosing a category, select a compatible map randomly within it. Missing/malformed maps, wrong entrances or incorrect marker categories fall back to normal candidates. Failed special loads do not consume encounter IDs or Guardian spacing. If no valid normal fallback exists, the transition fails without changing active room state or counters. The terminal logs committed exploration room number, category and path. Old root-level side lists remain supported as a normal-only manifest; use the updated file paths after moving maps. Reloading a catalog replaces rather than appends its entries.

For an immediate Guardian test, temporarily set `guardian_min_rooms: 0`, `guardian_chance: 1`, and `final_chance: 0`. For an immediate Final test, set `guardian_chance: 0`, `final_min_rooms: 0`, and `final_chance: 1`. Restart the game after changing the manifest; restore the defaults for normal play.
