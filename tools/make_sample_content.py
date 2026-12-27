#!/usr/bin/env python3
"""Generates Stage 5 sample content: a placeholder tileset and two Tiled maps.

Run from the project root:  python3 tools/make_sample_content.py
Standard library only.
"""
import json
import os
import struct
import zlib

TILE = 32
DIRT, GRASS = 1, 2  # tile gids (tileset firstgid = 1)

TILESET_DIR = "assets/tilesets"
LEVEL_DIR = "assets/levels/bamboo_forest"


def write_png(path, w, h, rows):
    """rows: h lists of w (r, g, b, a) tuples."""
    raw = b"".join(b"\x00" + bytes(c for px in row for c in px) for row in rows)

    def chunk(tag, data):
        body = struct.pack(">I", len(data)) + tag + data
        return body + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    png = (b"\x89PNG\r\n\x1a\n"
           + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
           + chunk(b"IDAT", zlib.compress(raw))
           + chunk(b"IEND", b""))
    with open(path, "wb") as f:
        f.write(png)


def write_tileset():
    os.makedirs(TILESET_DIR, exist_ok=True)
    # Slate stone: much darker than the bamboo backgrounds, with a pale lip marking every
    # surface you can stand on (it also reads against the dark stalks).
    stone, seam, lip = (72, 74, 86, 255), (50, 52, 62, 255), (184, 188, 196, 255)
    shade = (112, 116, 128, 255)

    def tile(kind):
        rows = []
        for y in range(TILE):
            row = []
            for x in range(TILE):
                c = stone
                if x == TILE - 1 or y == TILE - 1:
                    c = seam  # faint grid line so individual tiles are visible
                if kind == GRASS and y < 6:
                    c = lip if y < 4 else shade
                row.append(c)
            rows.append(row)
        return rows

    dirt_rows, grass_rows = tile(DIRT), tile(GRASS)
    rows = [dirt_rows[y] + grass_rows[y] for y in range(TILE)]
    write_png(f"{TILESET_DIR}/placeholder_tiles.png", TILE * 2, TILE, rows)

    tsj = {
        "columns": 2, "image": "placeholder_tiles.png",
        "imageheight": TILE, "imagewidth": TILE * 2,
        "margin": 0, "spacing": 0, "name": "placeholder",
        "tilecount": 2, "tilewidth": TILE, "tileheight": TILE,
        "type": "tileset", "version": "1.10", "tiledversion": "1.10.2",
    }
    with open(f"{TILESET_DIR}/placeholder.tsj", "w") as f:
        json.dump(tsj, f, indent=1)


class Grid:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.cells = [[0] * w for _ in range(h)]
        for r in range(h):  # enclosed room: left/right walls and ceiling
            self.cells[r][0] = self.cells[r][w - 1] = 1
        self.cells[0] = [1] * w

    def fill(self, row, c0, c1):
        for c in range(c0, c1 + 1):
            self.cells[row][c] = 1

    def solid(self, c, r):
        return 0 <= c < self.w and 0 <= r < self.h and self.cells[r][c] == 1

    def gids(self):
        out = []
        for r in range(self.h):
            for c in range(self.w):
                if not self.solid(c, r):
                    out.append(0)
                else:  # grass on any tile with open air above it
                    out.append(DIRT if self.solid(c, r - 1) else GRASS)
        return out


def prop_list(props):
    def kind(v):
        if isinstance(v, bool):
            return "bool"
        if isinstance(v, int):
            return "int"
        if isinstance(v, float):
            return "float"
        return "string"
    return [{"name": k, "type": kind(v), "value": v} for k, v in props.items()]


def point_obj(oid, name, cls, x, y, props=None):
    obj = {"id": oid, "name": name, "class": cls, "point": True, "x": x, "y": y,
           "width": 0, "height": 0, "rotation": 0, "visible": True}
    if props:
        obj["properties"] = prop_list(props)
    return obj


# A coin over a gap or spikes floats this far above the ledge you jump from, on the jump's arc.
COIN_ARC_HEIGHT = 112


def raise_coins(grid, objects):
    def surface(col, y):
        """Top of the first solid tile at or below height y in this column, or None (a pit)."""
        for row in range(max(0, int(y // TILE)), grid.h):
            if grid.cells[row][col]:
                return row * TILE
        return None

    hazards = [o for o in objects if o.get("class") == "Hazard"]
    for coin in (o for o in objects if o.get("class") == "Coin"):
        col = int(coin["x"] // TILE)
        over_hazard = any(h["x"] - TILE <= coin["x"] <= h["x"] + h["width"] + TILE
                          and 0 <= h["y"] - coin["y"] <= 4 * TILE for h in hazards)
        if surface(col, coin["y"]) is not None and not over_hazard:
            continue
        # The takeoff: the nearest ground to the left that is not itself spiked.
        for c in range(col, -1, -1):
            x = c * TILE + 16
            top = surface(c, coin["y"])
            if top is not None and not any(h["x"] <= x <= h["x"] + h["width"] for h in hazards):
                coin["y"] = min(coin["y"], top - COIN_ARC_HEIGHT)
                break


def write_map(path, grid, spawn_feet, exit_rect, extra_objects=(), exit_props=None):
    objects = [
        {"id": 1, "name": "spawn", "class": "PlayerSpawn", "point": True,
         "x": spawn_feet[0], "y": spawn_feet[1], "width": 0, "height": 0,
         "rotation": 0, "visible": True},
        {"id": 2, "name": "exit", "class": "LevelExit",
         "x": exit_rect[0], "y": exit_rect[1],
         "width": exit_rect[2], "height": exit_rect[3],
         "rotation": 0, "visible": True,
         **({"properties": prop_list(exit_props)} if exit_props else {})},
    ] + list(extra_objects)
    raise_coins(grid, objects)
    data = {
        "compressionlevel": -1, "infinite": False,
        "width": grid.w, "height": grid.h,
        "tilewidth": TILE, "tileheight": TILE,
        "orientation": "orthogonal", "renderorder": "right-down",
        "type": "map", "version": "1.10", "tiledversion": "1.10.2",
        "nextlayerid": 3, "nextobjectid": len(objects) + 1,
        "tilesets": [{"firstgid": 1, "source": "../../tilesets/placeholder.tsj"}],
        "layers": [
            {"id": 1, "name": "Ground", "type": "tilelayer", "x": 0, "y": 0,
             "width": grid.w, "height": grid.h, "opacity": 1, "visible": True,
             "properties": [{"name": "solid", "type": "bool", "value": True}],
             "data": grid.gids()},
            {"id": 2, "name": "Objects", "type": "objectgroup", "draworder": "topdown",
             "opacity": 1, "visible": True, "x": 0, "y": 0, "objects": objects},
        ],
    }
    with open(path, "w") as f:
        json.dump(data, f, indent=1)

def rect_obj(oid, name, cls, x, y, w, h, props=None):
    obj = {"id": oid, "name": name, "class": cls, "x": x, "y": y,
           "width": w, "height": h, "rotation": 0, "visible": True}
    if props:
        obj["properties"] = prop_list(props)
    return obj


def level_01():
    """Movement lab: walk, jump, variable jump, sprint-jump, coins, checkpoints. No enemies."""
    g = Grid(60, 22)
    for r in (20, 21):                  # floor, with two pits
        g.fill(r, 0, 19)                # pit A (cols 20-21): 2 tiles, a plain jump clears it
        g.fill(r, 22, 45)               # pit B (cols 46-49): 4 tiles, needs a sprint jump
        g.fill(r, 50, 59)
    g.fill(19, 13, 13)                  # a 2-tile-high block: jump over it
    g.fill(18, 13, 13)
    g.fill(18, 26, 28)                  # stepping stones, 2 tiles apart in height:
    g.fill(16, 31, 33)                  # hold jump for the tall hops (optional, coins on top)
    g.fill(14, 36, 38)

    def hint(oid, name, col, cols, text):
        return rect_obj(oid, name, "Hint", col * TILE, 16 * TILE, cols * TILE, 5 * TILE, {"text": text})

    extra = [
        hint(3, "hint_move", 1, 8, "Move with {moveLeft} and {moveRight}"),
        hint(4, "hint_jump", 9, 4, "Press {jump} to jump over the block\nHold it longer to jump higher"),
        hint(5, "hint_gap", 16, 4, "Gaps hurt: jump across!\nYou restart at the last checkpoint"),
        hint(6, "hint_stones", 24, 6, "Hold {jump} for tall jumps\nCollect the coins up the stones"),
        hint(7, "hint_sprint", 40, 5, "Hold {sprint} while running to go faster\nSprint, then {jump} to cross wide gaps"),
        point_obj(8, "checkpoint_a", "Checkpoint", 17 * TILE + 16, 20 * TILE),
        point_obj(9, "checkpoint_b", "Checkpoint", 43 * TILE + 16, 20 * TILE),
        point_obj(10, "coin_a", "Coin", 5 * TILE + 16, 20 * TILE - 24),
        point_obj(11, "coin_b", "Coin", 7 * TILE + 16, 20 * TILE - 24),
        point_obj(12, "coin_c", "Coin", 13 * TILE + 16, 17 * TILE),      # over the block
        point_obj(13, "coin_d", "Coin", 20 * TILE + 32, 18 * TILE),      # over pit A
        point_obj(14, "coin_e", "Coin", 27 * TILE + 16, 18 * TILE - 24),
        point_obj(15, "coin_f", "Coin", 32 * TILE + 16, 16 * TILE - 24),
        point_obj(16, "coin_g", "Coin", 37 * TILE + 16, 14 * TILE - 24),
        point_obj(17, "coin_h", "Coin", 47 * TILE + 16, 18 * TILE - 8),  # over pit B
        point_obj(18, "coin_i", "Coin", 48 * TILE + 16, 18 * TILE - 8),
        point_obj(19, "coin_j", "Coin", 53 * TILE + 16, 20 * TILE - 24),
    ]
    write_map(f"{LEVEL_DIR}/level_01.tmj", g,
              spawn_feet=(3 * TILE + 16, 20 * TILE),
              exit_rect=(56 * TILE, 17 * TILE, 2 * TILE, 3 * TILE),
              extra_objects=extra)


def _old_level_02_boomerang_and_gate():
    """Not written any more: the previous level 2 (boomerang, switch and gate, double jump
    ledge). Kept as raw material for the boomerang and jump-boots levels."""
    g = Grid(36, 16)
    g.fill(12, 5, 9)
    g.fill(8, 12, 14)    # a high ledge, reachable only with the double jump
    for r in (14, 15):   # floor with a 3-tile pit (cols 14-16)
        g.fill(r, 0, 13)
        g.fill(r, 17, 35)
    extra = [
        point_obj(3, "boomerang", "AbilityPickup", 4 * TILE + 16, 14 * TILE, {"ability": "boomerang"}),
        point_obj(4, "dummy_a", "TrainingDummy", 11 * TILE + 16, 14 * TILE),
        point_obj(5, "beetle_a", "Enemy", 7 * TILE + 16, 14 * TILE, {"enemy": "moss_beetle"}),
        point_obj(6, "checkpoint_a", "Checkpoint", 18 * TILE + 16, 14 * TILE),
        point_obj(7, "boar_a", "Enemy", 21 * TILE + 16, 14 * TILE, {"enemy": "bristle_boar"}),
        point_obj(11, "coin_a", "Coin", 7 * TILE + 16, 12 * TILE - 24),
        point_obj(12, "coin_b", "Coin", 15 * TILE + 16, 12 * TILE),       # above the pit
        point_obj(13, "coin_c", "Coin", 25 * TILE + 16, 14 * TILE - 56),  # above the spikes
        point_obj(14, "doublejump", "AbilityPickup", 8 * TILE + 16, 12 * TILE, {"ability": "doubleJump"}),
        point_obj(15, "heart_a", "HeartContainer", 13 * TILE + 16, 8 * TILE - 20),
        # Spikes sit between you and the lever, so you throw across them.
        rect_obj(8, "spikes", "Hazard", 24 * TILE, 14 * TILE - 16, 3 * TILE, 16, {"damage": 1}),
        rect_obj(9, "lever", "Switch", 28 * TILE + 6, 14 * TILE - 44, 20, 44, {"target": "gate_a"}),
        # A full-height gate in front of the exit (rows 1-13).
        rect_obj(10, "gate", "Gate", 31 * TILE, 1 * TILE, TILE, 13 * TILE, {"id": "gate_a"}),
    ]
    write_map(f"{LEVEL_DIR}/level_02.tmj", g,
              spawn_feet=(2 * TILE + 16, 14 * TILE),
              exit_rect=(33 * TILE, 11 * TILE, 2 * TILE, 3 * TILE),
              extra_objects=extra)
    
def level_02():
    """Sword lab: pick up the sword, practise on dummies, jump a 2-tile pit, defeat the guard."""
    g = Grid(64, 22)
    for r in (20, 21):                  # floor with one 2-tile pit (cols 31-32)
        g.fill(r, 0, 30)
        g.fill(r, 33, 63)

    def hint(oid, name, col, cols, text):
        return rect_obj(oid, name, "Hint", col * TILE, 16 * TILE, cols * TILE, 5 * TILE, {"text": text})

    extra = [
        point_obj(3, "sword", "AbilityPickup", 8 * TILE + 16, 20 * TILE, {"ability": "sword"}),
        hint(4, "hint_sword", 4, 7, "A sword! Walk into it to pick it up"),
        point_obj(5, "dummy_a", "TrainingDummy", 15 * TILE + 16, 20 * TILE),
        point_obj(6, "dummy_b", "TrainingDummy", 19 * TILE + 16, 20 * TILE),
        point_obj(7, "dummy_c", "TrainingDummy", 23 * TILE + 16, 20 * TILE),
        hint(8, "hint_swing", 12, 8, "Swing: {attackLeft} {attackRight} {attackUp} {attackDown}. Tap again to chain 3 hits\nPress two together to strike diagonally"),
        hint(9, "hint_dummies", 20, 8, "Practise on the dummies: they cannot hurt you"),
        point_obj(10, "checkpoint_a", "Checkpoint", 28 * TILE + 16, 20 * TILE),
        hint(11, "hint_pit", 27, 4, "Jump across the gap with {jump}"),
        point_obj(12, "beetle_guard", "Enemy", 42 * TILE + 16, 20 * TILE, {"enemy": "moss_beetle"}),
        hint(13, "hint_guard", 36, 12, "A moss beetle guards the exit!\nDefeat it with your sword to open the door"),
        point_obj(14, "coin_a", "Coin", 16 * TILE + 16, 20 * TILE - 24),
        point_obj(15, "coin_b", "Coin", 21 * TILE + 16, 20 * TILE - 24),
        point_obj(16, "coin_c", "Coin", 25 * TILE + 16, 20 * TILE - 24),
        point_obj(17, "coin_d", "Coin", 32 * TILE, 18 * TILE),            # over the pit
        point_obj(18, "coin_e", "Coin", 48 * TILE + 16, 20 * TILE - 24),
        point_obj(19, "coin_f", "Coin", 52 * TILE + 16, 20 * TILE - 24),
    ]
    write_map(f"{LEVEL_DIR}/level_02.tmj", g,
              spawn_feet=(2 * TILE + 16, 20 * TILE),
              exit_rect=(60 * TILE, 17 * TILE, 2 * TILE, 3 * TILE),
              extra_objects=extra, exit_props={"needsEnemiesDefeated": True})


def _old_level_03_gauntlet():
    """Not written any more: the previous level 3 (archer, bridge, armored beetle, breakable
    wall, collapsing platforms, bat, lift, secret room). Raw material for level 5."""
    g = Grid(64, 22)
    for r in (20, 21):                  # floor with two pits (cols 11-17 and cols 41-49)
        g.fill(r, 0, 10)
        g.fill(r, 18, 40)
        g.fill(r, 50, 63)
    for r in range(1, 16):              # barrier above the breakable wall at col 30
        g.fill(r, 30, 30)
    for r in range(12, 20):             # the tall block on the right (cols 58-62)
        g.fill(r, 58, 62)
    for r in range(15, 18):             # carve the hidden tunnel inside it (cols 58-61, rows 15-17)
        for c in range(58, 62):
            g.cells[r][c] = 0
    extra = [
        point_obj(3, "archer_a", "Enemy", 10 * TILE + 16, 20 * TILE, {"enemy": "thorn_archer"}),
        rect_obj(4, "bridge", "MovingPlatform", 11 * TILE, 20 * TILE, 3 * TILE, 16,
                 {"dx": 128.0, "dy": 0.0, "speed": 55.0, "wait": 0.6}),
        point_obj(5, "iron_a", "Enemy", 24 * TILE + 16, 20 * TILE, {"enemy": "iron_beetle"}),
        rect_obj(6, "wall", "Breakable", 30 * TILE, 16 * TILE, TILE, 4 * TILE, {"hits": 3}),
        point_obj(7, "checkpoint_a", "Checkpoint", 36 * TILE + 16, 20 * TILE),
        rect_obj(8, "crumble_a", "CollapsingPlatform", 42 * TILE, 20 * TILE, 2 * TILE, 16,
                 {"delay": 0.5, "respawn": 3.0}),
        rect_obj(9, "crumble_b", "CollapsingPlatform", 45 * TILE, 20 * TILE, 2 * TILE, 16,
                 {"delay": 0.5, "respawn": 3.0}),
        rect_obj(10, "crumble_c", "CollapsingPlatform", 48 * TILE, 20 * TILE, 2 * TILE, 16,
                 {"delay": 0.5, "respawn": 3.0}),
        point_obj(11, "bat_a", "Enemy", 53 * TILE, 16 * TILE, {"enemy": "paper_bat"}),
        # Rises from the floor to the top of the block, where the exit is.
        rect_obj(12, "lift", "MovingPlatform", 54 * TILE, 20 * TILE, 3 * TILE, 16,
                 {"dx": 0.0, "dy": -256.0, "speed": 50.0, "wait": 1.0}),
        rect_obj(13, "secret", "SecretArea", 58 * TILE, 15 * TILE, 4 * TILE, 3 * TILE),
        point_obj(14, "coin_a", "Coin", 14 * TILE + 16, 18 * TILE),
        point_obj(15, "coin_b", "Coin", 43 * TILE, 20 * TILE - 56),
        point_obj(16, "coin_s1", "Coin", 59 * TILE + 16, 18 * TILE - 20),
        point_obj(17, "coin_s2", "Coin", 60 * TILE + 16, 18 * TILE - 20),
        point_obj(18, "coin_s3", "Coin", 61 * TILE + 16, 18 * TILE - 20),
        point_obj(19, "relic_scroll", "Relic", 58 * TILE + 16, 18 * TILE - 24, {"id": "bamboo_scroll"}),
    ]
    write_map(f"{LEVEL_DIR}/level_03.tmj", g,
              spawn_feet=(2 * TILE + 16, 20 * TILE),
              exit_rect=(60 * TILE, 9 * TILE, 2 * TILE, 3 * TILE),
              extra_objects=extra)


def level_03():
    """Boomerang lab: pick it up, practise on a dummy, fight a bat, then hit a lever across
    some spikes to open the gate in front of the exit."""
    g = Grid(64, 22)
    for r in (20, 21):
        g.fill(r, 0, 63)

    def hint(oid, name, col, cols, text):
        return rect_obj(oid, name, "Hint", col * TILE, 16 * TILE, cols * TILE, 5 * TILE, {"text": text})

    extra = [
        point_obj(3, "boomerang", "AbilityPickup", 7 * TILE + 16, 20 * TILE, {"ability": "boomerang"}),
        hint(4, "hint_pickup", 3, 8, "A boomerang! Walk into it to pick it up"),
        hint(5, "hint_throw", 10, 10, "Throw: {attackLeft} {attackRight} {attackUp} {attackDown}. Two together go diagonally\nIt flies straight back. Catch it to throw again"),
        point_obj(6, "dummy_a", "TrainingDummy", 17 * TILE + 16, 20 * TILE),
        point_obj(7, "checkpoint_a", "Checkpoint", 21 * TILE + 16, 20 * TILE),
        point_obj(8, "bat", "Enemy", 29 * TILE + 16, 20 * TILE - 96, {"enemy": "paper_bat"}),
        hint(9, "hint_bat", 23, 10, "A paper bat! Hit it from afar with the boomerang\n{weaponMelee} holds the sword, {weaponRanged} holds the boomerang"),
        point_obj(10, "checkpoint_b", "Checkpoint", 37 * TILE + 16, 20 * TILE),
        rect_obj(11, "spikes", "Hazard", 41 * TILE, 20 * TILE - 16, 2 * TILE, 16, {"damage": 1}),
        rect_obj(12, "lever", "Switch", 44 * TILE + 6, 20 * TILE - 44, 20, 44, {"target": "gate_a"}),
        hint(13, "hint_lever", 34, 7, "Spikes and a gate block the way\nHold the boomerang ({weaponRanged}) and throw it at the lever"),
        rect_obj(14, "gate", "Gate", 49 * TILE, 0, TILE, 20 * TILE, {"id": "gate_a"}),
        point_obj(15, "coin_a", "Coin", 12 * TILE + 16, 20 * TILE - 24),
        point_obj(16, "coin_b", "Coin", 25 * TILE + 16, 20 * TILE - 24),
        point_obj(17, "coin_c", "Coin", 42 * TILE, 20 * TILE - 64),   # above the spikes
        point_obj(18, "coin_d", "Coin", 52 * TILE + 16, 20 * TILE - 24),
    ]
    write_map(f"{LEVEL_DIR}/level_03.tmj", g,
              spawn_feet=(2 * TILE + 16, 20 * TILE),
              exit_rect=(56 * TILE, 17 * TILE, 2 * TILE, 3 * TILE),
              extra_objects=extra)


def _old_level_04_movement_lab():
    """Not written any more: the previous level 4 (crouch tunnel, wall-jump shaft, pogo pit).
    Raw material for later levels."""
    g = Grid(60, 28)
    for r in range(24, 28):                 # floor
        g.fill(r, 0, 59)
    for r in range(24, 27):                 # pit (cols 38-46); only the bottom row stays
        for c in range(38, 47):
            g.cells[r][c] = 0
    for r in range(10, 23):                 # a mass of rock (cols 8-13) with a 1-tile tunnel at its foot
        g.fill(r, 8, 13)
    for r in range(10, 24):                 # wall-jump shaft between two walls (cols 24 and 28)
        g.fill(r, 24, 24)
        g.fill(r, 28, 28)
    for r in (22, 23):                      # doorway at the foot of the left wall, so you can walk in
        g.cells[r][24] = 0
    g.fill(10, 29, 33)                      # ledge at the top of the shaft
    extra = [
        point_obj(3, "checkpoint_a", "Checkpoint", 19 * TILE + 16, 24 * TILE),
        point_obj(4, "checkpoint_b", "Checkpoint", 35 * TILE + 16, 24 * TILE),
        # Spikes hang 8px from the tunnel ceiling: only a crouching panda fits under them.
        rect_obj(5, "ceiling_spikes", "Hazard", 8 * TILE, 23 * TILE, 6 * TILE, 8, {"damage": 1}),
        rect_obj(6, "pit_spikes", "Hazard", 38 * TILE, 27 * TILE - 16, 9 * TILE, 16, {"damage": 1}),
        # Floating "posts": down-strike them to bounce across the pit.
        point_obj(7, "post_a", "TrainingDummy", 40 * TILE + 16, 22 * TILE),
        point_obj(8, "post_b", "TrainingDummy", 44 * TILE + 16, 21 * TILE + 16),
        point_obj(9, "coin_a", "Coin", 10 * TILE + 16, 24 * TILE - 16),
        point_obj(10, "coin_b", "Coin", 31 * TILE + 16, 10 * TILE - 24),
        point_obj(11, "coin_c", "Coin", 42 * TILE, 22 * TILE),
        point_obj(12, "relic_charm", "Relic", 32 * TILE + 16, 10 * TILE - 24, {"id": "jade_charm"}),
    ]
    write_map(f"{LEVEL_DIR}/level_04.tmj", g,
              spawn_feet=(3 * TILE + 16, 24 * TILE),
              exit_rect=(56 * TILE, 21 * TILE, 2 * TILE, 3 * TILE),
              extra_objects=extra)


def level_04():
    """Jump Boots lab: double-jump practice ledge, a wall-jump shaft, then a shaft whose walls
    start too high to grab without a double jump."""
    g = Grid(84, 28)
    for r in (26, 27):                  # solid floor, no pits: failure here only costs time
        g.fill(r, 0, 83)
    g.fill(22, 15, 18)                  # practice ledge, 4 tiles above the floor
    g.fill(18, 19, 21)                  # secret ledge, 4 tiles above the practice ledge
    for r in range(1, 26):              # shaft 1's left wall reaches the ceiling: no way over it
        g.fill(r, 29, 29)
    for r in range(19, 26):             # ...and its right wall, 3 tiles away
        g.fill(r, 33, 33)
    for r in (24, 25):                  # doorway at the foot of the left wall
        g.cells[r][29] = 0
    g.fill(19, 33, 40)                  # ledge at the top of shaft 1 (7 tiles up)
    for r in range(1, 22):              # shaft 2: left wall hangs from the ceiling...
        g.fill(r, 46, 46)
    for r in range(17, 22):             # ...right wall starts 4 tiles above the floor: a single jump
        g.fill(r, 50, 50)               # cannot get alongside it, a double jump can
    g.fill(17, 50, 54)                  # ledge on top of the right wall
    g.fill(17, 69, 80)                  # exit ledge, across the crumbling platforms

    def hint(oid, name, col, cols, text):
        return rect_obj(oid, name, "Hint", col * TILE, 21 * TILE, cols * TILE, 5 * TILE, {"text": text})

    extra = [
        point_obj(3, "boots", "AbilityPickup", 7 * TILE + 16, 26 * TILE, {"ability": "doubleJump"}),
        hint(4, "hint_pickup", 3, 8, "Jump Boots! Walk into them to pick them up"),
        hint(5, "hint_double", 11, 9, "Press {jump} again in mid-air to double jump\nReach the ledge above you"),
        point_obj(6, "coin_a", "Coin", 10 * TILE + 16, 26 * TILE - 24),
        point_obj(7, "coin_b", "Coin", 16 * TILE, 22 * TILE - 24),
        point_obj(8, "coin_c", "Coin", 18 * TILE, 22 * TILE - 24),
        point_obj(9, "relic_seal", "Relic", 20 * TILE + 16, 18 * TILE - 24, {"id": "master_seal"}),
        point_obj(10, "checkpoint_a", "Checkpoint", 26 * TILE + 16, 26 * TILE),
        hint(11, "hint_wall", 25, 9, "Push toward a wall to slide down it\nPress {jump} to kick off, then switch walls to climb"),
        point_obj(12, "coin_d", "Coin", 31 * TILE + 16, 24 * TILE),
        point_obj(13, "coin_e", "Coin", 36 * TILE + 16, 19 * TILE - 24),
        point_obj(14, "checkpoint_b", "Checkpoint", 43 * TILE + 16, 26 * TILE),
        hint(15, "hint_combo", 38, 9, "These walls start too high to reach\nDouble jump to grab one, then wall-jump upward"),
        point_obj(16, "coin_f", "Coin", 48 * TILE + 16, 17 * TILE),
        point_obj(17, "coin_g", "Coin", 54 * TILE + 16, 17 * TILE - 24),
        rect_obj(18, "crumble_a", "CollapsingPlatform", 57 * TILE, 17 * TILE, 2 * TILE, 16,
                 {"delay": 0.5, "respawn": 3.0}),
        rect_obj(19, "crumble_b", "CollapsingPlatform", 61 * TILE, 17 * TILE, 2 * TILE, 16,
                 {"delay": 0.5, "respawn": 3.0}),
        rect_obj(20, "crumble_c", "CollapsingPlatform", 65 * TILE, 17 * TILE, 2 * TILE, 16,
                 {"delay": 0.5, "respawn": 3.0}),
        point_obj(21, "coin_h", "Coin", 60 * TILE, 17 * TILE - 72),
        point_obj(22, "coin_i", "Coin", 64 * TILE, 17 * TILE - 72),
    ]
    write_map(f"{LEVEL_DIR}/level_04.tmj", g,
              spawn_feet=(2 * TILE + 16, 26 * TILE),
              exit_rect=(76 * TILE, 14 * TILE, 2 * TILE, 3 * TILE),
              extra_objects=extra)


def level_05():
    """Final challenge: every Island 1 skill, then the Frog Boss. Floor is row 20."""
    g = Grid(200, 22)

    def box(c0, c1, r0, r1):
        for r in range(r0, r1 + 1):
            g.fill(r, c0, c1)

    # 1. Opening run: a sprint gap, a ledge that needs the double jump, a longer gap.
    box(0, 9, 20, 21)                   # pit cols 10-15
    box(16, 27, 20, 21)                 # pit cols 28-35
    box(24, 27, 16, 19)                 # ledge, 4 tiles up
    box(36, 47, 20, 21)
    # 2. Bamboo shaft: a hanging wall and a plateau 9 tiles up.
    box(44, 44, 1, 15)
    box(48, 100, 11, 21)
    # 3. Switch gate on the plateau. Levers stay low enough to be on screen (the camera does not
    # look up) and overhang their ledge's left edge, so a throw from below-left is not blocked.
    box(70, 71, 7, 7)
    # 4. Mixed combat: islands over pits.
    # Only 3 tiles below the plateau, so the next checkpoint is on screen before you drop.
    box(101, 108, 14, 21)
    box(115, 119, 14, 21)
    box(126, 130, 14, 21)
    box(137, 149, 14, 21)
    # 5. Final gauntlet: shaft, a gap, then a second lever and gate.
    box(146, 146, 1, 9)
    box(150, 156, 7, 21)
    box(168, 169, 3, 3)
    box(163, 172, 7, 21)
    # 6. Approach and boss arena (cols 178-197).
    box(171, 199, 11, 21)               # 4 tiles below the last ledge
    box(177, 177, 1, 5)                 # wall above the arena doorway
    box(198, 198, 1, 10)

    def hint(oid, name, col, row, cols, text):
        return rect_obj(oid, name, "Hint", col * TILE, row * TILE, cols * TILE, 5 * TILE, {"text": text})

    def stand(col, row=20):
        return col * TILE + 16, row * TILE

    def lever(oid, name, col, row, target):
        # Centered on the two-tile ledge that starts one column to the right of `col`.
        return rect_obj(oid, name, "Switch", col * TILE + 54, row * TILE - 44, 20, 44,
                        # The ledge would shield a centered lever from below-left, so it can be hit wider than drawn.
                        {"target": target, "reach": 32})

    extra = [
        hint(3, "hint_start", 2, 15, 6, "The last trial of the Bamboo Forest\nUse everything you have learned"),
        point_obj(4, "checkpoint_a", "Checkpoint", *stand(52, 11)),
        lever(5, "lever_a", 69, 7, "gate_a"),
        rect_obj(6, "spikes_a", "Hazard", 60 * TILE, 11 * TILE - 16, 6 * TILE, 16, {"damage": 1}),
        rect_obj(7, "gate_a", "Gate", 74 * TILE, TILE, TILE, 10 * TILE, {"id": "gate_a"}),
        hint(8, "hint_lever", 56, 6, 7, "That lever is high up. Hold the boomerang ({weaponRanged}),\njump, then press {attackUp} and {attackRight} together"),
        point_obj(9, "beetle_a", "Enemy", *stand(78, 11), {"enemy": "moss_beetle"}),
        point_obj(34, "boar_a", "Enemy", *stand(89, 11), {"enemy": "bristle_boar"}),
        point_obj(10, "bat_a", "Enemy", 93 * TILE + 16, 8 * TILE, {"enemy": "paper_bat"}),
        point_obj(11, "checkpoint_b", "Checkpoint", *stand(103, 14)),
        point_obj(12, "bat_b", "Enemy", 112 * TILE, 11 * TILE, {"enemy": "paper_bat"}),
        point_obj(13, "beetle_b", "Enemy", *stand(117, 14), {"enemy": "moss_beetle"}),
        point_obj(14, "bat_c", "Enemy", 123 * TILE, 11 * TILE, {"enemy": "paper_bat"}),
        point_obj(15, "beetle_c", "Enemy", *stand(128, 14), {"enemy": "moss_beetle"}),
        point_obj(16, "checkpoint_c", "Checkpoint", *stand(139, 14)),
        lever(17, "lever_b", 167, 3, "gate_b"),
        point_obj(35, "bat_d", "Enemy", 165 * TILE, 5 * TILE, {"enemy": "paper_bat"}),
        rect_obj(18, "gate_b", "Gate", 171 * TILE, TILE, TILE, 6 * TILE, {"id": "gate_b"}),
        hint(19, "hint_final", 163, 2, 7, "One more gate. You know what to do"),
        point_obj(20, "checkpoint_d", "Checkpoint", *stand(174, 11)),
        point_obj(21, "boss", "Boss", *stand(192, 11), {"boss": "frog_boss"}),
        # 20x11 tiles = 640x352: exactly one screen, so the camera holds still.
        rect_obj(22, "arena", "BossArena", 178 * TILE, 0, 20 * TILE, 11 * TILE),
        rect_obj(23, "seal", "ArenaSeal", 177 * TILE, 6 * TILE, TILE, 5 * TILE),
    ]
    coins = [(13, 17), (25, 14), (32, 15), (46, 14), (58, 9), (80, 9), (112, 12),
             (123, 12), (134, 12), (160, 4)]
    for i, (col, row) in enumerate(coins):
        extra.append(point_obj(24 + i, f"coin_{i}", "Coin", col * TILE + 16, row * TILE))
    write_map(f"{LEVEL_DIR}/level_05.tmj", g,
              spawn_feet=stand(2),
              exit_rect=(195 * TILE, 8 * TILE, 2 * TILE, 3 * TILE),
              extra_objects=extra)


# ---------------------------------------------------------------------------
# HUB island (top down). Gids: 1 grass, 2 flowers, 3 path, 4 plaza, 5 water, 6 tree, 7 dock.
# ---------------------------------------------------------------------------
HUB_DIR = "assets/hub"
HUB_W, HUB_H = 40, 30
GRASS_T, FLOWERS, PATH, PLAZA, WATER, TREE, DOCK = range(1, 8)


def write_hub_tiles():
    def rnd(x, y, k):
        return (x * 73 + y * 151 + k * 37 + x * y * 11) % 97

    def tile(kind):
        rows = []
        for y in range(TILE):
            row = []
            for x in range(TILE):
                n = rnd(x // 2, y // 2, kind)
                if kind in (GRASS_T, FLOWERS, TREE):
                    c = (122, 164, 92) if n > 14 else (106, 148, 80)
                    if (x * 7 + y * 3) % 23 == 0 and y % 9 < 3:  # tufts
                        c = (92, 134, 70)
                if kind == FLOWERS:
                    for fx, fy, col in ((7, 8, (244, 236, 210)), (22, 5, (232, 150, 160)),
                                        (15, 23, (242, 206, 90)), (27, 20, (244, 236, 210))):
                        if abs(x - fx) + abs(y - fy) <= 2:
                            c = col
                elif kind == PATH:
                    c = (206, 180, 132) if n > 12 else (184, 156, 112)
                    if rnd(x // 3, y // 3, 9) > 91:  # pebbles
                        c = (160, 136, 100)
                elif kind == PLAZA:
                    c = (178, 176, 170) if (x % 16 and (y + 8 * (x // 16)) % 16) else (132, 130, 128)
                elif kind == WATER:
                    c = (72, 132, 160)
                    if (y % 12 == 3 and 4 <= x % 20 < 14) or (y % 12 == 9 and 14 <= x % 20 < 19):
                        c = (150, 200, 214)
                elif kind == TREE:  # a clump of bamboo
                    for bx in (6, 15, 24):
                        top = 2 if bx == 15 else 7
                        if bx <= x < bx + 4 and top <= y < 30:
                            c = (36, 66, 44) if y % 9 == 0 or x == bx else (70, 116, 62)
                        if abs(y - top - 2) <= 1 and bx - 4 <= x < bx + 8:
                            c = (52, 96, 56)
                elif kind == DOCK:
                    c = (150, 104, 62) if y % 8 else (96, 64, 40)
                    if x in (2, 29) and y % 8 == 4:
                        c = (60, 42, 30)
                row.append(c + (255,))
            rows.append(row)
        return rows

    tiles = [tile(k) for k in range(1, 8)]
    write_png(f"{TILESET_DIR}/hub_tiles.png", TILE * 7, TILE,
              [[px for t in tiles for px in t[y]] for y in range(TILE)])
    with open(f"{TILESET_DIR}/hub.tsj", "w") as f:
        json.dump({"columns": 7, "image": "hub_tiles.png", "imageheight": TILE,
                   "imagewidth": TILE * 7, "margin": 0, "spacing": 0, "name": "hub",
                   "tilecount": 7, "tilewidth": TILE, "tileheight": TILE, "type": "tileset",
                   "version": "1.10", "tiledversion": "1.10.2"}, f, indent=1)


# --- HUB landmark art -------------------------------------------------------------------------
ART_W, ART_H = 208, 128
INK = (42, 34, 40, 255)


class Canvas:
    """One landmark frame. Coordinates are centred on x and measured up from the bottom edge."""

    def __init__(self):
        self.px = [[(0, 0, 0, 0)] * ART_W for _ in range(ART_H)]

    def rect(self, x, up, w, h, c):
        x0, y0 = ART_W // 2 + x, ART_H - up - h
        for yy in range(max(0, y0), min(ART_H, y0 + h)):
            for xx in range(max(0, x0), min(ART_W, x0 + w)):
                self.px[yy][xx] = c + (255,) if len(c) == 3 else c

    def block(self, x, up, w, h, c):
        """A filled block with a dark outline, lit from the left."""
        self.rect(x - 2, up - 2, w + 4, h + 4, INK)
        self.rect(x, up, w, h, c)
        self.rect(x, up, 3, h, tuple(min(255, v + 24) for v in c))
        self.rect(x + w - 4, up, 4, h, tuple(max(0, v - 28) for v in c))


def art_colosseum():
    a = Canvas()
    a.block(-96, 2, 192, 74, (196, 168, 128))
    a.block(-100, 76, 200, 8, (170, 140, 104))
    a.block(-84, 88, 168, 18, (184, 156, 118))
    for x in range(-76, 70, 24):  # upper windows
        a.rect(x, 92, 10, 10, (74, 56, 52))
    for x in range(-84, 70, 34):  # ground arches and the gallery above them
        a.block(x, 2, 22, 30, (74, 56, 52))
        a.rect(x + 3, 32, 16, 5, (74, 56, 52))
        a.block(x + 4, 46, 14, 20, (74, 56, 52))
    for x in (-98, 94):  # banners on poles
        a.rect(x, 84, 3, 36, INK)
        a.rect(x - 8 if x > 0 else x + 3, 106, 8, 12, (200, 70, 60))
    return a


def art_shop():
    a = Canvas()
    a.block(-44, 2, 88, 52, (176, 124, 78))
    for up in (14, 28, 42):  # planks
        a.rect(-44, up, 88, 1, (132, 90, 56))
    a.block(-34, 2, 22, 32, (96, 62, 40))
    a.rect(-18, 16, 3, 3, (242, 206, 90))
    a.block(-2, 18, 38, 18, (250, 220, 130))
    a.rect(16, 18, 2, 18, INK)
    for i, x in enumerate(range(-52, 52, 13)):  # striped, scalloped awning
        c = (200, 70, 60) if i % 2 == 0 else (246, 236, 212)
        a.block(x, 54, 13, 20, c)
        a.rect(x + 3, 49, 7, 5, c)
    a.block(-40, 76, 80, 8, (132, 90, 56))
    a.block(-14, 86, 28, 16, (246, 236, 212))  # coin sign
    a.rect(-5, 89, 10, 10, (242, 190, 60))
    a.rect(-2, 91, 4, 6, (176, 124, 40))
    return a


def art_ancient():
    a = Canvas()
    a.block(-40, 2, 80, 10, (120, 118, 126))
    a.block(-30, 14, 60, 6, (134, 132, 142))
    a.block(-18, 22, 36, 60, (142, 140, 150))
    a.block(-26, 82, 52, 10, (112, 110, 120))
    a.block(-12, 94, 24, 8, (112, 110, 120))
    for i in range(9):  # a hollow diamond rune
        half = (i if i < 5 else 8 - i) * 3
        for x in (-half - 2, half - 2):
            a.rect(x, 62 - i * 4, 4, 4, (170, 130, 255))
    for x in (-38, 30):  # stone lanterns
        a.block(x, 14, 8, 16, (120, 118, 126))
        a.rect(x + 2, 20, 4, 6, (242, 206, 90))
    for x, up in ((-16, 24), (8, 70), (-10, 76)):  # moss
        a.rect(x, up, 9, 4, (106, 148, 80))
    return a


def art_boat():
    a = Canvas()
    a.rect(-2, 26, 8, 80, INK)
    a.rect(0, 28, 4, 76, (92, 60, 40))  # mast
    for i in range(16):  # sail, widening downwards
        w = 6 + i * 3
        a.rect(-4 - w, 94 - i * 4, w + 2, 4, INK)
        a.rect(-2 - w, 94 - i * 4, w, 4, (246, 236, 212) if i % 5 != 4 else (214, 196, 160))
    a.rect(4, 94, 20, 12, INK)
    a.rect(4, 96, 18, 8, (200, 70, 60))  # pennant
    a.block(-56, 14, 112, 16, (128, 80, 48))
    a.block(-44, 2, 88, 12, (100, 62, 38))
    a.rect(-56, 22, 112, 2, (160, 108, 68))
    for x in (-30, -6, 18):
        a.block(x, 16, 8, 8, (70, 96, 110))  # portholes
    return a


def art_monument():
    a = Canvas()
    a.block(-32, 2, 64, 16, (146, 142, 138))
    a.block(-24, 20, 48, 20, (176, 172, 164))
    a.rect(-10, 26, 20, 8, (132, 130, 128))  # plaque
    a.block(-20, 44, 40, 30, (232, 208, 150))  # the first map piece
    for x, up in ((-14, 66), (-8, 62), (-4, 56), (2, 54)):
        a.rect(x, up, 5, 3, (150, 90, 50))
    for d in range(-3, 4):  # X marks the spot
        a.rect(10 + d, 52 + d, 3, 3, (200, 60, 50))
        a.rect(10 + d, 52 - d, 3, 3, (200, 60, 50))
    return a


def write_hub_art():
    frames = [art_colosseum(), art_shop(), art_ancient(), art_boat(), art_monument()]
    write_png("assets/sprites/hub_landmarks.png", ART_W * len(frames), ART_H,
              [[p for f in frames for p in f.px[y]] for y in range(ART_H)])


def write_hub():
    write_hub_tiles()
    write_hub_art()
    os.makedirs(HUB_DIR, exist_ok=True)
    ground = [[WATER] * HUB_W for _ in range(HUB_H)]

    def fill(c0, r0, c1, r1, kind):
        for r in range(r0, r1 + 1):
            for c in range(c0, c1 + 1):
                ground[r][c] = kind

    # A rounded island with a ring of bamboo on its shore.
    for r in range(HUB_H):
        for c in range(HUB_W):
            d = ((c + .5 - 20) / 17.5) ** 4 + ((r + .5 - 15) / 13.0) ** 4
            if d <= 1.0:
                if d > 0.62:
                    ground[r][c] = TREE
                else:
                    ground[r][c] = FLOWERS if (c * 7 + r * 13) % 17 == 0 else GRASS_T
    for c, r in ((9, 8), (10, 8), (9, 9), (29, 8), (30, 8), (30, 9), (9, 21), (10, 22),
                 (29, 21), (30, 21), (14, 7), (26, 22), (13, 22), (27, 7)):
        ground[r][c] = TREE

    fill(15, 11, 24, 18, PLAZA)
    fill(18, 6, 21, 10, PATH)    # north
    fill(25, 13, 31, 16, PATH)   # east
    fill(18, 19, 21, 23, PATH)   # south
    fill(8, 13, 14, 16, PATH)    # west
    fill(16, 3, 23, 5, PLAZA)    # colosseum forecourt
    fill(30, 11, 34, 17, PLAZA)  # shop yard
    fill(16, 23, 23, 26, PLAZA)  # ancient's clearing
    fill(2, 14, 7, 15, DOCK)     # jetty out over the water

    objects, oid = [], 1

    def add(obj):
        nonlocal oid
        obj["id"] = oid
        oid += 1
        objects.append(obj)

    def px(v):
        return int(v * TILE)

    add(point_obj(0, "spawn", "PlayerSpawn", px(20), px(17.5)))
    # Landmarks: the rectangle is the solid footprint; the art may rise above it.
    for name, x, y, w, h in (("monument", 19, 13, 2, 2), ("colosseum", 17, 2, 6, 2),
                             ("shop", 32, 11.5, 3, 2.5), ("ancient", 18.5, 25, 3, 1.5),
                             ("boat", 0.25, 15.9, 4, 1.6)):
        add(rect_obj(0, name, "Landmark", px(x), px(y), px(w), px(h)))
    # Where each destination is used from (interactions arrive in Phase 6).
    for name, x, y in (("monument", 20, 15.6), ("colosseum", 20, 4.6), ("shop", 33.5, 14.6),
                       ("ancient", 20, 24.6), ("boat", 4.2, 15.6)):
        add(point_obj(0, name, "Destination", px(x), px(y)))

    def layer(lid, name, solid, keep):
        return {"id": lid, "name": name, "type": "tilelayer", "x": 0, "y": 0,
                "width": HUB_W, "height": HUB_H, "opacity": 1, "visible": True,
                "properties": [{"name": "solid", "type": "bool", "value": solid}],
                "data": [g if keep(g) else 0 for row in ground for g in row]}

    blocking = (WATER, TREE)
    data = {"compressionlevel": -1, "infinite": False, "width": HUB_W, "height": HUB_H,
            "tilewidth": TILE, "tileheight": TILE, "orientation": "orthogonal",
            "renderorder": "right-down", "type": "map", "version": "1.10",
            "tiledversion": "1.10.2", "nextlayerid": 4, "nextobjectid": oid,
            "properties": [{"name": "noExit", "type": "bool", "value": True}],
            "tilesets": [{"firstgid": 1, "source": "../tilesets/hub.tsj"}],
            "layers": [layer(1, "Ground", False, lambda g: g not in blocking),
                       layer(2, "Blocking", True, lambda g: g in blocking),
                       {"id": 3, "name": "Objects", "type": "objectgroup", "draworder": "topdown",
                        "opacity": 1, "visible": True, "x": 0, "y": 0, "objects": objects}]}
    with open(f"{HUB_DIR}/hub.tmj", "w") as f:
        json.dump(data, f, indent=1)


if __name__ == "__main__":
    os.makedirs(LEVEL_DIR, exist_ok=True)
    write_tileset()
    level_01()
    level_02()
    level_03()
    level_04()
    level_05()
    write_hub()
    print("Wrote tilesets, 5 levels and the hub under assets/")