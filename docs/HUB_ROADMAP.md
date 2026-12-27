# HUB and adventure map roadmap

Every phase delivers code, tests, a verified patch, apply instructions, results and a commit
message. Save changes ship with the feature that needs them.

## Status

| Phase | Summary | Needs | Status |
|---|---|---|---|
| 1 | Remove mouse combat | - | Done |
| 2 | Shared keyboard and mouse navigation | 1 | Done |
| 3 | Screen structure and progression data | 2 | Done |
| 4 | HUB world | 3 | Done |
| 5 | Pause menu, New Game and Settings | 4 | Done |
| 6 | Destinations and interactions | 5 | Done |
| 7 | Adventure map | 6 | Done |
| 8 | Level selection and level flow | 7 | Done |
| 9 | Inventory and equipment | 3, 5 | Done |
| 10 | Polish and full integration | all | Done |

## Phase 4: HUB world (done)

- The game starts on the island (`assets/hub/hub.tmj`, written by `write_hub()` in
  `tools/make_sample_content.py`).
- Walk in four directions and diagonally with WASD or the arrows. Water, bamboo and landmarks
  are solid. The camera follows and stops at the map edge.
- Monument in the middle; Colosseum north, Item Shop east, Ancient south, boat west. Nothing
  can be used yet: each has a `Destination` point for Phase 6.
- Tests: `TopDownWalkerTest`, `HubSessionTest`, `HubFlow` in the system suite.

## Phase 5: Pause menu, New Game and Settings (done)

- Esc on the island opens the pause menu: Continue, New Game, Inventory, Settings, Quit.
  It replaces the old main menu.
- New Game asks first. It archives the old save, resets adventure progress and returns the panda
  to the spawn; settings and controls stay.
- Pausing a level offers Return to HUB.

## Phase 6: Destinations and interactions (done)

- Walk up to a landmark and press the interact key (or Enter). A prompt shows what it does.
- Colosseum: sealed until Island 2 is complete, then "Swarm Mode is coming soon".
- Item Shop: the coin shop, now only here; the inventory no longer sells anything.
- Ancient: relic balance and collection. Mystery boxes come later.
- Boat: opens the adventure map (Phase 7).

## Phase 7: Adventure map (done)

- The boat opens a map of the eight islands (`ui/screens/MapScreen`). It replaces the world list.
- Island positions are the `map` entries in `assets/data/worlds.json`.
- Arrows or WASD jump to the nearest island in that direction; hovering selects with the mouse.
  Locked islands can be highlighted to read what they need, but not entered.
- A leg of the sea route is charted, and its map piece slot filled, once that piece is found.
- The art is drawn in code and is a placeholder for Phase 10.
- Tests: `MapScreenTest` and the system suite.

## Phase 8: Level selection and level flow (done)

- Each island's level select (`ui/screens/LevelSelectScreen`) shows its theme's scenery and a
  card per level. The boss card is larger, takes the boss theme's `accent` and shows the map piece.
- Level complete offers Next level or Return to HUB; after the boss, only Return to HUB. Esc there
  also returns to the HUB. The death screen still offers Level select.
- The map piece reward is unchanged: the boss drops it and the exit opens once it is taken.
- Tests: `LevelSelectScreenTest` and a boat-to-HUB run of Island 1 in the system suite.

## Phase 9: Inventory and equipment (done)

- `ui/screens/InventoryScreen` has Melee, Ranged, Magic, Skins and Keepsakes tabs. Left/Right or a
  click changes tab. Keepsakes holds the jump boots, hearts and relics.
- Weapons come from `weapons.json`, skins from `items.json`. Only owned ones can be equipped, and
  the choice is saved at once and applied to a running level. Magic has no weapons yet.
- Skins replace the old Cosmetics screen; the shop code now lives in `ShopScreen`.
- Each weapon slot still behaves the same whatever is equipped: a second weapon in a slot needs
  its own gameplay code.
- Tests: `InventoryScreenTest` and the system suite.

## Phase 10: Polish and full integration (done)

- HUB landmarks are a sprite sheet, `assets/sprites/hub_landmarks.png` (five 208x128 frames:
  colosseum, shop, ancient, boat, monument). Replace it with real art at the same size.
  Grass and paths have more detail; the boat bobs, the rune glows and leaves drift.
- Map islands have surf, simple scenery and a compass.
- A 0.25 s fade-in after moving between places (`ui/Transition.hpp`). It never delays input.
- New sounds: footsteps, boarding the boat, equipping.
- The HUB's "Esc: menu" label and the interaction prompt can be clicked.
- The window cannot be shrunk below 640x360, where text broke up and integer scaling drew nothing.
- Tests: `AdventureFlowTest`, `TransitionTest`, `SoundTableTest`. Manual checks are in
  `docs/TESTING.md`.

## Defaults in use

- HUB movement: WASD and arrows both walk.
- Relics: you keep each one; the Ancient spends a balance of found minus spent.
- Islands 6 to 8 are locked placeholders until named.
- New Game resets coins, relics, upgrades, weapons and skins, but not settings or controls.
