#!/usr/bin/env python3
"""Generates the HUB: its tiles, landmark art and map.

Run from the project root:  python3 tools/make_hub_art.py
(tools/make_sample_content.py also runs it.) Standard library only.
"""
import json
import math
import os
import sys

sys.dont_write_bytecode = True  # no tools/__pycache__ in the repository
from make_sample_content import TILE, TILESET_DIR, point_obj, rect_obj, write_png  # noqa: E402

# ---------------------------------------------------------------------------
# The HUB (top down): a town ringed by mountains, with a port through the western wall.
# Gids are listed below. Roads, squares and doorsteps each have their own paving; the mountains
# are 2x2 peaks with plain rock filling what is left over.
# ---------------------------------------------------------------------------
HUB_DIR = "assets/hub"
HUB_W, HUB_H = 32, 22
(GRASS_T, FLOWERS, ROAD, PLAZA, WATER, ROCK, DOCK, FOUNDATION, PAVING, ENTRANCE, STAIRS,
 INLAY, GARDEN, MEADOW, WATER_N, WATER_E, WATER_S) = range(1, 18)
PEAK_A, PEAK_B = 18, 22  # each is four gids: top left, top right, bottom left, bottom right
TILE_KINDS = 25


def rnd(x, y, k):
    return (x * 73 + y * 151 + k * 37 + x * y * 11) % 97


def peak_pixel(x, y, apex, height):
    """A 64x64 mountain: lit western face, shaded eastern face, snow, and a cliff at its foot."""
    grain = rnd(x // 2, y // 2, apex) > 80
    c = (80, 74, 82) if grain else (90, 84, 92)  # the range behind
    top = 60 - height
    half = (y - top) * .68
    if y >= top and abs(x - apex) <= half:
        ridge = apex + ((y - top) // 7 % 2) * 3 - 1
        west = x <= ridge
        c = (156, 142, 134) if west else (112, 100, 106)
        if y < top + 15 + (x * 5 % 7):
            c = (232, 232, 238) if west else (178, 182, 198)
        elif grain:
            c = shade(c, -18)
        elif (x + y * 2 if west else x - y * 2) % 19 == 0:  # gullies
            c = shade(c, -28)
        if half - abs(x - apex) < 1.5:
            c = (62, 54, 64)
    if y > 54 + rnd(x // 5, 0, apex) % 4:  # the cliff foot
        c = (74, 64, 70) if (x + rnd(x // 7, 1, 3)) % 9 < 2 else (104, 92, 94)
        if y > 61:
            c = (58, 50, 58)
    return c


def ground_pixel(kind, x, y):
    n = rnd(x // 2, y // 2, kind)
    if kind in (GRASS_T, FLOWERS, MEADOW):
        c = (122, 164, 92) if n > 14 else (106, 148, 80)
        if kind == MEADOW:
            c = (114, 156, 84) if n > 30 else (132, 172, 96)
        if (x * 7 + y * 3) % 23 == 0 and y % 9 < 3:  # tufts
            c = (92, 134, 70)
        if kind == FLOWERS:
            for fx, fy, col in ((7, 8, (244, 236, 210)), (22, 5, (232, 150, 160)),
                                (15, 23, (242, 206, 90)), (27, 20, (244, 236, 210))):
                if abs(x - fx) + abs(y - fy) <= 2:
                    c = col
        return c
    if kind == ROAD:  # bricks in running bond
        brick = (x + 8 * (y // 8)) // 16
        c = ((188, 132, 100), (176, 120, 92), (196, 144, 108))[rnd(brick, y // 8, 2) % 3]
        if y % 8 == 0 or (x + 8 * (y // 8)) % 16 == 0:
            c = (142, 108, 92)
        return c
    if kind == PLAZA:  # large pale flags
        col = (x + 8 * (y // 16)) // 16
        c = ((190, 186, 176), (180, 176, 168), (198, 192, 180))[rnd(col, y // 16, 4) % 3]
        return (146, 142, 136) if y % 16 == 0 or (x + 8 * (y // 16)) % 16 == 0 else c
    if kind == PAVING:  # cool round cobbles
        row = y // 8
        dx, dy = (x + 4 * (row % 2)) % 8 - 3.5, y % 8 - 3.5
        if dx * dx + dy * dy > 16:
            return (116, 112, 116)
        return shade((160, 156, 158), rnd((x + 4 * (row % 2)) // 8, row, 6) % 18 - 6 - int(dy * 3))
    if kind == ENTRANCE:  # dressed slabs with a gold diamond
        c = (216, 204, 176)
        if x % 16 == 0 or y % 16 == 0:
            c = (168, 152, 128)
        if abs(x % 16 - 8) + abs(y % 16 - 8) <= 2:
            c = (206, 166, 84)
        return c
    if kind == STAIRS:
        return ((214, 208, 196), (188, 182, 172), (188, 182, 172), (188, 182, 172),
                (168, 162, 154), (112, 106, 102), (112, 106, 102), (90, 84, 84))[y % 8]
    if kind == INLAY:  # the darker band that frames the square
        c = (136, 108, 104) if (x // 8 + y // 8) % 2 else (122, 96, 96)
        if x % 8 == 0 or y % 8 == 0:
            c = (100, 80, 82)
        if abs(x - 16) + abs(y - 16) <= 4:
            c = (214, 176, 92)
        return c
    if kind == GARDEN:  # a tilled bed planted in rows
        c = (124, 90, 62) if n > 20 else (106, 76, 54)
        if y % 10 < 6 and (x + (y // 10) * 4) % 8 < 5:
            c = (84, 132, 70)
            if (x + (y // 10) * 4) % 8 == 2 and y % 10 == 2:
                c = ((232, 150, 160), (242, 206, 90), (244, 236, 210))[(x // 8 + y // 10) % 3]
        return c
    if kind in (WATER, WATER_N, WATER_E, WATER_S):
        c = (72, 132, 160)
        if (y % 12 == 3 and 4 <= x % 20 < 14) or (y % 12 == 9 and 14 <= x % 20 < 19):
            c = (150, 200, 214)
        edge = {WATER_N: y, WATER_S: TILE - 1 - y, WATER_E: TILE - 1 - x}.get(kind)
        if edge is not None:  # surf against the rocks
            along = x if kind != WATER_E else y
            if edge < 3 + rnd(along // 3, 0, 8) % 4:
                c = (206, 232, 236) if edge > 1 else (52, 96, 124)
        return c
    if kind == ROCK:
        c = (104, 92, 94) if n > 20 else (92, 82, 88)
        if (x + rnd(y // 9, 2, 1)) % 13 == 0 or (y + rnd(x // 11, 3, 1)) % 11 == 0:
            c = (70, 62, 70)
        return c
    if kind == DOCK:
        c = (150, 104, 62) if rnd(x // 6, y // 8, 5) > 40 else (138, 94, 56)
        if y % 8 == 0:  # the gap between two planks, and the lit edge below it
            c = (84, 54, 34)
        elif y % 8 == 1:
            c = (178, 130, 82)
        elif x == (y // 8 * 13 + 5) % TILE:  # where two boards meet
            c = (104, 70, 44)
        if x in (2, 29) and y % 8 == 4:
            c = (62, 60, 68)
        return c
    if kind == FOUNDATION:  # dressed stone under a building
        return (146, 138, 128) if y % 16 and (x + 8 * (y // 16)) % 32 else (112, 104, 98)
    for first, apex, height in ((PEAK_A, 30, 58), (PEAK_B, 36, 48)):
        if first <= kind < first + 4:
            i = kind - first
            return peak_pixel(x + TILE * (i % 2), y + TILE * (i // 2), apex, height)
    raise ValueError(kind)


def write_hub_tiles():
    tiles = [[[ground_pixel(k, x, y) + (255,) for x in range(TILE)] for y in range(TILE)]
             for k in range(1, TILE_KINDS + 1)]
    write_png(f"{TILESET_DIR}/hub_tiles.png", TILE * TILE_KINDS, TILE,
              [[px for t in tiles for px in t[y]] for y in range(TILE)])
    with open(f"{TILESET_DIR}/hub.tsj", "w") as f:
        json.dump({"columns": TILE_KINDS, "image": "hub_tiles.png", "imageheight": TILE,
                   "imagewidth": TILE * TILE_KINDS, "margin": 0, "spacing": 0, "name": "hub",
                   "tilecount": TILE_KINDS, "tilewidth": TILE, "tileheight": TILE, "type": "tileset",
                   "version": "1.10", "tiledversion": "1.10.2"}, f, indent=1)


# --- HUB landmark art -------------------------------------------------------------------------
# One image per landmark in assets/sprites/hub/, sized for that landmark. Each image stands on
# the bottom edge of the landmark's footprint, centred on it (see HubSession.cpp). The camera
# looks north from above, so a building shows its front on the side of the HUB it faces.
ART_DIR = "assets/sprites/hub"
INK = (42, 34, 40, 255)
# Every doorway uses this colour and nothing else does, so a test can tell which way a
# building faces.
DOOR = (58, 36, 44)
GOLD = (242, 196, 74)
RED, CREAM = (192, 62, 56), (246, 234, 208)


def shade(c, d):
    return tuple(max(0, min(255, v + d)) for v in c[:3])


class Canvas:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.px = [[(0, 0, 0, 0)] * w for _ in range(h)]

    def put(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[y][x] = c if len(c) == 4 else c + (255,)

    def rect(self, x, y, w, h, c):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                self.put(xx, yy, c)

    def block(self, x, y, w, h, c):
        """A filled block with a dark outline, lit from the left."""
        self.rect(x - 1, y - 1, w + 2, h + 2, INK)
        self.rect(x, y, w, h, c)
        self.rect(x, y, 2, h, shade(c, 24))
        self.rect(x + w - 3, y, 3, h, shade(c, -28))
        self.rect(x, y, w, 1, shade(c, 34))

    def paint(self, fn):
        """fn(x, y) gives a colour for the pixel, or None to leave it alone."""
        for y in range(self.h):
            for x in range(self.w):
                c = fn(x + .5, y + .5)
                if c:
                    self.put(x, y, c)

    def poly(self, pts, c):
        """Fills a polygon; c is a colour or a function of (x, y)."""
        def inside(x, y):
            hit = False
            for (ax, ay), (bx, by) in zip(pts, pts[1:] + pts[:1]):
                if (ay > y) != (by > y) and x < ax + (y - ay) * (bx - ax) / (by - ay):
                    hit = not hit
            return hit
        self.paint(lambda x, y: (c(x, y) if callable(c) else c) if inside(x, y) else None)

    def line(self, x0, y0, x1, y1, c, t=1):
        n = max(abs(x1 - x0), abs(y1 - y0), 1)
        for i in range(n + 1):
            self.rect(round(x0 + (x1 - x0) * i / n), round(y0 + (y1 - y0) * i / n), t, t, c)

    def trim_top(self):
        """Drops the empty rows above the picture, so its size is what it can hide."""
        while not any(p[3] for p in self.px[0]):
            del self.px[0]
            self.h -= 1

    def outline(self):
        """A one pixel ink line around the whole silhouette."""
        edge = [(x, y) for y in range(self.h) for x in range(self.w) if not self.px[y][x][3]
                and any(0 <= x + dx < self.w and 0 <= y + dy < self.h
                        and self.px[y + dy][x + dx][3]
                        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))]
        for x, y in edge:
            self.put(x, y, INK)


def art_colosseum():
    """An amphitheatre seen from the south: three tiers of arches and the great gate."""
    a = Canvas(368, 216)
    cx, cy, rx, ry = 184.0, 68.0, 176.0, 42.0
    stone, trim = (204, 176, 134), (228, 206, 166)

    def arc(x):
        return math.sqrt(max(0.0, 1.0 - ((x - cx) / rx) ** 2))

    def bowl(x, y):  # the rim, the seating rings and the sand
        d = math.hypot((x - cx) / rx, (y - cy) / ry)
        if d > 1.0:
            return None
        if d > .90:
            joint = int(math.degrees(math.atan2(y - cy, (x - cx) * ry / rx)) % 9) == 0
            return shade(trim, -40) if joint else trim
        if d > .46:
            ring = int((d - .46) / .088)
            c = (168, 140, 108) if ring % 2 else (138, 112, 92)
            angle = math.degrees(math.atan2(y - cy, x - cx)) % 30
            return shade(c, 36) if angle < 2.5 else shade(c, -18 if y < cy else 0)  # aisles
        if d > .42:
            return (96, 74, 66)
        grain = (int(x) * 7 + int(y) * 13) % 23 == 0
        return (196, 160, 104) if grain else (220, 188, 128)

    a.paint(bowl)

    def wall(x, y):  # the curved outer wall under the front half of the rim
        if abs(x - cx) > rx:
            return None
        top, bottom = cy + ry * arc(x), 198.0 + 16.0 * arc(x)
        if not top <= y <= bottom:
            return None
        light = int(18 - 42 * (x - cx + rx) / (2 * rx))
        v = (y - top) / (bottom - top)
        for edge in (0.0, .30, .60):  # a cornice over each tier
            if edge <= v < edge + .05:
                return shade(trim, light)
            if edge + .05 <= v < edge + .075:
                return shade(stone, light - 50)
        if v > .95:
            return shade((150, 128, 104), light)
        theta = math.degrees(math.acos(max(-1.0, min(1.0, (cx - x) / rx))))
        u = (theta % 12.0) / 12.0  # equal angles: arches narrow towards the edges
        for t0, t1, half in ((.095, .28, .24), (.40, .575, .28), (.70, .95, .33)):
            spring = t0 + (t1 - t0) * .4
            if t0 <= v <= t1:
                du = abs(u - .5) / half
                lift = 0.0 if v >= spring else (spring - v) / (spring - t0)
                if du <= 1 and du * du + lift * lift <= 1:
                    return shade((92, 66, 62), light // 2)
                if du <= 1.3 and (du / 1.3) ** 2 + lift * lift / 1.5 <= 1:
                    return shade(trim, light - 8)
        if u < .10 or u > .90:  # pilasters between the arches
            return shade(stone, light + 14)
        course = int(y - top) % 9 == 0
        return shade(stone, light - (16 if course else 0))

    a.paint(wall)

    # Banners hang between the arches; pennants fly from the rim.
    for x in (62, 114, 246, 298):
        top = int(cy + ry * arc(x)) + 8
        a.block(x - 6, top, 12, 46, RED)
        a.rect(x - 6, top, 12, 3, GOLD)
        a.rect(x - 2, top + 16, 4, 8, GOLD)
        a.poly([(x - 6, top + 46), (x, top + 40), (x + 6, top + 46), (x + 6, top + 52),
                (x, top + 46), (x - 6, top + 52)], shade(RED, -20))
    for x in (16, 68, 130, 238, 300, 352):
        base = int(cy - ry * arc(x)) + 2
        a.rect(x, base - 24, 2, 26, INK)
        d = 1 if x > cx else -1
        a.poly([(x + 1, base - 24), (x + 1 + 15 * d, base - 19), (x + 1, base - 14)], RED)

    # The great gate, standing proud of the wall in the middle of the south face.
    gx = int(cx)
    a.block(gx - 42, 108, 84, 107, shade(stone, 10))
    for y in range(120, 214, 10):
        a.rect(gx - 41, y, 82, 1, shade(stone, -24))
    a.poly([(gx - 50, 108), (gx, 80), (gx + 50, 108)], trim)
    a.poly([(gx - 34, 104), (gx, 86), (gx + 34, 104)], (170, 140, 108))
    for dy in range(-6, 7):  # a gold laurel boss
        half = int(math.sqrt(36 - dy * dy))
        a.rect(gx - half, 97 + dy, 2 * half + 1, 1, GOLD)
    a.rect(gx - 2, 94, 5, 7, shade(GOLD, -60))
    a.block(gx - 48, 108, 96, 7, trim)
    a.paint(lambda x, y: trim if 126 <= y <= 156 and 27 < math.hypot(x - cx, y - 156) <= 33
            else None)
    a.paint(lambda x, y: DOOR if (abs(x - cx) < 27 and
            (156 <= y <= 214 or (y < 156 and math.hypot(x - cx, y - 156) <= 27))) else None)
    for x in range(gx - 20, gx + 24, 10):  # raised portcullis
        a.rect(x, 134, 2, 30, (168, 140, 88))
        a.rect(x, 164, 2, 3, GOLD)
    a.rect(gx - 25, 146, 50, 2, (168, 140, 88))
    a.block(gx - 4, 122, 8, 10, GOLD)  # keystone
    for x in (gx - 40, gx + 30):  # columns beside the gate
        a.block(x, 122, 10, 90, trim)
        a.rect(x + 3, 126, 1, 82, shade(trim, -40))
        a.rect(x + 6, 126, 1, 82, shade(trim, -40))
        a.block(x - 2, 116, 14, 6, trim)
        a.block(x - 2, 208, 14, 6, trim)
    a.outline()
    return a


def art_shop():
    """The Item Shop faces west: its door, window, awning and sign are all on that side."""
    a = Canvas(128, 192)
    wood = (176, 124, 78)
    # The west wall runs up the screen. v is how far up the wall (ground to eaves) and u how
    # far along it from the north end to the south.
    base_x, rise_x, rise_y, north, run = 16.0, 46.0, 18.0, 82.0, 106.0

    def wall_point(u, v):
        return (base_x + rise_x * v, north + run * u - rise_y * v)

    def quad(u0, u1, v0, v1, c):
        a.poly([wall_point(u0, v0), wall_point(u1, v0), wall_point(u1, v1),
                wall_point(u0, v1)], c)

    quad(0, 1, 0, 1, lambda x, y: shade(wood, 14 if int(x) % 7 else -30))
    quad(0, 1, 0, .07, (132, 128, 122))  # stone footing
    quad(.42, .70, 0, .66, shade(wood, -74))  # door frame
    quad(.45, .67, 0, .60, DOOR)
    quad(.63, .65, .26, .34, GOLD)
    for u0, u1 in ((.10, .34), (.77, .95)):  # lit windows
        quad(u0, u1, .18, .60, shade(wood, -74))
        quad(u0 + .025, u1 - .025, .23, .55, (252, 222, 132))
        quad((u0 + u1) / 2 - .01, (u0 + u1) / 2 + .01, .23, .55, shade(wood, -74))
        quad(u0, u1, .12, .18, (106, 148, 80))  # window box

    # South gable end: plain planks, so it does not read as a second shop front.
    a.poly([wall_point(1, 0), (112, 188), (112, 160), wall_point(1, 1)],
           lambda x, y: shade(wood, -30 if int(y) % 7 else -58))
    a.block(82, 170, 12, 10, shade(wood, -74))  # shutters
    a.rect(87, 170, 2, 10, shade(wood, -30))
    a.block(100, 174, 10, 14, (150, 104, 62))  # barrel
    a.rect(100, 178, 10, 2, (80, 76, 80))

    # Tiled roof with a ridge running north to south, and the gable under it.
    tile = (158, 72, 62)
    a.poly([(88, 142), (116, 164), (62, 170)], shade(wood, -8))
    a.poly([(58, 64), (88, 38), (88, 142), (58, 170)],
           lambda x, y: shade(tile, 16 if int(y + (x - 58) * .8) % 9 > 1 else -30))
    a.poly([(88, 38), (120, 64), (120, 168), (88, 142)],
           lambda x, y: shade(tile, -20 if int(y - (x - 88) * .8) % 9 > 1 else -55))
    a.line(58, 170, 88, 142, CREAM, 3)
    a.line(88, 142, 118, 166, CREAM, 3)
    a.rect(86, 38, 4, 104, shade(tile, 46))
    a.block(100, 48, 12, 22, (150, 140, 134))  # chimney
    a.block(98, 44, 16, 5, (116, 106, 108))
    a.rect(84, 154, 8, 8, GOLD)

    # Striped awning above the door, then the hanging coin sign.
    for i in range(10):
        u0, u1 = .36 + i * .04, .36 + (i + 1) * .04
        c = RED if i % 2 == 0 else CREAM
        (x0, y0), (x1, y1) = wall_point(u0, 1.0), wall_point(u1, 1.0)
        (x2, y2), (x3, y3) = wall_point(u1, .70), wall_point(u0, .70)
        a.poly([(x0, y0), (x1, y1), (x2, y2 + 4), (x3, y3 + 4)], c)
        a.poly([(x3, y3 + 4), (x2, y2 + 4), (x2, y2 + 8), (x3, y3 + 8)], shade(c, -50))
    a.rect(4, 62, 30, 3, INK)  # bracket
    a.rect(8, 65, 1, 6, INK)
    a.rect(23, 65, 1, 6, INK)
    a.block(3, 71, 27, 24, shade(wood, -20))
    for dy in range(-8, 9):
        half = int(math.sqrt(72 - dy * dy)) if dy * dy <= 72 else 0
        a.rect(16 - half, 83 + dy, 2 * half + 1, 1, GOLD)
    a.rect(14, 79, 4, 9, (176, 124, 40))
    a.outline()
    return a


def art_ancient():
    """The open-air Ancient Shrine: a walled platform entered from the north, the far side of
    the picture, through an open gate."""
    a = Canvas(176, 160)
    stone, dark, rune = (132, 132, 156), (88, 86, 112), (174, 134, 255)

    def floor(x, y):
        if not (8 <= x <= 168 and 68 <= y <= 158):
            return None
        d = math.hypot((x - 88) / 58.0, (y - 112) / 34.0)
        if .90 < d <= 1.0 or .62 < d <= .68:
            return rune
        if d <= .62 and (abs((x - 88) / 36 + (y - 112) / 21) % 1 < .07
                         or abs((x - 88) / 36 - (y - 112) / 21) % 1 < .07):
            return (148, 122, 214)
        joint = int(y) % 15 == 0 or int(x + 12 * (int(y) // 15)) % 24 == 0
        return (104, 104, 128) if joint else (156, 156, 180)

    a.paint(floor)
    for i, c in enumerate(((190, 190, 208), (170, 170, 192), (150, 150, 174))):  # steps
        a.block(62 + i * 4, 62 + i * 7, 52 - i * 8, 6, c)

    # The gate: two posts and a lintel with nothing under it, so you see straight in.
    for x in (50, 116):
        a.block(x, 40, 10, 36, dark)
        a.rect(x + 3, 50, 4, 4, rune)
        a.rect(x + 3, 60, 4, 4, rune)
    a.block(42, 34, 92, 7, stone)
    a.block(52, 27, 72, 4, dark)
    a.rect(84, 29, 8, 14, rune)

    # Side walls and the closed southern wall.
    for x in (8, 160):
        a.block(x, 70, 8, 78, stone)
        for y in range(82, 140, 16):
            a.rect(x + 1, y, 6, 2, dark)
        a.block(x - 2, 56, 12, 16, dark)  # lamp posts at the northern corners
        a.rect(x + 1, 60, 6, 6, (150, 210, 255))
    a.block(8, 140, 160, 18, stone)
    for x in range(28, 156, 22):
        a.rect(x, 141, 2, 16, dark)
    a.rect(8, 147, 160, 2, shade(stone, 30))

    for x in (2, 156):  # obelisks
        a.block(x + 2, 92, 14, 62, dark)
        a.poly([(x + 2, 92), (x + 9, 74), (x + 16, 92)], stone)
        a.block(x, 152, 18, 6, stone)
        for y in (104, 120, 136):
            a.rect(x + 7, y, 4, 7, rune)

    # Altar and the floating crystal; HubSession makes the crystal breathe.
    a.block(70, 130, 36, 12, dark)
    a.block(76, 122, 24, 8, stone)
    a.poly([(88, 86), (99, 102), (88, 118), (77, 102)], rune)
    a.poly([(88, 86), (88, 118), (77, 102)], (208, 182, 255))
    a.rect(84, 95, 3, 8, (244, 236, 255))
    a.outline()
    return a


def art_boat():
    """A sailing boat moored at the end of the pier, her bow towards the town."""
    a = Canvas(112, 128)
    hull = (128, 80, 48)
    a.poly([(8, 90), (86, 90), (108, 98), (92, 120), (76, 126), (22, 126), (8, 112)],
           lambda x, y: shade(hull, -18 if int(y) % 6 == 0 else (8 if y < 108 else -26)))
    a.poly([(10, 82), (84, 82), (102, 94), (10, 94)],
           lambda x, y: (176, 128, 82) if int(y) % 4 else (138, 96, 60))  # deck
    a.line(8, 93, 86, 93, GOLD, 2)
    a.line(86, 93, 107, 98, GOLD, 2)
    a.block(14, 70, 24, 18, (150, 104, 62))  # cabin
    a.rect(19, 75, 6, 7, (252, 222, 132))
    a.rect(29, 75, 6, 7, (252, 222, 132))
    a.block(12, 66, 28, 4, shade(RED, -20))
    for x in (28, 46, 64):
        a.rect(x - 1, 103, 10, 10, INK)
        a.rect(x, 104, 8, 8, GOLD)
        a.rect(x + 2, 106, 4, 4, (96, 160, 190))
    a.block(58, 6, 4, 82, (92, 60, 40))  # mast
    a.rect(30, 16, 60, 3, (92, 60, 40))
    a.rect(34, 68, 54, 3, (92, 60, 40))
    a.paint(lambda x, y: (shade(CREAM, -34) if int(x) % 13 == 0 else
                          RED if 38 <= y <= 46 else shade(CREAM, -int(max(0, x - 70))))
            if 19 <= y <= 67 and 33 + (y - 19) * .1 <= x <=
            87 + 13 * math.sin((y - 19) / 48 * math.pi) else None)
    a.poly([(58, 6), (34, 10), (58, 15)], RED)  # pennant
    a.line(88, 18, 106, 97, (214, 196, 160))  # forestay
    a.line(98, 96, 111, 88, (92, 60, 40), 3)  # bowsprit
    a.outline()
    return a


def art_monument():
    """The town's centrepiece: the first map piece on a stepped plinth."""
    a = Canvas(80, 96)
    stone = (164, 160, 154)
    a.block(9, 82, 62, 12, shade(stone, -22))
    a.block(15, 72, 50, 10, stone)
    a.block(23, 54, 34, 18, shade(stone, 14))
    a.rect(30, 59, 20, 8, (112, 108, 108))
    a.rect(33, 62, 14, 2, GOLD)
    a.block(20, 50, 40, 4, stone)
    a.block(19, 14, 42, 34, (232, 208, 150))  # the parchment tablet
    a.block(16, 10, 48, 5, (132, 90, 56))
    a.block(16, 46, 48, 4, (132, 90, 56))
    for x, y in ((25, 22), (30, 26), (35, 31), (41, 33), (46, 36)):
        a.rect(x, y, 3, 2, (150, 90, 50))
    for d in range(-3, 4):  # X marks the spot
        a.rect(51 + d, 36 + d, 2, 2, RED)
        a.rect(51 + d, 36 - d, 2, 2, RED)
    for x in (11, 66):  # little urns on the steps
        a.block(x, 74, 5, 8, (176, 112, 78))
        a.rect(x, 71, 5, 3, (106, 148, 80))
    a.outline()
    return a


# --- Street furniture and houses ------------------------------------------------------------
WOOD, STONE, LEAF = (142, 98, 62), (164, 160, 154), (84, 134, 70)


def disc(a, cx, cy, r, c):
    a.paint(lambda x, y: c if math.hypot(x - cx, y - cy) <= r else None)


def art_house(roof):
    """A townhouse with its door and windows on the south side."""
    a = Canvas(104, 100)
    a.block(8, 52, 88, 46, (226, 208, 172))
    for x in (8, 36, 66, 93):  # timber frame
        a.rect(x, 52, 3, 46, WOOD)
    a.rect(8, 52, 88, 3, WOOD)
    a.block(44, 68, 18, 30, shade(WOOD, -30))
    a.rect(46, 70, 14, 28, DOOR)
    a.rect(57, 84, 2, 3, GOLD)
    for x in (15, 74):
        a.block(x, 66, 15, 14, (252, 222, 132))
        a.rect(x + 7, 66, 1, 14, shade(WOOD, -30))
        a.rect(x, 72, 15, 1, shade(WOOD, -30))
        a.rect(x - 1, 81, 17, 4, WOOD)
        for fx in range(x + 1, x + 15, 4):
            a.rect(fx, 79, 2, 2, RED)
    a.block(72, 6, 11, 24, (150, 140, 134))
    a.poly([(2, 56), (18, 14), (86, 14), (102, 56)],
           lambda x, y: shade(roof, -34) if int(y) % 7 == 0 or
           int(x + 5 * (int(y) // 7)) % 11 == 0 else shade(roof, int(14 - x / 5)))
    a.rect(18, 12, 69, 4, shade(roof, 40))
    a.rect(2, 56, 101, 3, shade(roof, -50))
    a.outline()
    return a


def art_lantern():
    """A street lamp. Its glass is dark until the time-of-day work lights it."""
    a = Canvas(16, 44)
    a.block(4, 39, 8, 4, shade(STONE, -30))
    a.block(7, 16, 2, 23, (70, 64, 76))
    a.block(4, 6, 8, 10, (150, 158, 170))
    a.rect(7, 7, 1, 9, (70, 64, 76))
    a.poly([(2, 6), (8, 1), (14, 6)], (70, 64, 76))
    a.outline()
    return a


def art_tree():
    a = Canvas(40, 52)
    a.block(17, 34, 6, 16, WOOD)
    disc(a, 20, 22, 17, shade(LEAF, -24))
    disc(a, 17, 18, 13, LEAF)
    disc(a, 15, 14, 7, shade(LEAF, 24))
    a.outline()
    return a


def art_fountain():
    a = Canvas(72, 64)
    a.paint(lambda x, y: STONE if ((x - 36) / 34) ** 2 + ((y - 46) / 16) ** 2 <= 1 else None)
    a.paint(lambda x, y: (86, 156, 186) if ((x - 36) / 28) ** 2 + ((y - 43) / 11) ** 2 <= 1
            else None)
    a.block(32, 18, 8, 26, shade(STONE, 12))
    a.block(24, 16, 24, 5, STONE)
    for d in (-1, 1):
        a.line(36, 10, 36 + 9 * d, 15, (190, 228, 240), 2)
        a.line(36 + 11 * d, 22, 36 + 17 * d, 40, (170, 214, 232), 2)
    a.rect(35, 6, 3, 10, (210, 240, 248))
    a.outline()
    return a


def art_stall():
    a = Canvas(64, 56)
    for x in (6, 54):
        a.block(x, 14, 4, 40, WOOD)
    a.block(4, 34, 56, 18, shade(WOOD, 18))
    for x, c in ((10, RED), (22, GOLD), (34, (130, 170, 80)), (46, (150, 110, 180))):
        for dx, dy in ((0, 0), (6, 0), (3, -4)):
            a.rect(x + dx, 30 + dy, 5, 5, c)
    for i in range(8):
        a.rect(i * 8, 6, 8, 14, RED if i % 2 == 0 else CREAM)
        a.rect(i * 8 + 2, 20, 4, 3, RED if i % 2 == 0 else CREAM)
    a.outline()
    return a


def art_bench():
    a = Canvas(40, 22)
    a.block(3, 3, 34, 6, WOOD)
    a.block(2, 12, 36, 4, shade(WOOD, 20))
    for x in (5, 32):
        a.block(x, 16, 3, 5, (70, 64, 76))
    a.outline()
    return a


def art_crates():
    a = Canvas(36, 34)
    for x, y in ((2, 17), (19, 17), (10, 2)):
        a.block(x, y, 14, 14, (166, 122, 76))
        a.line(x + 2, y + 2, x + 11, y + 11, shade(WOOD, -24), 2)
    a.outline()
    return a


def art_fence():
    a = Canvas(64, 20)
    for y in (7, 13):
        a.rect(0, y, 64, 3, shade(WOOD, 12))
    for x in range(2, 64, 12):
        a.block(x, 4, 4, 15, WOOD)
    a.outline()
    return a


def art_wall():
    a = Canvas(64, 28)
    a.block(1, 8, 62, 19, STONE)
    for y, off in ((14, 0), (20, 8)):
        a.rect(1, y, 62, 1, shade(STONE, -44))
        for x in range(10 + off, 62, 16):
            a.rect(x, y - 6, 1, 6, shade(STONE, -44))
    a.block(1, 4, 62, 4, shade(STONE, 26))
    a.outline()
    return a


def art_planter():
    a = Canvas(28, 26)
    a.block(3, 14, 22, 11, (176, 112, 78))
    disc(a, 9, 12, 6, LEAF)
    disc(a, 18, 11, 7, shade(LEAF, -18))
    for x, y, c in ((7, 9, CREAM), (17, 7, RED), (13, 13, GOLD)):
        a.rect(x, y, 3, 3, c)
    a.outline()
    return a


def prop_art():
    return {"house_red": art_house((164, 76, 66)), "house_teal": art_house((66, 118, 128)),
            "lantern": art_lantern(), "tree": art_tree(), "fountain": art_fountain(),
            "stall": art_stall(), "bench": art_bench(), "crates": art_crates(),
            "fence": art_fence(), "wall": art_wall(), "planter": art_planter()}


# The solid footprint of each prop (width, height), and where they stand: the middle of the
# footprint's bottom edge, in pixels.
PROP_SIZE = {"house_red": (96, 48), "house_teal": (96, 48), "lantern": (10, 8),
             "tree": (14, 10), "fountain": (68, 30), "stall": (60, 22), "bench": (36, 10),
             "crates": (32, 24), "fence": (64, 8), "wall": (64, 12), "planter": (22, 10)}
PROPS = {
    "house_red": ((304, 160),),
    "house_teal": ((880, 160),),
    "lantern": ((248, 280), (248, 432), (376, 280), (376, 432), (424, 264), (760, 264),
                (424, 476), (760, 476), (472, 260), (712, 260), (476, 468), (708, 468),
                (936, 280), (936, 448), (370, 184), (814, 184)),
    "tree": ((244, 104), (376, 104), (808, 104), (940, 104), (940, 200), (244, 208),
             (244, 500), (244, 632), (330, 632), (850, 632),
             (940, 632), (940, 520)),
    "fountain": ((360, 590),),
    "stall": ((864, 548),),
    "bench": ((288, 606), (250, 540), (712, 620), (472, 620), (360, 216), (824, 216)),
    "crates": ((244, 578), (940, 580)),
    "fence": ((352, 456), (864, 472), (928, 472)),
    "wall": ((256, 252), (256, 468), (384, 636), (800, 636)),
    "planter": ((262, 176), (346, 176), (838, 176), (922, 176), (420, 560), (764, 560)),
}


# --- What stays bright after dark -----------------------------------------------------------
# <name>_glow.png holds only those pixels: the game draws them over the darkened town.
def shades(c, lo, hi):
    return {shade(c, d): None for d in range(lo, hi + 1)}


def recolour(colours, to):
    return {c: to for c in colours}


WINDOW = (252, 222, 132)
RUNES = ((174, 134, 255), (208, 182, 255), (148, 122, 214), (150, 210, 255), (244, 236, 255))
GLASS = {shade((150, 158, 170), d) for d in (0, 24, -28, 34)}
# Source colour -> colour when lit.
GLOWS = {
    "colosseum": {**recolour(shades((92, 66, 62), -30, 30), (214, 130, 70)),  # arches
                  DOOR: (150, 84, 50)},                                      # the gate
    "shop": {WINDOW: WINDOW},
    "house_red": {WINDOW: WINDOW},
    "house_teal": {WINDOW: WINDOW},
    "boat": {WINDOW: WINDOW},
    "ancient": {c: c for c in RUNES},
    "lantern": recolour(GLASS, (255, 224, 150)),
}


def glow_pixels(art, colours):
    return [[colours[p[:3]] + (255,) if p[3] and p[:3] in colours else (0, 0, 0, 0)
             for p in row] for row in art.px]


def draw_order(objects):
    """The town's pictures back to front, as HubSession draws them: (name, x, y, art)."""
    return [(name, fx + fw // 2 - art.w // 2, fy + fh - art.h, art)
            for name, fx, fy, fw, fh, art in sorted(objects, key=lambda o: o[2] + o[4])]


def write_hub_art():
    """Writes every picture and returns them by name."""
    os.makedirs(ART_DIR, exist_ok=True)
    arts = {}
    for name, art in (("colosseum", art_colosseum()), ("shop", art_shop()),
                      ("ancient", art_ancient()), ("boat", art_boat()),
                      ("monument", art_monument()), *prop_art().items()):
        art.trim_top()
        write_png(f"{ART_DIR}/{name}.png", art.w, art.h, art.px)
        arts[name] = art
    return arts


def write_glows(arts, objects):
    placed = draw_order([(o["name"], o["x"], o["y"], o["width"], o["height"], arts[o["name"]])
                         for o in objects if o["name"] in arts])
    for name, colours in GLOWS.items():
        art = arts[name]
        px = glow_pixels(art, colours)
        spots = [i for i, p in enumerate(placed) if p[0] == name]
        if len(spots) == 1:  # a one-off building: cut out whatever stands in front of it
            _, x, y, _ = placed[spots[0]]
            for _, ox, oy, other in placed[spots[0] + 1:]:
                for row in range(max(y, oy), min(y + art.h, oy + other.h)):
                    for col in range(max(x, ox), min(x + art.w, ox + other.w)):
                        if other.px[row - oy][col - ox][3]:
                            px[row - y][col - x] = (0, 0, 0, 0)
        write_png(f"{ART_DIR}/{name}_glow.png", art.w, art.h, px)


def write_hub():
    write_hub_tiles()
    arts = write_hub_art()
    os.makedirs(HUB_DIR, exist_ok=True)
    ground = [[ROCK] * HUB_W for _ in range(HUB_H)]

    def fill(c0, r0, c1, r1, kind):
        """Paints the tiles from column c0 to c1 and row r0 to r1, both ends included."""
        for r in range(r0, r1 + 1):
            for c in range(c0, c1 + 1):
                ground[r][c] = kind

    # The town, enclosed by two tiles of mountain (columns 5-6 form the western wall).
    fill(7, 2, 29, 19, GRASS_T)
    for r in range(2, 20):
        for c in range(7, 30):
            if (c * 7 + r * 13) % 11 == 0:
                ground[r][c] = FLOWERS
            elif rnd(c // 2, r // 2, 3) > 60:
                ground[r][c] = MEADOW

    # The harbour beyond the western wall.
    fill(0, 2, 4, 19, WATER)
    # The rocky outcropping that shelters the pier.
    fill(2, 8, 4, 8, ROCK)
    fill(2, 13, 4, 13, ROCK)
    fill(3, 7, 4, 7, ROCK)
    fill(3, 14, 4, 14, ROCK)
    fill(4, 6, 4, 6, ROCK)
    fill(4, 15, 4, 15, ROCK)
    # The pier: a landing with an arm along each side of the boat.
    fill(4, 9, 4, 12, DOCK)
    fill(1, 9, 3, 9, DOCK)
    fill(1, 12, 3, 12, DOCK)

    fill(12, 2, 24, 7, PAVING)    # walkways around the Colosseum,
    fill(24, 8, 28, 13, PAVING)   # the shop
    fill(15, 14, 21, 18, PAVING)  # and the shrine
    for bed in ((13, 18, 14, 19), (22, 18, 23, 19), (7, 3, 7, 6), (29, 9, 29, 12)):
        fill(*bed, GARDEN)

    fill(13, 8, 23, 14, INLAY)    # the central square, framed,
    fill(14, 9, 22, 13, PLAZA)
    fill(16, 9, 20, 12, INLAY)    # with a second band around the monument
    fill(17, 10, 19, 11, PLAZA)

    fill(7, 10, 13, 11, ROAD)     # the high street, west to the port
    fill(7, 9, 7, 12, ROAD)
    fill(9, 5, 9, 9, ROAD)        # to the red house
    fill(27, 5, 27, 7, ROAD)      # to the teal house
    fill(9, 12, 9, 16, ROAD)      # south-west garden
    fill(10, 16, 14, 16, ROAD)
    fill(25, 14, 25, 16, ROAD)    # south-east market
    fill(22, 16, 24, 16, ROAD)
    fill(5, 9, 5, 12, ROAD)       # through the gap in the mountains
    fill(6, 9, 6, 12, STAIRS)

    fill(16, 7, 20, 7, ENTRANCE)   # doorsteps: the Colosseum gate,
    fill(24, 9, 24, 12, ENTRANCE)  # the shop front
    fill(16, 14, 20, 14, ENTRANCE)  # and the shrine gate

    # Surf where water meets rock, then peaks wherever a 2x2 block of rock is free.
    for r in range(HUB_H):
        for c in range(5):
            if ground[r][c] != WATER:
                continue
            if r > 0 and ground[r - 1][c] == ROCK:
                ground[r][c] = WATER_N
            elif r + 1 < HUB_H and ground[r + 1][c] == ROCK:
                ground[r][c] = WATER_S
            elif ground[r][c + 1] == ROCK:
                ground[r][c] = WATER_E
    for r in range(HUB_H - 1):
        for c in range(HUB_W - 1):
            block = ((r, c), (r, c + 1), (r + 1, c), (r + 1, c + 1))
            if all(ground[y][x] == ROCK for y, x in block):
                first = PEAK_A if rnd(c // 2, r // 2, 1) % 2 else PEAK_B
                for i, (y, x) in enumerate(block):
                    ground[y][x] = first + i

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
    # Which way each building's front looks: always in towards the middle of the town.
    faces = {"colosseum": "south", "shop": "west", "ancient": "north", "boat": "east"}
    for name, x, y, w, h in landmarks:
        props = {"faces": faces[name]} if name in faces else None
        add(rect_obj(0, name, "Landmark", px(x), px(y), px(w), px(h), props))
        if name not in ("boat", "monument"):  # show the ground a building stands on
            for r in range(HUB_H):
                for c in range(HUB_W):
                    if x <= c + .5 < x + w and y <= r + .5 < y + h:
                        ground[r][c] = FOUNDATION

    for kind, spots in PROPS.items():
        w, h = PROP_SIZE[kind]
        for x, base in spots:
            props = {"faces": "south"} if kind.startswith("house") else None
            add(rect_obj(0, kind, "Prop", x - w // 2, base - h, w, h, props))

    def layer(lid, name, solid, keep):
        return {"id": lid, "name": name, "type": "tilelayer", "x": 0, "y": 0,
                "width": HUB_W, "height": HUB_H, "opacity": 1, "visible": True,
                "properties": [{"name": "solid", "type": "bool", "value": solid}],
                "data": [g if keep(g) else 0 for row in ground for g in row]}

    write_glows(arts, objects)

    blocking = {WATER, WATER_N, WATER_E, WATER_S, ROCK, *range(PEAK_A, PEAK_B + 4)}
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
