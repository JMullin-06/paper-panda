#!/usr/bin/env python3
"""Generates the adventure map: the torn centre piece showing the HUB, and for every island in
assets/data/worlds.json its restored piece, the torn rim under it and a pencil sketch.

Run from the project root:  python3 tools/make_map_art.py
(after tools/make_hub_art.py; standard library only).

The map is a 3x3 grid of 152x88 cells. Each image is one cell plus PAD on every side, so the
torn seams can wander. Sizes must match src/ui/screens/MapScreen.hpp.
"""
import json
import math
import os
import sys

sys.dont_write_bytecode = True
import make_hub_art as hub  # noqa: E402
from make_hub_art import CREAM, DOOR, GOLD, INK, RED, Canvas, rnd, shade  # noqa: E402
from make_sample_content import TILE, write_png  # noqa: E402

OUT = "assets/ui/map"
CW, CH, PAD = 152, 88, 8
W, H = CW + 2 * PAD, CH + 2 * PAD
CENTRE = (1, 1)
RIM, SHADOW = (250, 243, 222), (30, 18, 10, 110)
PENCIL = (112, 88, 66)


# --- the torn grid --------------------------------------------------------------------------
def jag(t, seed):
    """How far a seam strays from straight at distance t along it: a ragged, repeatable edge."""
    i, f = int(t // 7), (t % 7) / 7
    a, b = rnd(i, seed, 5) % 9 - 4, rnd(i + 1, seed, 5) % 9 - 4
    return a + (b - a) * f + (rnd(int(t // 2), seed, 9) % 3 - 1)


def cell_at(u, v):
    """Which cell the map pixel (u, v) belongs to, or None off the edge of the map."""
    cols = [k for k in range(4) if u >= k * CW + jag(v, 11 + k)]
    rows = [k for k in range(4) if v >= k * CH + jag(u, 31 + k)]
    if len(cols) in (0, 4) or len(rows) in (0, 4):
        return None
    return len(cols) - 1, len(rows) - 1


def cell_mask(cell):
    u0, v0 = cell[0] * CW - PAD, cell[1] * CH - PAD
    return [[cell_at(u0 + x + .5, v0 + y + .5) == cell for x in range(W)] for y in range(H)]


def clip(art, mask):
    for y in range(H):
        for x in range(W):
            if not mask[y][x]:
                art.px[y][x] = (0, 0, 0, 0)


def rim(mask):
    """The pale torn fibres around a piece, and the shadow it throws."""
    a = Canvas(W, H)

    def near(x, y, r):
        return any(0 <= x + dx < W and 0 <= y + dy < H and mask[y + dy][x + dx]
                   for dx in range(-r, r + 1) for dy in range(-r, r + 1))

    for y in range(H):
        for x in range(W):
            if mask[y][x] or near(x, y, 2):
                a.put(x, y, shade(RIM, -(rnd(x // 2, y, 4) % 14)))
            elif near(x - 3, y - 3, 1):
                a.put(x, y, SHADOW)
    return a


# --- sea and land ---------------------------------------------------------------------------
def sea(u, v):
    iu, iv = int(u), int(v)
    c = (172, 194, 176)
    if rnd(iu // 2, iv // 2, 21) > 86:
        c = shade(c, -8)
    wx, wy = (iu + (iv // 18) * 13) % 34, iv % 18
    if rnd((iu + (iv // 18) * 13) // 34, iv // 18, 3) > 45:
        if (wy == 9 and wx in (4, 5, 9, 10)) or (wy == 8 and wx in (6, 7, 8)):
            c = (222, 230, 208)
    edge = min(u, v, 3 * CW - u, 3 * CH - v)
    if edge < 12:  # the parchment has browned where it was handled
        k = (12 - max(edge, 0)) / 12
        c = tuple(int(p + (q - p) * k * .7) for p, q in zip(c, (166, 128, 82)))
    return c


def shore(x, y, rx, ry, seed):
    """Distance from the middle of an island, 1.0 on its coast."""
    a = math.atan2(y / ry, x / rx)
    wobble = 1 + .09 * math.sin(3 * a + seed) + .06 * math.sin(7 * a + 2 * seed)
    return math.hypot(x / rx, y / ry) / wobble


def land(cell, fill, beach, rx=58, ry=32, seed=1):
    a = Canvas(W, H)
    u0, v0 = cell[0] * CW - PAD, cell[1] * CH - PAD

    def colour(x, y):
        u, v = u0 + x, v0 + y
        d = shore(x - W / 2, y - H / 2, rx, ry, seed)
        if d < .88:
            return shade(fill, -12) if rnd(int(u) // 3, int(v) // 2, seed) > 74 else fill
        if d < 1.0:
            return beach
        if d < 1.05:
            return PENCIL
        return shade(sea(u, v), 16) if d < 1.17 else sea(u, v)

    a.paint(colour)
    return a


# --- the islands: one drawing per theme, around the middle of the cell (84, 52) -------------
def bamboo(a):
    for x, h in ((-38, 24), (-31, 32), (-24, 20), (22, 28), (30, 36), (38, 22), (-8, 30), (4, 24)):
        bx, by = 84 + x, 62 + (x % 7)
        a.rect(bx, by - h, 3, h, (66, 118, 54))
        for y in range(by - h + 7, by, 8):
            a.rect(bx, y, 3, 1, (190, 214, 118))
        a.poly([(bx + 2, by - h + 3), (bx + 12, by - h), (bx + 3, by - h + 7)], (84, 146, 66))
        a.poly([(bx + 1, by - h + 9), (bx - 9, by - h + 6), (bx, by - h + 13)], (60, 112, 52))
    a.block(74, 58, 18, 10, (206, 178, 128))  # a woodcutter's hut
    a.poly([(70, 58), (83, 48), (96, 58)], (170, 82, 62))
    a.rect(80, 61, 5, 7, DOOR)


def temple(a):
    stone = (206, 204, 178)
    a.poly([(x, y) for x, y in ((44, 60), (72, 54), (116, 58), (128, 68), (96, 76), (56, 72))],
           (74, 150, 156))
    a.block(60, 62, 48, 5, shade(stone, -20))
    for x, h in ((63, 24), (74, 24), (90, 24), (101, 13)):
        a.block(x, 62 - h, 5, h, stone)
    a.block(60, 34, 39, 5, stone)
    a.poly([(59, 34), (79, 22), (100, 34)], shade(stone, -10))
    a.rect(77, 27, 5, 4, (86, 170, 160))
    for x in (48, 118, 66, 104):
        a.rect(x, 70 - (x % 5), 8, 1, (214, 238, 232))


def peaks(a):
    for x, top, half in ((62, 34, 22), (106, 30, 24), (84, 20, 28)):
        a.poly([(x - half, 68), (x, top), (x + half, 68)], (128, 142, 170))
        a.poly([(x, top), (x + half, 68), (x, 68)], (102, 114, 144))
        a.poly([(x - 9, top + 15), (x, top), (x + 9, top + 15), (x + 4, top + 12),
                (x, top + 18), (x - 4, top + 12)], (244, 248, 252))
    for x in (44, 56, 112, 124):
        a.poly([(x - 5, 72), (x, 58), (x + 5, 72)], (52, 100, 92))
        a.rect(x - 1, 72, 2, 3, DOOR)


def wasteland(a):
    for x, y, w, h in ((42, 40, 24, 24), (100, 36, 30, 28), (72, 48, 18, 14)):
        a.poly([(x - 5, y + h), (x, y), (x + w, y), (x + w + 5, y + h)], (154, 62, 48))
        a.rect(x, y, w, 4, (204, 108, 70))
        for yy in range(y + 9, y + h, 7):
            a.rect(x - 2, yy, w + 4, 1, (118, 44, 40))
    for pts in (((56, 72), (66, 68), (70, 74), (82, 70)), ((94, 70), (102, 76), (116, 70))):
        for p, q in zip(pts, pts[1:]):
            a.line(*p, *q, (86, 34, 30))
    a.rect(84, 32, 3, 12, (92, 62, 42))  # a dead tree
    a.line(85, 37, 78, 30, (92, 62, 42), 2)
    a.line(85, 35, 92, 28, (92, 62, 42), 2)


def fortress(a):
    stone = (88, 74, 104)
    a.block(62, 46, 44, 22, stone)
    for x, y in ((52, 34), (102, 34), (76, 24)):
        a.block(x, y, 16, 68 - y, shade(stone, -8))
        for i in (0, 6, 12):
            a.rect(x + i, y - 5, 4, 5, shade(stone, -8))
        a.rect(x + 6, y + 8, 4, 7, (206, 150, 255))
    a.rect(77, 55, 14, 13, DOOR)
    a.rect(83, 7, 2, 14, INK)
    a.poly([(85, 7), (99, 11), (85, 15)], (132, 60, 170))


def volcano(a):
    rock = (98, 68, 64)
    a.poly([(44, 70), (74, 30), (94, 30), (124, 70)], rock)
    a.poly([(94, 30), (124, 70), (94, 70)], shade(rock, -20))
    a.rect(74, 29, 20, 4, (252, 164, 60))
    a.poly([(78, 32), (86, 32), (80, 46), (84, 58), (76, 70), (72, 68), (78, 56), (74, 46)],
           (238, 104, 46))
    a.poly([(88, 32), (92, 32), (98, 50), (94, 52)], (252, 164, 60))
    for x, y, r in ((86, 22, 6), (94, 15, 7), (105, 11, 5)):
        a.paint(lambda px, py: (214, 208, 202) if math.hypot(px - x, py - y) < r else None)


def reef(a):
    for x, c in ((50, (232, 108, 120)), (62, (244, 160, 80)), (112, (180, 110, 200))):
        a.rect(x, 56, 3, 16, c)
        for dx, y in ((-6, 54), (6, 58), (-5, 64)):
            a.line(x + 1, y + 6, x + 1 + dx, y, c, 2)
    a.line(92, 70, 98, 34, (132, 92, 56), 3)  # a palm
    for dx, dy in ((-20, 6), (-14, -8), (2, -12), (18, -6), (20, 8)):
        a.poly([(99, 33), (99 + dx, 33 + dy), (99 + dx // 2, 33 + dy // 2 + 7)], (64, 140, 78))
    a.poly([(68, 74), (76, 60), (84, 74)], CREAM)  # a great shell
    for x in (72, 76, 80):
        a.line(76, 61, x, 73, (206, 150, 130))


def observatory(a):
    stone = (196, 190, 214)
    a.block(66, 50, 36, 20, stone)
    a.paint(lambda x, y: (92, 100, 168) if y < 50 and math.hypot(x - 84, y - 50) < 19 else None)
    a.line(88, 40, 104, 22, GOLD, 4)  # the telescope
    a.rect(80, 58, 8, 12, DOOR)
    for x, y in ((48, 36), (56, 56), (116, 46), (68, 22), (124, 62), (44, 62)):
        a.rect(x - 2, y, 5, 1, GOLD)
        a.rect(x, y - 2, 1, 5, GOLD)


# theme -> (ground, beach, drawing)
THEMES = {
    "bamboo": ((134, 176, 90), (226, 204, 142), bamboo),
    "temple": ((112, 162, 122), (214, 200, 150), temple),
    "peaks": ((220, 230, 240), (180, 196, 216), peaks),
    "wasteland": ((196, 116, 76), (222, 168, 112), wasteland),
    "fortress": ((112, 98, 126), (150, 136, 152), fortress),
    "volcano": ((140, 110, 94), (82, 66, 68), volcano),
    "reef": ((228, 208, 148), (244, 228, 180), reef),
    "observatory": ((98, 112, 150), (172, 172, 196), observatory),
}


# --- the centre: the HUB, drawn small from the game's own tiles and buildings ---------------
def whole_hub():
    with open("assets/hub/hub.tmj") as f:
        town = json.load(f)
    layers = {layer["name"]: layer for layer in town["layers"]}
    cols, rows = town["width"], town["height"]
    big = Canvas(cols * TILE, rows * TILE)
    tiles = {}
    for name in ("Ground", "Blocking"):  # water and mountains are on the second
        for i, gid in enumerate(layers[name]["data"]):
            if not gid:
                continue
            if gid not in tiles:
                tiles[gid] = [[hub.ground_pixel(gid, x, y) for x in range(TILE)]
                              for y in range(TILE)]
            for y, row in enumerate(tiles[gid]):
                for x, c in enumerate(row):
                    big.put(i % cols * TILE + x, i // cols * TILE + y, c)
    arts = {"colosseum": hub.art_colosseum(), "shop": hub.art_shop(),
            "ancient": hub.art_ancient(), "boat": hub.art_boat(),
            "monument": hub.art_monument(), **hub.prop_art()}
    for art in arts.values():
        art.trim_top()
    objects = [(o["name"], o["x"], o["y"], o["width"], o["height"], arts[o["name"]])
               for o in layers["Objects"]["objects"] if o["name"] in arts]
    for _, x, y, art in hub.draw_order(objects):
        for yy in range(art.h):
            for xx in range(art.w):
                if art.px[yy][xx][3]:
                    big.put(int(x) + xx, int(y) + yy, art.px[yy][xx])
    return big


def shrink(big, w, h):
    """Averages blocks of pixels, warmed a little towards ink on parchment."""
    out = Canvas(w, h)
    for y in range(h):
        y0, y1 = y * big.h // h, (y + 1) * big.h // h
        for x in range(w):
            x0, x1 = x * big.w // w, (x + 1) * big.w // w
            px = [big.px[j][i] for j in range(y0, y1) for i in range(x0, x1)]
            c = [sum(p[k] for p in px) // len(px) for k in range(3)]
            out.put(x, y, tuple((v * 4 + s) // 5 for v, s in zip(c, (222, 190, 140))))
    return out


def centre_piece():
    a = land(CENTRE, (176, 160, 122), (214, 194, 146), rx=70, ry=40, seed=4)
    town = shrink(whole_hub(), 104, 72)
    ox, oy = (W - town.w) // 2, (H - town.h) // 2
    a.rect(ox - 1, oy - 1, town.w + 2, town.h + 2, INK)
    for y in range(town.h):
        for x in range(town.w):
            a.put(ox + x, oy + y, town.px[y][x])
    cx, cy = W - 21, H - 27  # the compass
    a.paint(lambda x, y: INK if 8 <= math.hypot(x - cx, y - cy) < 9.5
            else CREAM if math.hypot(x - cx, y - cy) < 8 else None)
    a.poly([(cx - 3, cy), (cx, cy - 13), (cx + 3, cy)], RED)
    a.poly([(cx - 3, cy), (cx, cy + 13), (cx + 3, cy)], INK)
    a.poly([(cx - 11, cy), (cx, cy - 2), (cx + 11, cy), (cx, cy + 2)], PENCIL)
    return a


def sketch(cell, seed):
    """An island not yet restored: a scrap of bare parchment with a pencilled coast."""
    a = Canvas(W, H)

    def colour(x, y):
        dx, dy = x - W / 2, y - H / 2
        d = shore(dx, dy, 58, 32, seed)
        if .97 <= d < 1.03 and int((math.atan2(dy, dx) + math.pi) * 14) % 3:
            return PENCIL
        if shore(dx, dy, 68, 40, seed + 3) < 1:
            return (214, 192, 146, 215)
        return None

    a.paint(colour)
    mark = ("0111110", "1100011", "0000011", "0000110", "0001100", "0001100", "0000000",
            "0001100", "0001100")
    for j, row in enumerate(mark):
        for i, bit in enumerate(row):
            if bit == "1":
                a.rect(W // 2 - 10 + i * 3, H // 2 - 14 + j * 3, 3, 3, PENCIL)
    return a


def save(name, art):
    write_png(f"{OUT}/{name}.png", art.w, art.h, art.px)


def write_map_art():
    os.makedirs(OUT, exist_ok=True)
    mask = cell_mask(CENTRE)
    middle = centre_piece()
    clip(middle, mask)
    save("hub", middle)
    save("hub_edge", rim(mask))
    with open("assets/data/worlds.json") as f:
        worlds = json.load(f)["worlds"]
    for n, world in enumerate(worlds):
        cell = tuple(world["map"]["cell"])
        ground, beach, draw = THEMES[world["map"]["theme"]]
        art = land(cell, ground, beach, seed=n + 1)
        draw(art)
        mask = cell_mask(cell)
        clip(art, mask)
        save(world["id"], art)
        save(world["id"] + "_edge", rim(mask))
        save(world["id"] + "_sketch", sketch(cell, n + 1))


if __name__ == "__main__":
    write_map_art()
    print("Wrote the adventure map art under assets/ui/map/")
