#!/usr/bin/env python3
"""Generates the themed level select art for every island that has a painter below.

Run from the project root:  python3 tools/make_level_select_art.py
Standard library only.

An island's folder holds the same file names whatever its theme, so another island needs a
painter here and a "select" block in assets/data/themes.json, and no new game code. Sizes must
match src/ui/screens/LevelSelectScreen.cpp. The title is drawn from the name in worlds.json.
"""
import json
import math
import os
import sys

sys.dont_write_bytecode = True
from make_hub_art import GOLD, INK, Canvas, rnd, shade  # noqa: E402
from make_sample_content import write_png  # noqa: E402

PAPER, DRY = (245, 236, 208), (208, 202, 184)
CANE, CANE_DRY = (124, 160, 74), (158, 150, 122)
LEAF, DEEP = (86, 132, 60), (44, 78, 46)
CREAM = (255, 248, 226)
CARD_W, CARD_H = 108, 160
PIC = 92

# A 5x7 capital alphabet: the game itself only has an 8x8 debug font.
GLYPHS = {
    "A": "01110 10001 10001 11111 10001 10001 10001", "B": "11110 10001 10001 11110 10001 10001 11110",
    "C": "01110 10001 10000 10000 10000 10001 01110", "D": "11110 10001 10001 10001 10001 10001 11110",
    "E": "11111 10000 10000 11110 10000 10000 11111", "F": "11111 10000 10000 11110 10000 10000 10000",
    "G": "01110 10001 10000 10111 10001 10001 01110", "H": "10001 10001 10001 11111 10001 10001 10001",
    "I": "11111 00100 00100 00100 00100 00100 11111", "K": "10001 10010 10100 11000 10100 10010 10001",
    "L": "10000 10000 10000 10000 10000 10000 11111", "M": "10001 11011 10101 10101 10001 10001 10001",
    "N": "10001 11001 10101 10011 10001 10001 10001", "O": "01110 10001 10001 10001 10001 10001 01110",
    "R": "11110 10001 10001 11110 10100 10010 10001", "S": "01111 10000 10000 01110 00001 00001 11110",
    "T": "11111 00100 00100 00100 00100 00100 00100", "V": "10001 10001 10001 10001 10001 01010 00100",
    "W": "10001 10001 10001 10101 10101 10101 01010", " ": "000 000 000 000 000 000 000",
    "0": "01110 10001 10011 10101 11001 10001 01110", "1": "00100 01100 00100 00100 00100 00100 01110",
    "2": "01110 10001 00001 00010 00100 01000 11111", "3": "11110 00001 00001 01110 00001 00001 11110",
    "4": "00010 00110 01010 10010 11111 00010 00010", "5": "11111 10000 11110 00001 00001 10001 01110",
}


def text_width(s, k):
    return sum((len(GLYPHS[c].split()[0]) + 1) * k for c in s) - k


def lettering(a, s, cx, y, k, c, shadow=INK):
    """Capitals centred on cx, k pixels to the dot, with a drop shadow."""
    x = cx - text_width(s, k) // 2
    for ch in s:
        rows = GLYPHS[ch].split()
        for dx, colour in ((1, shadow), (0, c)):
            for j, row in enumerate(rows):
                for i, bit in enumerate(row):
                    if bit == "1":
                        a.rect(x + i * k + dx, y + j * k + dx, k, k, colour)
        x += (len(rows[0]) + 1) * k


def cane(a, x, y, length, thick, colour, upright):
    """One bamboo pole, lit from above or the left, with a node every 26 pixels."""
    for t in range(length):
        for u in range(thick):
            c = shade(colour, (34, 18, 0, 0, -18, -34)[u * 6 // thick])
            if t % 26 == 13:
                c = shade(colour, -52)
            elif t % 26 == 14:
                c = shade(colour, 40)
            a.put(x + u if upright else x + t, y + t if upright else y + u, c)


def leaf(a, x, y, dx, dy, c):
    nx, ny = -dy * .22, dx * .22
    mx, my = x + dx * .45, y + dy * .45
    a.poly([(x, y), (mx + nx, my + ny), (x + dx, y + dy), (mx - nx, my - ny)], c)


def lashing(a, x, y):
    a.rect(x, y, 10, 10, INK)
    for i in range(1, 9):
        for j in range(1, 9):
            a.put(x + i, y + j, (196, 160, 98) if (i + j) % 3 else (138, 106, 64))


def paper(a, x, y, w, h, c):
    for yy in range(y, y + h):
        for xx in range(x, x + w):
            n = rnd(xx, yy, 3)
            a.put(xx, yy, shade(c, -9 if n > 90 else 6 if n < 7 else 0))


def framed(w, h, fill, colour, thick):
    """A paper sheet held in a lashed bamboo frame."""
    a = Canvas(w, h)
    a.rect(0, 0, w, h, INK)
    paper(a, 1, 1, w - 2, h - 2, fill)
    cane(a, 1, 1, h - 2, thick, colour, True)
    cane(a, w - 1 - thick, 1, h - 2, thick, colour, True)
    cane(a, 1, 1, w - 2, thick, colour, False)
    cane(a, 1, h - 1 - thick, w - 2, thick, colour, False)
    return a


# --- the card frames ------------------------------------------------------------------------
def card(fill, colour, sprig):
    a = framed(CARD_W, CARD_H, fill, colour, 6)
    for x in (0, CARD_W - 10):
        for y in (0, CARD_H - 10):
            lashing(a, x, y)
    for dx, dy in ((11, -3), (10, 6), (3, 10)):
        leaf(a, 6, CARD_H - 9, dx, -dy - 4, sprig)
        leaf(a, CARD_W - 7, CARD_H - 9, -dx, -dy - 4, sprig)
    return a


def select_frame():
    """White leaves and a rim around a card: the game tints it for each state."""
    a = Canvas(CARD_W + 12, CARD_H + 12)
    w, h = a.w, a.h
    for x, y, rw, rh in ((2, 2, w - 4, 4), (2, h - 6, w - 4, 4), (2, 2, 4, h - 4), (w - 6, 2, 4, h - 4)):
        a.rect(x, y, rw, rh, (255, 255, 255))
    for x, sx in ((3, 1), (w - 4, -1)):
        for y, sy in ((3, 1), (h - 4, -1)):
            leaf(a, x, y, 22 * sx, 8 * sy, (255, 255, 255))
            leaf(a, x, y, 8 * sx, 22 * sy, (235, 235, 235))
    return a


# --- the five pictures ----------------------------------------------------------------------
def grove(seed):
    """Sky, mist and far stalks behind every picture, in the same daylight."""
    a = Canvas(PIC, PIC)
    for y in range(PIC):
        a.rect(0, y, PIC, 1, (176 + y * 2 // 3, 212 + y // 4, 200 + y // 12))
    for i in range(7):
        x = 3 + i * 14 + rnd(i, seed, 1) % 7
        c = (140, 178, 146) if i % 2 else (158, 192, 160)
        a.rect(x, 0, 3, PIC, c)
        for y in range(rnd(i, seed, 2) % 20, PIC, 22):
            a.rect(x - 1, y, 5, 1, shade(c, -24))
            leaf(a, x + 3, y, 9, -4, c)
    return a


def ground(a, x, y, w):
    a.rect(x, y, w, PIC - y, (126, 92, 62))
    for yy in range(y + 5, PIC):
        for xx in range(x, x + w):
            if rnd(xx // 3, yy // 3, 7) > 74:
                a.put(xx, yy, (104, 74, 52))
    a.rect(x, y, w, 4, (110, 160, 70))
    for xx in range(x, x + w, 4):
        a.rect(xx + 1, y - 2, 1, 2, (110, 160, 70))


def stalk(a, x, thick=8):
    cane(a, x, 0, PIC, thick, CANE, True)
    for y in (12, 40):
        leaf(a, x + thick - 1, y, 14, -7, LEAF)
        leaf(a, x, y + 9, -13, -5, DEEP)


def pic_steps():
    a = grove(1)
    a.rect(0, 74, PIC, 18, (90, 148, 168))
    for i in range(10):
        a.rect(4 + i * 9, 78 + i % 3 * 4, 5, 1, (190, 226, 228))
    ground(a, 0, 62, 24)
    ground(a, 68, 54, 24)
    for x, y in ((31, 68), (48, 63)):
        a.block(x, y, 11, 6, (170, 166, 156))
    for t in range(1, 12):  # the way across
        u = t / 12
        a.rect(round(16 + 62 * u), round(56 - 6 * u - 80 * u * (1 - u)), 2, 2, CREAM)
    stalk(a, 3, 6)
    return a


def pic_sword():
    a = grove(2)
    ground(a, 0, 72, PIC)
    a.block(32, 62, 28, 14, (150, 108, 68))  # the stump
    a.rect(34, 63, 24, 3, (204, 170, 112))
    a.poly([(42, 26), (50, 26), (50, 60), (46, 66), (42, 60)], (214, 224, 232))
    a.rect(45, 28, 2, 32, (158, 176, 190))
    a.block(35, 22, 22, 4, GOLD)
    a.block(43, 10, 6, 11, (122, 66, 48))
    a.block(42, 6, 8, 3, GOLD)
    for x, y in ((26, 30), (66, 22), (62, 46)):
        a.rect(x, y - 3, 1, 7, CREAM)
        a.rect(x - 3, y, 7, 1, CREAM)
    stalk(a, 4)
    stalk(a, 80)
    return a


def pic_boomerang():
    a = grove(3)
    ground(a, 0, 74, PIC)
    for t in range(0, 40, 3):  # its flight
        u = t / 40 * math.pi * 1.5
        a.rect(round(42 + 28 * math.cos(u + 1.4)), round(44 + 24 * math.sin(u + 1.4)), 2, 2, CREAM)
    a.poly([(30, 18), (64, 26), (72, 56), (62, 54), (55, 35), (31, 28)], INK)
    a.poly([(32, 20), (62, 28), (69, 53), (64, 52), (57, 33), (33, 26)], (204, 138, 66))
    a.line(36, 23, 48, 26, (246, 214, 140), 2)
    a.line(62, 38, 65, 46, (246, 214, 140), 2)
    a.block(14, 62, 12, 12, (150, 146, 140))  # the lever it can reach
    a.line(20, 62, 27, 50, (120, 88, 56), 3)
    a.block(26, 47, 5, 5, (200, 74, 60))
    stalk(a, 82)
    return a


def pic_boots():
    a = grove(4)
    for x, w, top in ((0, 24, 18), (66, 26, 6)):  # walls to kick between
        ground(a, x, top, w)
    for x, y in ((28, 74), (44, 62)):
        a.block(x, y, 16, 4, (176, 140, 92))
        a.line(x + 5, y + 1, x + 8, y + 4, INK)
    for x, y in ((31, 36), (47, 30)):
        a.block(x, y, 8, 11, (176, 82, 62))
        a.block(x, y + 10, 13, 5, (176, 82, 62))
        a.rect(x, y + 2, 8, 2, GOLD)
        a.rect(x, y + 14, 13, 2, (92, 52, 40))
    for x, y in ((30, 56), (48, 50)):
        for i in range(3):
            a.rect(x + i * 4, y + i % 2 * 3, 2, 5, CREAM)
    return a


def pic_gate():
    a = grove(5)
    ground(a, 0, 74, PIC)
    a.rect(30, 40, 32, 36, (58, 94, 66))  # the deeper forest behind the gate
    for x in (34, 43, 55):
        a.rect(x, 40, 3, 36, (82, 124, 82))
    a.poly([(38, 74), (54, 74), (66, 92), (26, 92)], (206, 184, 140))
    for x in (20, 62):
        a.block(x, 30, 10, 46, (158, 74, 54))
        a.block(x - 2, 72, 14, 4, (130, 126, 122))
    a.block(12, 34, 68, 5, (158, 74, 54))
    a.poly([(4, 24), (16, 26), (46, 14), (76, 26), (88, 24), (80, 32), (12, 32)], INK)
    a.poly([(8, 26), (17, 27), (46, 17), (75, 27), (84, 26), (78, 30), (14, 30)], (70, 104, 76))
    for x in (33, 53):
        a.rect(x + 2, 39, 1, 5, INK)
        a.block(x, 44, 6, 8, (244, 190, 90))
    stalk(a, 1, 6)
    stalk(a, 85, 6)
    return a


PICTURES = (pic_steps, pic_sword, pic_boomerang, pic_boots, pic_gate)


# --- words and small pieces -----------------------------------------------------------------
def badge(number):
    a = framed(PIC, 17, DEEP, CANE, 2)
    lettering(a, "LEVEL %02d" % number, PIC // 2, 5, 1, CREAM)
    return a


def status(word, colour):
    a = Canvas(PIC, 18)
    a.poly([(0, 0), (PIC, 0), (PIC - 7, 9), (PIC, 18), (0, 18), (7, 9)], INK)
    a.poly([(2, 1), (PIC - 2, 1), (PIC - 9, 9), (PIC - 2, 17), (2, 17), (9, 9)], colour)
    lettering(a, word, PIC // 2, 2, 2, CREAM)
    return a


def lock():
    a = Canvas(28, 34)
    a.paint(lambda x, y: INK if 5 <= math.hypot(x - 14, y - 13) <= 11 and y < 15 else None)
    a.paint(lambda x, y: (186, 178, 150) if 6.5 <= math.hypot(x - 14, y - 13) <= 9.5 and y < 15 else None)
    a.block(3, 15, 22, 17, (174, 140, 84))
    a.rect(12, 20, 4, 4, INK)
    a.rect(13, 23, 2, 5, INK)
    return a


def seal():
    a = Canvas(24, 24)
    a.paint(lambda x, y: INK if math.hypot(x - 12, y - 12) <= 11.5 else None)
    a.paint(lambda x, y: (184, 58, 46) if math.hypot(x - 12, y - 12) <= 10 else None)
    a.line(6, 12, 10, 16, CREAM, 2)
    a.line(10, 16, 17, 8, CREAM, 2)
    return a


def title(name):
    a = framed(400, 48, DEEP, CANE, 5)
    for x in (0, 390):
        lashing(a, x, 0)
        lashing(a, x, 38)
    words = name.upper()
    if text_width(words, 2) > 344:
        raise SystemExit("title too long for its card: " + name)
    lettering(a, words, 200, 17, 2, CREAM)
    for x, sx in ((14, 1), (385, -1)):
        for dx, dy in ((14, -12), (16, 2), (10, 12)):
            leaf(a, x, 24, dx * sx, dy, (134, 180, 82))
    return a


def plate():
    """Stretched sideways by the game: its ends stay, only the middle grows."""
    a = framed(64, 24, PAPER, CANE, 3)
    for x in (4, 56):
        a.rect(x, 1, 4, 22, (138, 106, 64))
        a.rect(x + 1, 1, 2, 22, (196, 160, 98))
    return a


ISLANDS = {"bamboo_forest": ("assets/ui/bamboo", PICTURES)}


def main():
    with open("assets/data/worlds.json") as f:
        names = {w["id"]: w["name"] for w in json.load(f)["worlds"]}
    for world, (out, pictures) in ISLANDS.items():
        os.makedirs(out, exist_ok=True)
        art = {"title": title(names[world]), "card": card(PAPER, CANE, LEAF),
               "card_locked": card(DRY, CANE_DRY, (150, 140, 104)), "select": select_frame(),
               "plate": plate(), "lock": lock(), "seal": seal(),
               "status_new": status("NEW", (196, 116, 40)), "status_done": status("DONE", (70, 122, 56)),
               "status_locked": status("LOCKED", (112, 104, 90)), "status_soon": status("SOON", (78, 112, 130))}
        for n, paint in enumerate(pictures, 1):
            art["level_%d" % n] = paint()
            art["badge_%d" % n] = badge(n)
        for name, canvas in art.items():
            write_png(os.path.join(out, name + ".png"), canvas.w, canvas.h, canvas.px)


if __name__ == "__main__":
    main()
