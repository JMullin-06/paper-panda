#!/usr/bin/env python3
"""Generates the HUB: its tiles, landmark art and map.

Run from the project root:  python3 tools/make_hub_art.py
(tools/make_sample_content.py also runs it.) Standard library only.
"""
import json
import os
import sys

sys.dont_write_bytecode = True  # no tools/__pycache__ in the repository
from make_sample_content import TILE, TILESET_DIR, point_obj, rect_obj, write_png  # noqa: E402

# ---------------------------------------------------------------------------
# The HUB (top down): a town ringed by mountains, with a port through the western wall.
# Gids: 1 grass, 2 flowers, 3 path, 4 plaza, 5 water, 6 mountain, 7 dock, 8 foundation.
# ---------------------------------------------------------------------------
HUB_DIR = "assets/hub"
HUB_W, HUB_H = 32, 22
GRASS_T, FLOWERS, PATH, PLAZA, WATER, MOUNTAIN, DOCK, FOUNDATION = range(1, 9)
TILE_KINDS = 8


def write_hub_tiles():
    def rnd(x, y, k):
        return (x * 73 + y * 151 + k * 37 + x * y * 11) % 97

    def tile(kind):
        rows = []
        for y in range(TILE):
            row = []
            for x in range(TILE):
                n = rnd(x // 2, y // 2, kind)
                if kind in (GRASS_T, FLOWERS):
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
                elif kind == MOUNTAIN:  # a peak: lit western face, shaded eastern face
                    c = (104, 98, 102) if n > 20 else (92, 86, 92)
                    half = (y * 3) // 5  # widens downwards
                    if 15 - half <= x <= 16 + half and 5 <= y:
                        c = (150, 140, 134) if x <= 15 else (116, 106, 108)
                        if y < 11:
                            c = (214, 214, 218) if x <= 15 else (176, 180, 192)
                        elif n > 88:
                            c = (86, 78, 84)
                elif kind == DOCK:
                    c = (150, 104, 62) if y % 8 else (96, 64, 40)
                    if x in (2, 29) and y % 8 == 4:
                        c = (60, 42, 30)
                elif kind == FOUNDATION:  # dressed stone under a building
                    c = (146, 138, 128) if y % 16 and (x + 8 * (y // 16)) % 32 else (112, 104, 98)
                row.append(c + (255,))
            rows.append(row)
        return rows

    tiles = [tile(k) for k in range(1, TILE_KINDS + 1)]
    write_png(f"{TILESET_DIR}/hub_tiles.png", TILE * TILE_KINDS, TILE,
              [[px for t in tiles for px in t[y]] for y in range(TILE)])
    with open(f"{TILESET_DIR}/hub.tsj", "w") as f:
        json.dump({"columns": TILE_KINDS, "image": "hub_tiles.png", "imageheight": TILE,
                   "imagewidth": TILE * TILE_KINDS, "margin": 0, "spacing": 0, "name": "hub",
                   "tilecount": TILE_KINDS, "tilewidth": TILE, "tileheight": TILE, "type": "tileset",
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
    ground = [[MOUNTAIN] * HUB_W for _ in range(HUB_H)]

    def fill(c0, r0, c1, r1, kind):
        """Paints the tiles from column c0 to c1 and row r0 to r1, both ends included."""
        for r in range(r0, r1 + 1):
            for c in range(c0, c1 + 1):
                ground[r][c] = kind

    # The town, enclosed by two tiles of mountain (columns 5-6 form the western wall).
    fill(7, 2, 29, 19, GRASS_T)
    for r in range(2, 20):
        for c in range(7, 30):
            if (c * 7 + r * 13) % 17 == 0:
                ground[r][c] = FLOWERS

    # The harbour beyond the western wall, and the gap that leads to it.
    fill(0, 2, 4, 19, WATER)
    fill(5, 9, 6, 12, PATH)
    # The rocky outcropping that shelters the pier.
    fill(2, 8, 4, 8, MOUNTAIN)
    fill(2, 13, 4, 13, MOUNTAIN)
    fill(3, 7, 4, 7, MOUNTAIN)
    fill(3, 14, 4, 14, MOUNTAIN)
    fill(4, 6, 4, 6, MOUNTAIN)
    fill(4, 15, 4, 15, MOUNTAIN)
    # The pier: a landing with an arm along each side of the boat.
    fill(4, 9, 4, 12, DOCK)
    fill(1, 9, 3, 9, DOCK)
    fill(1, 12, 3, 12, DOCK)

    fill(13, 8, 23, 14, PLAZA)   # central square
    fill(7, 9, 12, 12, PATH)     # west, to the port
    fill(17, 7, 19, 7, PATH)     # north, to the colosseum
    fill(24, 10, 24, 11, PATH)   # east, to the shop
    fill(17, 14, 19, 14, PATH)   # south, to the shrine

    objects, oid = [], 1

    def add(obj):
        nonlocal oid
        obj["id"] = oid
        oid += 1
        objects.append(obj)

    def px(v):
        return int(v * TILE)

    add(point_obj(0, "spawn", "PlayerSpawn", px(18.5), px(13.5)))
    # Landmarks: the rectangle is the solid footprint; the art may rise above it. Each one is
    # used from anywhere close to its footprint, so keep walking room around them.
    landmarks = (("monument", 17.5, 10, 2, 2), ("colosseum", 13, 3, 11, 4),
                 ("shop", 25, 9, 3, 4), ("ancient", 16, 15, 5, 3),
                 ("boat", 1, 10, 3, 2))
    for name, x, y, w, h in landmarks:
        add(rect_obj(0, name, "Landmark", px(x), px(y), px(w), px(h)))
        if name not in ("boat", "monument"):  # show the ground a building stands on
            for r in range(HUB_H):
                for c in range(HUB_W):
                    if x <= c + .5 < x + w and y <= r + .5 < y + h:
                        ground[r][c] = FOUNDATION

    def layer(lid, name, solid, keep):
        return {"id": lid, "name": name, "type": "tilelayer", "x": 0, "y": 0,
                "width": HUB_W, "height": HUB_H, "opacity": 1, "visible": True,
                "properties": [{"name": "solid", "type": "bool", "value": solid}],
                "data": [g if keep(g) else 0 for row in ground for g in row]}

    blocking = (WATER, MOUNTAIN)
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
    os.makedirs(TILESET_DIR, exist_ok=True)
    write_hub()
    print("Wrote the HUB tiles, landmark art and map under assets/")
