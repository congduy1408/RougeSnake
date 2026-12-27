"""Generate editable crypt rooms. Existing files are never overwritten."""
import argparse
import json
from pathlib import Path
from random import Random

ROOT = Path(__file__).resolve().parents[1]
WIDTH, HEIGHT = 40, 30
SIDES = ("left", "right", "up", "down")
DIRECTIONS = {"n": (0, -1), "s": (0, 1), "e": (1, 0), "w": (-1, 0)}
ENEMIES = {"grave_zombie": "#749153", "skeleton_archer": "#dad5be", "bone_hound": "#b77a52"}


def point(pos):
    return dict(x=pos[0], y=pos[1])


def generate(seed, side, style):
    rng = Random(f"{seed}/{side}/{style}")
    tiles = {(x, y): "ground" if 0 < x < WIDTH-1 and 0 < y < HEIGHT-1 else "wall"
             for y in range(HEIGHT) for x in range(WIDTH)}
    stairs = {}
    gates = {"left": (0, rng.randint(13, 16)), "right": (39, rng.randint(13, 16)),
             "up": (rng.randint(18, 21), 0), "down": (rng.randint(18, 21), 29)}
    entrance = gates[side]
    tiles[entrance] = "entrance"
    for pos in rng.sample([p for p in gates.values() if p != entrance], 2):
        tiles[pos] = "door"

    def block(x, y, w, h, kind):
        for row in range(y, y+h):
            for col in range(x, x+w):
                tiles[col, row] = kind
        if kind == "raised_ground":
            # Opposite two-wide stairs make terraces traversable from both ends.
            for col, step in ((x, -1), (x+w-1, 1)):
                for row in (y+h//2-1, y+h//2):
                    stairs[col, row] = (col+step, row)

    if style == "cloister":
        # Paired colonnades around an open central aisle.
        for x in (6, 14, 23, 31):
            for y in (5, 19):
                block(x, y, rng.randint(2, 3), rng.randint(4, 6), "wall")
        block(18, 12, 4, 6, "gap")
    elif style == "crossing":
        # Three routes across a broken channel.
        for x in (10, 26):
            for y in (4, 17):
                block(x, y, rng.randint(3, 5), 9, "gap")
        for y in (6, 20):
            block(18, y, 4, 4, "wall")
    elif style == "gallery":
        for y in (5, 18):
            block(rng.randint(9, 12), y, 17, 7, "raised_ground")
        for x in (4, 32):
            block(x, 11, 4, 2, "wall")
            block(x, 17, 4, 2, "wall")
    else:
        # Offset burial vaults break up long firing lanes.
        for x, y in ((6, 5), (25, 18)):
            block(x, y, 9, 7, "raised_ground")
        for x, y in ((25, 5), (6, 18)):
            block(x, y, 9, 3, "wall")
            block(x + rng.choice((0, 6)), y+3, 3, 4, "wall")
        block(18, 13, 4, 4, "gap")

    # Validate every walkable tile, including every exit, from the spawn cell.
    spawn = tuple(max(1, min(n-2, p)) for p, n in zip(entrance, (WIDTH, HEIGHT)))
    floors = {p for p in tiles if tiles[p] in ("ground", "raised_ground", "door")}
    seen = {spawn}
    todo = [spawn]
    while todo:
        x, y = p = todo.pop()
        for dx, dy in DIRECTIONS.values():
            q = (x+dx, y+dy)
            if q not in floors or q in seen:
                continue
            if (tiles[p] == "raised_ground") != (tiles[q] == "raised_ground"):
                if stairs.get(p) != q and stairs.get(q) != p:
                    continue
            seen.add(q)
            todo.append(q)
    if seen != floors or tiles[spawn] != "ground":
        raise ValueError(f"Disconnected {side} {style}")

    markers = []
    avoid = [p for p in gates.values()] + list(stairs) + list(stairs.values())
    for kind in (*ENEMIES, "grave_zombie", "grave_zombie"):
        choices = [(x, y) for (x, y), tile in tiles.items()
                   if tile == "ground" and 3 <= x <= 36 and 3 <= y <= 26
                   and (x-spawn[0])**2 + (y-spawn[1])**2 >= 100
                   and all(max(abs(x-u), abs(y-v)) >= 3 for u, v in avoid)]
        pos = rng.choice(choices)
        markers.append(dict(name=kind, **point(pos)))
        avoid.append(pos)

    cells = []
    for (x, y), kind in tiles.items():
        cell = dict(name=kind, x=x, y=y)
        if kind == "raised_ground":
            cell["elevation"] = 1
            edges = "".join(k for k, (dx, dy) in DIRECTIONS.items()
                            if tiles[x+dx, y+dy] != kind)
            if (x, y) in stairs:
                cell["sprite"] = "terrace_stair_" + edges
            elif edges:
                cell["sprite"] = ("terrace_corner_" if len(edges) == 2 else "terrace_edge_") + edges
            else:
                cell["sprite"] = "terrace_center"
        cells.append(cell)
    colors = {"ground": "#ae8a5e", "wall": "#555555", "gap": "#151515",
              "raised_ground": "#d3ad72", **ENEMIES}
    return dict(version=2, name=f"{style}_{side}_{seed}", size=dict(width=WIDTH, height=HEIGHT),
                settings=dict(bgColor="#ffffff", gridColor="#000000", showGrid=True),
                tiles=[dict(name=k, color=v, ratio=100) for k, v in colors.items()],
                layers=[dict(name="Terrain", index=0, visible=True, cells=cells),
                        dict(name="Enemies", index=1, visible=True, cells=markers)],
                stairs=[dict(lower=point(lo), upper=point(hi)) for hi, lo in stairs.items()])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--seed", type=int, required=True)
    parser.add_argument("--register", action="store_true", help="Add new files to normal room pools")
    args = parser.parse_args()
    manifest = ROOT / "map/map_manifest.json"
    catalog = json.loads(manifest.read_text())
    styles = ["cloister", "crossing", "gallery", "vault"]
    Random(args.seed).shuffle(styles)
    pending = {}
    for i, side in enumerate(SIDES):
        for style in (styles[i], styles[(i+1) % 4]):
            room = generate(args.seed, side, style)
            path = ROOT / "map/normal" / (room["name"] + ".json")
            if path.exists() and json.loads(path.read_text()) != room:
                parser.error(f"Preserving edited room {path.name}. Choose another seed.")
            pending[path] = room
            pool = catalog["normal"]["room_" + side]
            name = path.relative_to(ROOT).as_posix()
            if name not in pool:
                pool.append(name)
    for path, room in pending.items():
        if not path.exists():
            path.write_text(json.dumps(room, separators=(",", ":")) + "\n")
        print(path.name)
    if args.register:
        manifest.write_text(json.dumps(catalog, indent=2) + "\n")


if __name__ == "__main__":
    main()
