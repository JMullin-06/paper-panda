#!/usr/bin/env python3
"""Generates the menu art: for each place a page backdrop, a panel crest and a panel pillar.

Run from the project root:  python3 tools/make_menu_art.py
Standard library only.

A page's middle (x 104..536) is covered by the menu card, so the detail goes at the sides.
A pillar is 32x240: the game keeps its top and bottom 40 rows and takes the rest from the
middle, to fit whatever height the panel is.
"""
import math
import os
import sys

sys.dont_write_bytecode = True
from make_hub_art import CREAM, DOOR, GOLD, INK, RED, Canvas, art_boat, rnd, shade  # noqa: E402
from make_sample_content import write_png  # noqa: E402

OUT = "assets/ui"
LAMP = (255, 214, 128)


def disc(a, cx, cy, r, c):
    for y in range(int(cy - r), int(cy + r) + 1):
        for x in range(int(cx - r), int(cx + r) + 1):
            if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                a.put(x, y, c)


def bricks(a, x0, y0, w, h, c, bw=24, bh=12):
    for y in range(y0, y0 + h):
        row = (y - y0) // bh
        for x in range(x0, x0 + w):
            u = x + (bw // 2) * (row % 2)
            joint = (y - y0) % bh == 0 or u % bw == 0
            a.put(x, y, shade(c, -30) if joint else shade(c, rnd(u // bw, row, 3) % 15 - 7))


def lantern(a, x, y):
    a.block(x + 3, y + 10, 2, 30, (70, 64, 76))
    a.block(x, y, 8, 10, LAMP)
    a.poly([(x - 2, y), (x + 4, y - 6), (x + 10, y)], (70, 64, 76))


def banner(a, x, y, h, c):
    a.block(x, y, 16, h, c)
    a.rect(x, y, 16, 4, GOLD)
    disc(a, x + 8, y + 18, 4, GOLD)
    a.poly([(x, y + h), (x + 8, y + h - 8), (x + 16, y + h), (x + 16, y + h + 8),
            (x + 8, y + h), (x, y + h + 8)], shade(c, -20))


def crystal(a, x, y, s, c):
    a.poly([(x, y - 2 * s), (x + s, y), (x, y + 2 * s), (x - s, y)], c)
    a.poly([(x, y - 2 * s), (x, y + 2 * s), (x - s, y)], shade(c, 40))


def sides(draw):
    """Runs draw(x0, mirrored) for the left and right margins of a page."""
    draw(0, False)
    draw(536, True)


# --- HUB: rooftops under the mountains ------------------------------------------------------
def hub_page():
    a = Canvas(640, 360)
    for y in range(360):
        a.rect(0, y, 640, 1, (150 + y // 5, 186 - y // 12, 214 - y // 5))
    for apex, top, half in ((40, 70, 110), (190, 110, 120), (450, 100, 130), (600, 60, 110)):
        a.poly([(apex - half, 250), (apex, top), (apex + half, 250)], (112, 104, 124))
        a.poly([(apex - 22, top + 30), (apex, top), (apex + 22, top + 30)], (230, 230, 238))
    bricks(a, 0, 296, 640, 64, (176, 120, 92))

    def town(x0, mirrored):
        for x, y, w, roof in ((x0 + 6, 220, 52, (164, 76, 66)), (x0 + 52, 244, 48, (66, 118, 128))):
            a.block(x, y, w, 296 - y, (226, 208, 172))
            a.poly([(x - 6, y), (x + w // 2, y - 30), (x + w + 6, y)], roof)
            for wx in (x + 8, x + w - 18):
                a.block(wx, y + 14, 10, 12, LAMP)
            a.block(x + w // 2 - 6, 272, 12, 24, DOOR)
        lantern(a, x0 + (14 if mirrored else 82), 300)

    sides(town)
    return a


def hub_crest():
    a = Canvas(392, 48)
    for apex, top in ((130, 14), (196, 2), (262, 14)):  # the range around the town
        a.poly([(apex - 52, 47), (apex, top), (apex + 52, 47)], (112, 104, 124))
        a.poly([(apex - 11, top + 10), (apex, top), (apex + 11, top + 10)], (232, 232, 238))
    for x, y, roof in ((110, 30, (164, 76, 66)), (146, 26, (66, 118, 128)),
                       (222, 26, (164, 76, 66)), (258, 30, (66, 118, 128))):
        a.block(x, y + 6, 24, 47 - y - 6, (226, 208, 172))
        a.poly([(x - 3, y + 6), (x + 12, y - 5), (x + 27, y + 6)], roof)
        a.rect(x + 9, y + 11, 6, 6, LAMP)
    a.block(180, 24, 32, 22, (204, 176, 134))  # the Colosseum in the middle
    for x in (183, 193, 203):
        a.rect(x, 30, 6, 16, DOOR)
    a.block(176, 20, 40, 4, (228, 206, 166))
    a.outline()
    return a


def hub_side():
    a = Canvas(32, 240)
    bricks(a, 8, 16, 16, 216, (164, 160, 154), 16, 10)
    a.block(4, 228, 24, 10, (130, 126, 124))
    a.block(5, 14, 22, 5, (130, 126, 124))
    a.block(12, 4, 8, 9, LAMP)
    a.poly([(8, 4), (16, 0), (24, 4)], (70, 64, 76))
    a.outline()
    return a


# --- Item Shop: plank walls, stocked shelves and the awning --------------------------------
WOOD = (150, 102, 62)


def shop_page():
    a = Canvas(640, 360)
    for x in range(640):
        a.rect(x, 0, 1, 360, shade(WOOD, -40 if x % 22 == 0 else rnd(x // 22, 1, 2) % 17 - 8))

    def shelves(x0, mirrored):
        for row, y in enumerate((100, 170, 240, 310)):
            a.block(x0 + 6, y, 92, 7, shade(WOOD, 30))
            for i in range(4):
                x, k = x0 + 12 + i * 22, (i + row + mirrored) % 4
                if k == 0:  # potion
                    disc(a, x + 7, y - 9, 8, (96, 160, 190))
                    a.block(x + 4, y - 22, 6, 6, (200, 180, 150))
                elif k == 1:  # jar
                    a.block(x, y - 20, 14, 19, (188, 214, 204))
                    a.block(x + 1, y - 25, 12, 4, RED)
                elif k == 2:  # coins
                    for j in range(4):
                        a.block(x, y - 5 - j * 6, 14, 4, GOLD)
                else:  # parcel
                    a.block(x, y - 16, 15, 15, (206, 168, 116))
                    a.rect(x + 6, y - 16, 3, 15, RED)

    sides(shelves)
    # The awning across the top. An odd number of stripes, with the middle one on the middle of
    # the screen, so both sides match (the two end stripes are cut in half).
    for i in range(33):
        c = RED if i % 2 == 0 else CREAM
        a.rect(i * 20 - 10, 0, 20, 26, c)
        disc(a, i * 20, 26, 9, c)
    return a


def shop_crest():
    a = Canvas(392, 48)
    for i in range(15):  # odd: red at both ends and under the middle of the sign
        c = RED if i % 2 == 0 else CREAM
        a.rect(46 + i * 20, 26, 20, 14, c)
        disc(a, 56 + i * 20, 38, 9, c)
    a.block(46, 22, 300, 5, WOOD)
    a.block(172, 3, 48, 30, shade(WOOD, -10))
    disc(a, 196, 18, 12, GOLD)
    a.rect(193, 11, 6, 15, (176, 124, 40))
    a.outline()
    return a


def shop_side():
    a = Canvas(32, 240)
    a.block(9, 4, 14, 232, WOOD)
    for y in range(20, 224, 24):
        a.rect(10, y, 12, 2, shade(WOOD, -36))
    a.block(6, 2, 20, 8, shade(WOOD, 30))
    a.block(6, 230, 20, 8, shade(WOOD, 30))
    disc(a, 16, 26, 7, GOLD)
    a.outline()
    return a


# --- Colosseum: sandstone arches and banners -----------------------------------------------
STONE, TRIM = (204, 176, 134), (228, 206, 166)


def colosseum_page():
    a = Canvas(640, 360)
    bricks(a, 0, 0, 640, 360, STONE, 40, 16)

    def arches(x0, mirrored):
        for y in (24, 136, 248):
            a.block(x0 + 2, y + 92, 100, 8, TRIM)
            for x in (x0 + 10, x0 + 58):
                disc(a, x + 18, y + 28, 21, TRIM)
                a.rect(x - 3, y + 28, 43, 64, TRIM)
                disc(a, x + 18, y + 28, 17, DOOR)
                a.rect(x + 1, y + 28, 35, 64, DOOR)
        banner(a, x0 + 44, 40, 150, RED)

    sides(arches)
    a.block(0, 0, 640, 12, TRIM)
    return a


def colosseum_crest():
    a = Canvas(392, 48)
    a.block(70, 38, 252, 8, TRIM)
    a.poly([(96, 38), (196, 2), (296, 38)], TRIM)
    a.poly([(128, 34), (196, 10), (264, 34)], (170, 140, 108))
    disc(a, 196, 25, 8, GOLD)
    disc(a, 196, 25, 4, shade(GOLD, -70))
    for side in (-1, 1):  # laurel
        for i in range(6):
            disc(a, 196 + side * (14 + i * 7), 27 + i, 3, (106, 148, 80))
    for x in (74, 312):
        a.rect(x, 12, 2, 26, INK)
        a.poly([(x + 2, 12), (x + 18, 17), (x + 2, 22)], RED)
    a.outline()
    return a


def colosseum_side():
    a = Canvas(32, 240)
    a.block(8, 12, 16, 220, TRIM)
    for x in (12, 16, 20):
        a.rect(x, 18, 1, 208, shade(TRIM, -44))
    for y in (2, 230):
        a.block(3, y, 26, 7, STONE)
    a.block(5, 10, 22, 4, TRIM)
    banner(a, 8, 20, 44, RED)
    a.outline()
    return a


# --- Ancient Shrine: a starry violet night, runes and crystals -----------------------------
RUNE, DARK, SLATE = (174, 134, 255), (88, 86, 112), (132, 132, 156)


def shrine_page():
    a = Canvas(640, 360)
    for y in range(360):
        a.rect(0, y, 640, 1, (22 + y // 12, 12 + y // 14, 54 + y // 6))
    for i in range(260):
        x, y = (i * 137 + i * i * 7) % 640, (i * 91 + i * i * 3) % 300
        a.put(x, y, (220, 210, 255) if i % 5 else (150, 210, 255))

    def stones(x0, mirrored):
        for x, top in ((x0 + 8, 150), (x0 + 74, 190)):
            a.block(x, top, 22, 300 - top, DARK)
            a.poly([(x, top), (x + 11, top - 26), (x + 22, top)], SLATE)
            for y in range(top + 14, 290, 30):
                a.rect(x + 8, y, 6, 12, RUNE)
                a.rect(x + 5, y + 4, 12, 3, RUNE)
        crystal(a, x0 + 52, 96, 14, RUNE)
        crystal(a, x0 + 24, 56, 6, (150, 210, 255))
        crystal(a, x0 + 82, 130, 5, (150, 210, 255))
        a.block(x0 + 2, 300, 100, 10, SLATE)

    sides(stones)
    bricks(a, 0, 312, 640, 48, DARK)
    return a


def shrine_crest():
    a = Canvas(392, 56)
    for r, c in ((34, RUNE), (26, (92, 148, 232))):  # the rune arch
        for i in range(0, 181, 2):
            a.rect(196 + round(math.cos(math.radians(i)) * r * 2.4) - 1,
                   52 - round(math.sin(math.radians(i)) * r), 3, 3, c)
    crystal(a, 196, 26, 11, RUNE)
    for x in (120, 272):
        crystal(a, x, 40, 6, (150, 210, 255))
    a.block(96, 50, 200, 4, SLATE)
    a.outline()
    return a


def shrine_side():
    a = Canvas(32, 240)
    a.block(9, 22, 14, 210, DARK)
    a.block(5, 232, 22, 6, SLATE)
    a.block(6, 20, 20, 5, SLATE)
    for y in range(34, 220, 22):
        a.rect(14, y, 4, 9, RUNE)
        a.rect(12, y + 3, 8, 2, RUNE)
    crystal(a, 16, 10, 5, RUNE)
    a.outline()
    return a


# --- Boat: the harbour, the pier and the moored boat ----------------------------------------
PIER_WOOD, PIER_ROPE = (136, 96, 60), (214, 190, 140)


def mooring_post(a, x, y, h):
    a.block(x, y, 10, h, PIER_WOOD)
    a.block(x - 2, y - 4, 14, 4, shade(PIER_WOOD, 24))
    for k in (8, 12, 16):
        a.rect(x, y + k, 10, 2, PIER_ROPE)


def boat_page():
    a = Canvas(640, 360)
    for y in range(180):
        a.rect(0, y, 640, 1, (164 + y // 5, 200 + y // 9, 220 - y // 12))
    for apex, top, half in ((30, 108, 90), (600, 96, 100), (330, 130, 120)):
        a.poly([(apex - half, 180), (apex, top), (apex + half, 180)], (108, 112, 138))
    for y in range(180, 360):
        a.rect(0, y, 640, 1, (58, 122 - (y - 180) // 5, 158 - (y - 180) // 4))
    for y in range(190, 356, 11):
        for x in range((y * 7) % 37, 640, 46):
            a.rect(x, y, 12, 1, (150, 198, 214))
    for x in range(0, 100, 14):  # the pier on the left
        a.block(x, 262, 12, 20, shade(PIER_WOOD, -(x % 3) * 6))
    for x in (8, 46, 80):
        mooring_post(a, x, 250, 70)
    lantern(a, 22, 214)
    boat = art_boat()  # the same boat that waits at the end of the HUB's pier
    for y in range(128):
        for x in range(112):
            if boat.px[y][x][3]:
                a.put(540 + x, 176 + y, boat.px[y][x])
    for x in range(536, 640, 24):
        a.rect(x, 303, 14, 2, (222, 236, 240))
    return a


def boat_crest():
    a = Canvas(40, 24)
    for i in range(0, 360, 45):
        c, s = math.cos(math.radians(i)), math.sin(math.radians(i))
        a.line(20, 11, 20 + round(c * 11), 11 + round(s * 11), PIER_WOOD, 2)
    a.paint(lambda x, y: GOLD if 6 <= math.hypot(x - 21, y - 12) < 8.5
            or math.hypot(x - 21, y - 12) < 2.5 else None)
    a.outline()
    return a


def boat_side():
    a = Canvas(32, 240)
    mooring_post(a, 11, 10, 222)
    for y in range(40, 220, 36):
        a.line(11, y, 20, y + 12, PIER_ROPE, 2)
    a.block(5, 232, 22, 6, shade(PIER_WOOD, -30))
    a.outline()
    return a


ART = {
    "hub": (hub_page, hub_crest, hub_side),
    "shop": (shop_page, shop_crest, shop_side),
    "colosseum": (colosseum_page, colosseum_crest, colosseum_side),
    "shrine": (shrine_page, shrine_crest, shrine_side),
    "boat": (boat_page, boat_crest, boat_side),
}


def write_menu_art():
    os.makedirs(OUT, exist_ok=True)
    for name, makers in ART.items():
        for part, make in zip(("page", "crest", "side"), makers):
            art = make()
            write_png(f"{OUT}/{name}_{part}.png", art.w, art.h, art.px)


if __name__ == "__main__":
    write_menu_art()
    print("Wrote the menu art under assets/ui/")
