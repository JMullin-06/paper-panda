#!/usr/bin/env python3
"""Generates the login and create-account pages, with their paper cards.

Run from the project root:  python3 tools/make_login_art.py
Standard library only. The card positions match AccountScreen.cpp and web/shell.css.
"""
import sys

sys.dont_write_bytecode = True
from make_hub_art import CREAM, GOLD, INK, RED, Canvas, rnd, shade  # noqa: E402
from make_sample_content import write_png  # noqa: E402

OUT = "assets/ui"
BAMBOO = (104, 148, 88)
WHITE = (246, 242, 232)

# 5x7 letters, only those in the title.
FONT = {
    "P": ("####.", "#...#", "#...#", "####.", "#....", "#....", "#...."),
    "A": (".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"),
    "E": ("#####", "#....", "#....", "####.", "#....", "#....", "#####"),
    "R": ("####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"),
    "N": ("#...#", "##..#", "##..#", "#.#.#", "#..##", "#..##", "#...#"),
    "D": ("####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."),
    " ": (".....",) * 7,
}


def disc(a, cx, cy, r, c):
    for y in range(cy - r, cy + r + 1):
        for x in range(cx - r, cx + r + 1):
            if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                a.put(x, y, c)


def title(a, text, y, s):
    x = 320 - (len(text) * 6 - 1) * s // 2
    for i, letter in enumerate(text):
        for row, line in enumerate(FONT[letter]):
            for col, dot in enumerate(line):
                if dot == "#":
                    px, py = x + (i * 6 + col) * s, y + row * s
                    a.rect(px + 2, py + 2, s, s, INK)
                    a.rect(px, py, s, s, CREAM)


def scenery():
    a = Canvas(640, 360)
    for y in range(360):
        a.rect(0, y, 640, 1, (132 + y // 4, 176 - y // 14, 206 - y // 6))
    for apex, top, half in ((60, 90, 150), (260, 150, 170), (500, 100, 170), (630, 140, 90)):
        a.poly([(apex - half, 330), (apex, top), (apex + half, 330)], (116, 112, 132))
        a.poly([(apex - 26, top + 32), (apex, top), (apex + 26, top + 32)], (232, 232, 240))
    a.rect(0, 322, 640, 38, (92, 126, 76))
    for x in (8, 34, 58, 576, 604, 628):  # bamboo down both sides
        top = 20 + rnd(x, 1, 7) % 60
        a.block(x, top, 8, 360 - top, BAMBOO)
        for y in range(top + 30, 350, 42):
            a.rect(x - 1, y, 10, 3, shade(BAMBOO, -35))
            side = 1 if (x + y) % 2 else -1
            a.poly([(x + 4, y), (x + 4 + side * 22, y - 12), (x + 4 + side * 12, y + 3)], shade(BAMBOO, 18))
    title(a, "PAPER PANDA", 14, 5)
    return a


def card(a, x, y, w, h, paper, trim):
    a.rect(x + 5, y + 6, w, h, (58, 62, 78))  # shadow
    a.block(x, y, w, h, paper)
    for px in range(x + 1, x + w - 1):
        for py in range(y + 1, y + h - 1):
            if rnd(px, py, 11) % 23 == 0:
                a.put(px, py, shade(paper, -9))
    a.rect(x + 5, y + 5, w - 10, 2, trim)
    a.rect(x + 5, y + h - 7, w - 10, 2, trim)
    a.rect(x + w // 2 - 22, y - 5, 44, 10, (222, 206, 160))  # tape


def panda(a, cx, cy):
    for dx in (-22, 22):
        disc(a, cx + dx, cy - 22, 11, INK)
    disc(a, cx, cy, 30, INK)
    disc(a, cx, cy, 28, WHITE)
    for dx in (-11, 11):
        disc(a, cx + dx, cy - 4, 8, INK)
        disc(a, cx + dx, cy - 5, 2, WHITE)
    disc(a, cx, cy + 10, 4, INK)
    a.rect(cx - 6, cy + 18, 12, 2, INK)


def login_page():
    a = scenery()
    card(a, 90, 80, 260, 244, CREAM, GOLD)
    card(a, 385, 80, 160, 190, (244, 214, 176), RED)
    panda(a, 465, 152)
    return a


def register_page():
    a = scenery()
    card(a, 180, 62, 280, 284, CREAM, RED)
    return a


if __name__ == "__main__":
    for name, page in (("login_page", login_page()), ("register_page", register_page())):
        write_png(f"{OUT}/{name}.png", page.w, page.h, page.px)
        print("wrote", f"{OUT}/{name}.png")
