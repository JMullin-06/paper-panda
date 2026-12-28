#!/usr/bin/env python3
"""Draws the panda's sprite sheet (assets/sprites/panda.png) and its animation table.

One row of 32x32 frames, facing right, feet on the bottom row. Run from the repository root."""

import json
import os
import struct
import zlib

F = 32
EDGE = (38, 28, 34, 255)
WHITE = (246, 241, 230, 255)
SHADE = (208, 200, 192, 255)
BLACK = (52, 44, 54, 255)
BAND = (206, 52, 52, 255)
BAND_D = (146, 30, 42, 255)
TUNIC = (44, 128, 128, 255)
TUNIC_D = (30, 90, 98, 255)
GOLD = (238, 190, 70, 255)
BLADE = (228, 236, 244, 255)
GRIP = (116, 74, 42, 255)
EYE = (255, 255, 255, 255)
PINK = (222, 138, 142, 255)


class Frame:
    def __init__(self):
        self.px = [[None] * F for _ in range(F)]

    def rect(self, x, y, w, h, c):
        for j in range(y, y + h):
            for i in range(x, x + w):
                if 0 <= i < F and 0 <= j < F:
                    self.px[j][i] = c

    def oval(self, x, y, w, h, c):
        cx, cy = x + w / 2, y + h / 2
        for j in range(y, y + h):
            for i in range(x, x + w):
                if ((i + .5 - cx) / (w / 2)) ** 2 + ((j + .5 - cy) / (h / 2)) ** 2 <= 1.02:
                    self.rect(i, j, 1, 1, c)

    def line(self, x0, y0, x1, y1, c, t=1):
        n = max(abs(x1 - x0), abs(y1 - y0), 1)
        for k in range(n + 1):
            self.rect(round(x0 + (x1 - x0) * k / n), round(y0 + (y1 - y0) * k / n), t, t, c)

    def outline(self):
        edge = []
        for j in range(F):
            for i in range(F):
                if self.px[j][i] is None and any(
                        0 <= i + a < F and 0 <= j + b < F and self.px[j + b][i + a] not in (None, EDGE)
                        for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                    edge.append((i, j))
        for i, j in edge:
            self.px[j][i] = EDGE


def panda(bob=0, lean=0, legs=((0, 0), (0, 0)), hand=(21, 22), back=(10, 22), band=0,
          eyes="open", sword=None):
    """`legs` and the hands are offsets/positions; `sword` is the tip of a blade from the hand."""
    f = Frame()
    y = bob
    # headband tails stream out behind the head
    for k, (dy, c) in enumerate(((0, BAND), (3, BAND_D))):
        f.line(9 + lean, 7 + y + dy, 2 + lean, 8 + y + dy + band + k, c, 2)
    # back arm, then legs
    f.line(13 + lean, 19 + y, back[0], back[1] + y, BLACK, 3)
    for i, (dx, lift) in enumerate(legs):
        x = (10, 17)[i] + dx
        top = 24 + y
        f.rect(x, top, 4, max(2, 30 - top - lift), BLACK)
        f.rect(x, 29 - lift, 6, 2, BLACK)
    # body: white belly behind an open tunic with a gold sash
    f.oval(9 + lean, 16 + y, 14, 11, TUNIC)
    f.rect(10 + lean, 22 + y, 12, 4, TUNIC_D)
    f.line(18 + lean, 17 + y, 15 + lean, 21 + y, WHITE, 2)
    f.rect(10 + lean, 22 + y, 13, 2, GOLD)
    f.rect(12 + lean, 24 + y, 2, 3, GOLD)
    # head
    h = lean * 2
    f.oval(8 + h, 1 + y, 6, 6, BLACK)    # ears
    f.oval(21 + h, 1 + y, 6, 6, BLACK)
    f.rect(10 + h, 3 + y, 2, 2, PINK)
    f.rect(23 + h, 3 + y, 2, 2, PINK)
    f.oval(8 + h, 3 + y, 19, 15, WHITE)
    f.rect(11 + h, 15 + y, 12, 2, SHADE)
    f.rect(9 + h, 6 + y, 17, 3, BAND)    # headband with its knot
    f.rect(9 + h, 8 + y, 17, 1, BAND_D)
    f.rect(8 + h, 6 + y, 2, 4, BAND_D)
    f.rect(19 + h, 6 + y, 3, 2, GOLD)    # badge
    f.oval(14 + h, 9 + y, 6, 6, BLACK)   # eye patches
    f.oval(22 + h, 9 + y, 4, 6, BLACK)
    if eyes == "open":
        f.rect(17 + h, 10 + y, 2, 2, EYE)
        f.rect(23 + h, 10 + y, 2, 2, EYE)
    elif eyes == "hurt":
        for x in (16, 22):
            f.line(x + h, 10 + y, x + 2 + h, 12 + y, EYE)
            f.line(x + 2 + h, 10 + y, x + h, 12 + y, EYE)
    else:  # shut
        f.rect(16 + h, 12 + y, 3, 1, EYE)
        f.rect(22 + h, 12 + y, 3, 1, EYE)
    f.rect(21 + h, 13 + y, 3, 2, EDGE)   # nose
    f.rect(20 + h, 16 + y, 3, 1, EDGE)
    # front arm and paw, with the sword when swinging
    f.line(18 + lean, 19 + y, hand[0], hand[1] + y, BLACK, 3)
    if sword:
        tx, ty = sword
        f.line(hand[0] + 1, hand[1] + 1 + y, tx, ty + y, BLADE, 2)
        f.rect(hand[0], hand[1] + y - 1, 4, 4, GOLD)
    f.rect(hand[0], hand[1] + y, 3, 3, BLACK)
    f.outline()
    return f


def frames():
    """(animation name, fps, loop, list of frames), in sheet order."""
    idle = [panda(), panda(bob=1, band=1)]
    steps = [((-3, 0), (3, 2), 0), ((-1, 0), (1, 3), -1), ((2, 1), (-2, 0), 0),
             ((3, 2), (-3, 0), 0), ((1, 3), (-1, 0), -1), ((-2, 0), (2, 1), 0)]
    walk = [panda(bob=b, lean=1, legs=(l, r), band=(-2, -1, 0, 1, 0, -1)[i],
                  hand=(21 - l[0], 21), back=(10 + l[0], 21))
            for i, (l, r, b) in enumerate(steps)]
    jump = [panda(legs=((0, 4), (1, 2)), hand=(24, 16), back=(6, 17), band=3)]
    fall = [panda(legs=((-2, 1), (2, 3)), hand=(25, 15), back=(5, 14), band=-4)]
    hurt = [panda(lean=-1, legs=((-1, 0), (2, 2)), hand=(23, 14), back=(6, 15), eyes="hurt")]
    death = [panda(bob=4, lean=-2, legs=((-3, 4), (3, 4)), hand=(23, 21), back=(6, 21),
                   eyes="shut")]
    # Three swings: overhead chop, rising backhand, two-handed finisher.
    a1 = [panda(lean=-1, hand=(19, 11), sword=(10, 3)),
          panda(lean=1, legs=((-2, 0), (3, 0)), hand=(24, 19), sword=(31, 16)),
          panda(lean=1, legs=((-2, 0), (3, 0)), hand=(23, 23), sword=(30, 29))]
    a2 = [panda(lean=1, hand=(21, 24), sword=(29, 30)),
          panda(lean=1, legs=((-2, 0), (2, 0)), hand=(24, 17), sword=(31, 14)),
          panda(hand=(22, 12), sword=(28, 2))]
    a3 = [panda(bob=1, lean=-2, legs=((-2, 0), (2, 0)), hand=(10, 14), back=(8, 16),
                sword=(1, 8)),
          panda(lean=2, legs=((-3, 0), (4, 0)), hand=(24, 19), back=(21, 21), sword=(31, 19)),
          panda(bob=1, lean=2, legs=((-3, 0), (4, 0)), hand=(23, 22), back=(19, 23),
                sword=(31, 27))]
    throw = [panda(lean=-1, hand=(8, 15), back=(22, 20)),
             panda(lean=1, legs=((-2, 0), (3, 0)), hand=(27, 18), back=(7, 20))]
    crouch = [panda(bob=1, lean=1, legs=((-2, 0), (3, 0)), hand=(23, 23))]
    wall = [panda(lean=1, legs=((2, 4), (2, 1)), hand=(27, 13), back=(7, 20), band=-3)]
    return [("idle", 2, True, idle), ("walk", 10, True, walk), ("jump", 1, True, jump),
            ("fall", 1, True, fall), ("hurt", 1, True, hurt), ("death", 1, True, death),
            ("attack_1", 12, False, a1), ("attack_2", 12, False, a2),
            ("attack_3", 12, False, a3), ("throw", 10, False, throw),
            ("crouch", 1, True, crouch), ("wall_slide", 1, True, wall)]


def write_png(path, width, height, rows):
    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data
                + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF))

    raw = b"".join(b"\x00" + b"".join(bytes(p or (0, 0, 0, 0)) for p in row) for row in rows)
    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n"
                  + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
                  + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def walker(view, step):
    """The panda seen from the front ("down") or back ("up"), for walking the HUB. `step` is
    0 (standing), 1 or 2."""
    f = Frame()
    back = view == "up"
    bob = 0 if step == 0 else -1
    for i, x in enumerate((11, 17)):
        lift = 2 if step == i + 1 else 0
        f.rect(x, 25, 4, 5 - lift, BLACK)
        f.rect(x - 1, 29 - lift, 6, 2, BLACK)
    swing = (0, 1, -1)[step]
    f.line(9, 19 + bob, 7, 23 + bob + swing, BLACK, 3)
    f.line(21, 19 + bob, 23, 23 + bob - swing, BLACK, 3)
    f.oval(8, 16 + bob, 16, 11, TUNIC)
    f.rect(9, 22 + bob, 14, 4, TUNIC_D)
    if not back:
        f.line(13, 17 + bob, 16, 21 + bob, WHITE, 2)
        f.line(18, 17 + bob, 15, 21 + bob, WHITE, 2)
    f.rect(9, 22 + bob, 14, 2, GOLD)
    f.oval(5, 1 + bob, 7, 7, BLACK)    # ears
    f.oval(20, 1 + bob, 7, 7, BLACK)
    f.oval(6, 3 + bob, 20, 15, WHITE)
    f.rect(7, 6 + bob, 18, 3, BAND)
    f.rect(7, 8 + bob, 18, 1, BAND_D)
    if back:  # the knot and its two tails
        f.rect(14, 6 + bob, 4, 4, BAND_D)
        f.line(14, 10 + bob, 11 + swing, 16 + bob, BAND, 2)
        f.line(17, 10 + bob, 20 + swing, 16 + bob, BAND_D, 2)
    else:
        f.rect(15, 6 + bob, 2, 2, GOLD)
        f.oval(8, 9 + bob, 6, 6, BLACK)    # eye patches
        f.oval(18, 9 + bob, 6, 6, BLACK)
        f.rect(11, 11 + bob, 2, 2, EYE)
        f.rect(19, 11 + bob, 2, 2, EYE)
        f.rect(14, 13 + bob, 4, 2, EDGE)
        f.rect(15, 16 + bob, 2, 1, EDGE)
    f.outline()
    return f


def hub_frames():
    """Three frames each for down, up and side (facing right); standing first."""
    side = [panda(), panda(bob=-1, legs=((-2, 0), (3, 2))), panda(bob=-1, legs=((3, 2), (-2, 0)))]
    return [walker("down", i) for i in range(3)] + [walker("up", i) for i in range(3)] + side


def write_sheet(path, sheet):
    write_png(path, F * len(sheet), F,
              [[p for fr in sheet for p in fr.px[y]] for y in range(F)])


def main():
    sheet, table, first = [], {}, 0
    for name, fps, loop, group in frames():
        table[name] = {"first": first, "count": len(group), "fps": fps, "loop": loop}
        sheet += group
        first += len(group)
    table["sprint"] = dict(table["walk"], fps=16)
    os.makedirs("assets/sprites", exist_ok=True)
    write_sheet("assets/sprites/panda.png", sheet)
    write_sheet("assets/sprites/panda_hub.png", hub_frames())
    body = ",\n".join(f'    "{k}": {json.dumps(v)}' for k, v in table.items())
    with open("assets/data/panda_animations.json", "w") as out:
        out.write('{\n  "frameWidth": 32,\n  "frameHeight": 32,\n  "animations": {\n'
                  + body + "\n  }\n}\n")


if __name__ == "__main__":
    main()
