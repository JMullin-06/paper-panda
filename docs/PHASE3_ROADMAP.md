# Phase 3: polish Island 1

Covers roadmap section 5. Phases 1 and 2 are complete. One patch per task, in order.

## Status

| Task | Summary | Status |
|---|---|---|
| P1 | Foreground stays below the play area | Done |
| P2 | Platforms contrast with the background | Done |
| P3 | Distinct looks for interactive objects and hazards | Done |
| P4 | Way-finding and visual cues | Next |
| P5 | Directional combat feedback | To do |
| P6 | Teaching pass, levels 1 and 2 | To do |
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

## P4. Way-finding and cues

- Make the exit, checkpoints (inactive and active) and the boss door obvious at a glance.
- When a lever opens a gate, show the link (a short pulse or camera look).
- Use coin trails to point the way over gaps and up shafts; trim hints that the art now covers.
- Files: level files, `tools/make_sample_content.py`, `Checkpoint.cpp`, `LevelSession`.
- Tests: checkpoint state, gate cue fires once, progression checks still pass.
- Needs: P3.

## P5. Combat feedback

- Poses or slash effects for up, down and diagonal attacks (today there are three forward attack
  animations: `attack_1` to `attack_3`).
- Make the boomerang's return and catch readable (trail, catch flash).
- Clear hit feedback on enemies and dummies for all eight directions.
- Files: `panda_animations.json`, `Player.cpp`, `Boomerang.cpp`, `Particles`.
- Tests: the right effect is chosen for each aim.
- Needs: nothing.

## P6 and P7. Teaching passes, levels 1 to 4

For each level: clear start and end, a safe place to try the new skill before it matters, fair
checkpoints, deliberate coin placement, no shortcuts or softlocks.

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
