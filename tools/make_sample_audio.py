#!/usr/bin/env python3
"""Generates placeholder sound effects and music loops (standard library only).

Run from the project root:  python3 tools/make_sample_audio.py
Replace any file under assets/audio/ with real audio at any time.
"""
import math
import os
import random
import struct
import wave

RATE = 22050
random.seed(7)
SFX_DIR = "assets/audio/sfx"
MUSIC_DIR = "assets/audio/music"


def synth(freq, dur, shape="square", vol=0.4, slide=0.0, decay=3.0):
    """One tone. `slide` is the relative pitch change over the duration."""
    n = int(RATE * dur)
    out, phase = [], 0.0
    for i in range(n):
        t = i / RATE
        phase += freq * (1.0 + slide * t / dur) / RATE
        p = phase % 1.0
        if shape == "square":
            s = 1.0 if p < 0.5 else -1.0
        elif shape == "saw":
            s = 2.0 * p - 1.0
        elif shape == "tri":
            s = 4.0 * abs(p - 0.5) - 1.0
        elif shape == "noise":
            s = random.uniform(-1.0, 1.0)
        else:
            s = math.sin(2.0 * math.pi * p)
        env = math.exp(-decay * t / dur) * min(1.0, i / (RATE * 0.003))
        out.append(s * vol * env)
    return out


def seq(*parts):
    out = []
    for p in parts:
        out += p
    return out


def mix(*tracks):
    n = max(len(t) for t in tracks)
    return [sum(t[i] for t in tracks if i < len(t)) for i in range(n)]


def midi(n):
    return 440.0 * 2.0 ** ((n - 69) / 12.0)


def arp(notes, step, shape="tri", vol=0.35, decay=4.0):
    return seq(*[synth(midi(n), step, shape, vol, decay=decay) for n in notes])


def save(path, samples):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(
            struct.pack("<h", int(max(-1.0, min(1.0, s)) * 32767)) for s in samples))


def sfx():
    return {
        "jump": synth(300, 0.18, "square", 0.3, slide=1.2, decay=4),
        "doubleJump": synth(450, 0.18, "square", 0.3, slide=1.4, decay=4),
        "land": mix(synth(0, 0.10, "noise", 0.35, decay=8), synth(80, 0.10, "sine", 0.5, slide=-0.3)),
        "swordSwing": synth(0, 0.14, "noise", 0.3, decay=5),
        "hit": mix(synth(0, 0.08, "noise", 0.4, decay=7), synth(180, 0.10, "square", 0.3, slide=-0.5)),
        "clink": mix(synth(1800, 0.12, "tri", 0.4, decay=9), synth(2700, 0.10, "sine", 0.25, decay=10)),
        "enemyDie": synth(400, 0.30, "saw", 0.3, slide=-0.8),
        "enemyShoot": synth(700, 0.12, "square", 0.25, slide=-0.5),
        "projectileBreak": mix(synth(0, 0.06, "noise", 0.3, decay=8), synth(900, 0.06, "tri", 0.3)),
        "throw": mix(synth(500, 0.20, "tri", 0.3, slide=0.6), synth(0, 0.20, "noise", 0.12, decay=3)),
        "catch": seq(synth(800, 0.06, "square", 0.25), synth(1200, 0.08, "square", 0.25)),
        "hurt": synth(220, 0.25, "saw", 0.4, slide=-0.5),
        "death": synth(300, 0.70, "saw", 0.4, slide=-0.9, decay=2),
        "coin": seq(synth(988, 0.07, "square", 0.25), synth(1319, 0.18, "square", 0.25, decay=4)),
        "abilityUnlock": arp([72, 76, 79, 84, 88], 0.11, "tri", 0.4, 3),
        "checkpoint": arp([79, 84, 88], 0.10, "tri", 0.35, 3),
        "switchOn": seq(synth(200, 0.08, "square", 0.3), synth(400, 0.14, "square", 0.3)),
        "gateOpen": mix(synth(0, 0.6, "noise", 0.2, decay=2), synth(55, 0.6, "saw", 0.3, slide=0.5, decay=2)),
        "wallBreak": mix(synth(0, 0.30, "noise", 0.45, decay=5), synth(100, 0.25, "saw", 0.3, slide=-0.6)),
        "secretFound": arp([76, 79, 83, 88], 0.12, "sine", 0.4, 3),
        "bossRoar": mix(synth(70, 1.0, "saw", 0.45, slide=0.5, decay=1.5), synth(0, 1.0, "noise", 0.15, decay=2)),
        "bossLand": mix(synth(50, 0.4, "sine", 0.7, slide=-0.4, decay=4), synth(0, 0.3, "noise", 0.3, decay=6)),
        "bossWallHit": mix(synth(0, 0.25, "noise", 0.4, decay=6), synth(80, 0.25, "sine", 0.6, decay=4)),
        "bossSpike": synth(0, 0.06, "noise", 0.25, decay=10),
        "bossDeath": synth(200, 1.6, "saw", 0.45, slide=-0.9, decay=1.5),
        "bossDefeated": arp([72, 76, 79, 84, 79, 84, 88, 91], 0.14, "tri", 0.4, 2),
        "levelComplete": arp([72, 79, 84, 88], 0.14, "tri", 0.4, 2),
        "menuMove": synth(660, 0.04, "square", 0.2),
        "menuSelect": seq(synth(880, 0.05, "square", 0.22), synth(1320, 0.08, "square", 0.22)),
        "menuBack": synth(440, 0.07, "square", 0.2, slide=-0.3),
    }


def track(melody, bass, bpm, lead="tri", lead_vol=0.3, bass_vol=0.3):
    """Step sequencer on eighth notes: lists of MIDI notes (0 = rest). Loops cleanly."""
    step = 60.0 / bpm / 2.0
    def render(notes, shape, vol, decay):
        return seq(*[synth(midi(n), step, shape, vol, decay=decay) if n else [0.0] * int(RATE * step)
                     for n in notes])
    return mix(render(melody, lead, lead_vol, 3.0), render(bass, "tri", bass_vol, 2.0))


def music():
    # A minor pentatonic: A C D E G
    bamboo_m = [69, 0, 72, 0, 74, 72, 69, 0,  76, 0, 74, 72, 69, 0, 0, 0,
                67, 0, 69, 0, 72, 74, 72, 0,  69, 0, 67, 0, 64, 0, 0, 0]
    bamboo_b = [45, 0, 0, 0, 45, 0, 52, 0,  43, 0, 0, 0, 43, 0, 50, 0] * 2
    menu_m = [64, 0, 0, 0, 67, 0, 0, 0,  69, 0, 0, 0, 67, 0, 0, 0] * 2
    menu_b = [40, 0, 0, 0, 0, 0, 0, 0,  45, 0, 0, 0, 0, 0, 0, 0] * 2
    boss_m = [69, 69, 0, 72, 69, 0, 76, 0,  74, 74, 0, 72, 70, 0, 69, 0] * 2
    boss_b = [33, 33, 45, 33, 33, 45, 33, 45,  34, 34, 46, 34, 34, 46, 34, 46] * 2
    return {
        "bamboo_forest": track(bamboo_m, bamboo_b, 96),
        "menu": track(menu_m, menu_b, 72, "sine", 0.35),
        "boss": track(boss_m, boss_b, 150, "square", 0.22, 0.38),
    }


def extra_sfx():
    """Added after the music, and free of noise, so the random stream above never shifts."""
    return {
        "step": synth(150, 0.06, "tri", 0.45, slide=-0.5, decay=6),
        "sail": mix(arp([60, 67, 72, 76], 0.09, "tri", 0.3),
                    synth(110, 0.36, "sine", 0.25, slide=0.3, decay=2)),
        "equip": arp([79, 86], 0.06, "square", 0.22),
    }


if __name__ == "__main__":
    for name, samples in sfx().items():
        save(f"{SFX_DIR}/{name}.wav", samples)
    for name, samples in music().items():
        save(f"{MUSIC_DIR}/{name}.wav", samples)
    for name, samples in extra_sfx().items():
        save(f"{SFX_DIR}/{name}.wav", samples)
    print("Wrote placeholder audio under assets/audio/")