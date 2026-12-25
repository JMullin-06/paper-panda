# Phase 3: polish Island 1

Covers roadmap section 5. Phases 1 and 2 are complete. One patch per task, in order.

## Status

| Task | Summary | Status |
|---|---|---|
| P1 | Foreground stays below the play area | Done |
| P2 | Platforms contrast with the background | Done |
| P3 | Distinct looks for interactive objects and hazards | Done |
| P4 | Way-finding and visual cues | Done |
| P5 | Directional combat feedback | Done |
| Art | Panda and enemy art, Bristle Boar knockback | Done |
| Fixes | Boar and boomerang knockback, coin and relic counters | Done |
| P6 | Teaching pass, levels 1 and 2 | Next (needs playthrough notes) |
| P7 | Teaching pass, levels 3 and 4 | To do |
| P8 | Level 5 pacing and checkpoints | To do |
| P9 | Frog Boss presentation and balance | To do |
| P10 | Final verification | To do |

## P1. Foreground (done)

The two full-height stalks and hanging leaves are now low grass, anchored to the bottom of the
level (`"anchor": "ground"` in `themes.json`) and shorter than the two-tile ground. The stalk
layers behind the level are also fainter so they recede.

## P2. Platform contrast (done)

Ground is slate grey with a pale lip on every standable surface, in both the day and dusk themes.
`Island1ReadabilityTest` guards the foreground height and the contrast.

## P3. Interactive objects and hazards (done)

- Levers are a handle on a wall plate that leans left until hit, then right.
- Gates are barred iron. Each lever wears the same accent color as its gate (amber, cyan,
  violet), so level 5's two pairs are easy to tell apart.
- Spikes are red with pale tips and a dark outline. The boss arena seal is a gate banded in red.
- Moving platforms are blue steel and collapsing ones cracked terracotta (neither is used in
  Island 1 yet). Breakables keep their brown timber look.
- Drawing lives in `src/world/LevelProps.cpp`; `Island1ReadabilityTest` checks contrast.

## P4. Way-finding and cues (done)

- The exit is a roofed gateway: glowing with rising arrows when open, barred in red when locked.
- Checkpoints show a furled grey cloth until reached, then a flying gold banner and a lit lamp.
- Red pennants mark the boss doorway until the fight starts.
- Hitting a lever sends a spark in the pair's color to its gate.
- Coin trails and hint trimming moved to P6 and P7, so each level is edited once, with
  playthrough notes in hand.

## P5. Combat feedback (done)

- The sword leaves a dark-edged crescent that follows all eight aims, turns the other way on
  alternate hits and is gold on the combo finisher.
- Hits make a short streak and a spark spray along the knockback, including straight up and down.
- The boomerang has a dark edge and a wider trail: amber going out, cyan coming back. A ring
  closes on you when you catch it.
- Effects live in `src/render/CombatFx.cpp`. New sprite poses for up and down attacks are not
  included; they belong with final character art.

## Character art and boar knockback (done, added on request)

- The panda has a generated sprite sheet (`tools/make_sample_sprites.py` writes
  `assets/sprites/panda.png` and `panda_animations.json`): headband, tunic, walk cycle and
  separate jump, fall, hurt, swing, throw, crouch and wall-slide poses.
- All five enemies have detailed outlined art in `src/gameplay/EnemyArt.cpp`, chosen by `look`
  in `enemies.json`. The Frog Boss and training dummies are unchanged.
- Bristle Boar knockback raised (values updated below). A hit can now push it
  off a ledge; check the boar fights.

## Knockback and counters (done, from playtesting)

- The boomerang pushes targets away from the panda on both legs; before, the return leg pulled
  them back. Shields still judge a hit by which way the boomerang is flying.
- The Bristle Boar uses the moss beetle's values (`knockbackResist` 0, `hurtStun` 0.3).
- Coin and relic totals (`found/total`) sit top right on every screen, including menus.

## P6 and P7. Teaching passes, levels 1 to 4

For each level: clear start and end, a safe place to try the new skill before it matters, fair
checkpoints, deliberate coin placement, no shortcuts or softlocks.

- In both: use coin trails to point the way over gaps and up shafts, and trim hints that the
  art now covers.
- P6: level 1 (movement) and level 2 (sword). Level 2 has one checkpoint; check the run back
  after failing at the pit or the first enemy.
- P7: level 3 (boomerang, lever) and level 4 (Jump Boots, wall jumps).
- Tests: `Level1Test` to `Level4Test`, `IslandProgressionTest`.
- Needs: P4, and your notes from playing each level.

## P8. Level 5

- Ramp the difficulty: platforming, then combined movement, then combat, then the boss.
- Check the spacing of the four checkpoints and the six enemies against where you actually die.
- Tests: `Level5Test`, `IslandProgressionTest`.
- Needs: P6, P7.

## P9. Frog Boss

- Animation between poses, a hit flash, a landing squash, a clearer phase change.
- Tune warning times, damage and health from real fights.
- Files: `Boss.cpp`, `bosses.json`. Tests: `FrogBossTest`.
- Needs: P5.

## P10. Verification

Full test run, then a playthrough of all five levels on a fresh save, in a window and fullscreen.

## Done when

Each level can be finished on a fresh save without outside explanation, the player and enemies are
never hidden, and you are happy with how hard level 5 and the boss are.

## Notes

- The art is still generated placeholder art. `tools/make_sample_backgrounds.py` rebuilds the
  backgrounds. The tileset comes from `write_tileset()` in `tools/make_sample_content.py`; running
  that whole script also rewrites the levels, so take care if you have edited them by hand.
- The tileset is shared, so future islands get the grey ground until they have their own.
