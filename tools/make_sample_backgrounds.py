#!/usr/bin/env python3
"""Generates placeholder parallax backgrounds (standard library only).

Run from the project root:  python3 tools/make_sample_backgrounds.py
Replace any PNG under assets/backgrounds/ with real art (keep the width tileable).
"""
import math
import os
import random
import struct
import zlib

W = 640
OUT = "assets/backgrounds"


class Canvas:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.px = bytearray(w * h * 4)  # RGBA, starts fully transparent

    def put(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            i = (y * self.w + x) * 4
            self.px[i:i + 4] = bytes(c)

    def rect(self, x, y, w, h, c):
        x0, x1 = max(0, x), min(self.w, x + w)
        if x1 <= x0:
            return
        row = bytes(c) * (x1 - x0)
        for yy in range(max(0, y), min(self.h, y + h)):
            i = (yy * self.w + x0) * 4
            self.px[i:i + (x1 - x0) * 4] = row

    def save(self, path):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        stride = self.w * 4
        raw = b"".join(b"\x00" + bytes(self.px[y * stride:(y + 1) * stride]) for y in range(self.h))

        def chunk(tag, data):
            body = struct.pack(">I", len(data)) + tag + data
            return body + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

        png = (b"\x89PNG\r\n\x1a\n"
               + chunk(b"IHDR", struct.pack(">IIBBBBB", self.w, self.h, 8, 6, 0, 0, 0))
               + chunk(b"IDAT", zlib.compress(raw))
               + chunk(b"IEND", b""))
        with open(path, "wb") as f:
            f.write(png)


def mountains():
    h = 420
    c = Canvas(W, h)

    def ridge(base, amp, seed, color):
        random.seed(seed)
        # Whole-number cycles over the width, so the ridge tiles seamlessly.
        waves = [(k, random.uniform(0.4, 1.0) / k, random.uniform(0, 6.28)) for k in (1, 2, 3, 5, 8)]
        for x in range(W):
            xq = (x // 6) * 6  # chunky steps: a paper-cut look
            height = base + amp * sum(a * math.sin(2 * math.pi * k * xq / W + p) for k, a, p in waves)
            top = int(h - height)
            c.rect(x, top, 1, h - top, color)

    ridge(190, 50, 1, (150, 176, 176, 255))
    ridge(125, 40, 2, (122, 152, 150, 255))
    ridge(70, 26, 3, (96, 130, 118, 255))
    return c


def mist():
    h = 300
    c = Canvas(W, h)
    for yc, phase in ((90, 0.0), (170, 2.0), (235, 4.0)):
        for y in range(max(0, yc - 44), min(h, yc + 44)):
            falloff = math.exp(-((y - yc) / 18.0) ** 2)
            for x in range(W):
                wave = 0.6 + 0.4 * math.sin(2 * math.pi * 3 * x / W + phase + y * 0.02)
                a = int(90 * falloff * wave)
                if a > 2:
                    c.put(x, y, (245, 245, 235, a))
    return c


def stalks(count, width, color, band, seed, h=480):
    random.seed(seed)
    c = Canvas(W, h)
    slots = sorted(random.sample(range(count * 2), count))
    for s in slots:
        x = int(s / (count * 2) * (W - width - 12)) + 6
        lean = random.choice((-2, -1, 0, 1, 2))
        for y in range(h):
            c.rect(x + int(lean * y / h), y, width, 1, color)
        y = random.randrange(20, 70)
        while y < h:
            xo = x + int(lean * y / h)
            c.rect(xo - 1, y, width + 2, 3, band)  # bamboo node
            side = random.choice((-1, 1))
            for i in range(10):  # a leaf stub
                c.rect(xo + (width + i if side > 0 else -i - 1), y - 1 - i // 2, 1, 2, band)
            y += random.randrange(55, 95)
    return c


def foreground():
    # Low plants only. The layer is anchored to the bottom of the level and must stay shorter
    # than the two-tile (64 px) ground, so it never covers the player or anything above the floor.
    h = 52
    c = Canvas(W, h)
    dark, mid = (38, 62, 46, 255), (54, 86, 60, 255)
    random.seed(5)
    for _ in range(26):  # tufts of grass, with room between them
        x = random.randrange(W)
        for blade in range(random.randrange(3, 7)):
            length = random.randrange(14, h - 2)
            lean = random.uniform(-0.35, 0.35)
            color = dark if blade % 2 else mid
            for k in range(length):
                width = max(1, 4 - k * 4 // length)
                c.rect((x + blade * 4 + int(lean * k)) % W, h - 1 - k, width, 1, color)
    return c


def paper():
    random.seed(11)
    c = Canvas(128, 128)
    for y in range(128):
        for x in range(128):
            r = random.random()
            if r < 0.10:
                c.put(x, y, (70, 50, 35, random.randrange(10, 40)))
            elif r < 0.16:
                c.put(x, y, (255, 250, 235, random.randrange(10, 40)))
    return c


if __name__ == "__main__":
    mountains().save(f"{OUT}/bamboo/mountains.png")
    mist().save(f"{OUT}/bamboo/mist.png")
    stalks(10, 7, (92, 128, 96, 255), (62, 94, 70, 255), 21).save(f"{OUT}/bamboo/stalks_far.png")
    stalks(7, 12, (60, 96, 70, 255), (38, 64, 46, 255), 22).save(f"{OUT}/bamboo/stalks_near.png")
    foreground().save(f"{OUT}/bamboo/foreground.png")
    paper().save(f"{OUT}/paper_grain.png")
    print("Wrote placeholder backgrounds under assets/backgrounds/")