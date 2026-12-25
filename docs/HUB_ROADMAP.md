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
| 5 | Pause menu, New Game and Settings | 4 | Next |
| 6 | Destinations and interactions | 5 | To do |
| 7 | Adventure map | 6 | To do |
| 8 | Level selection and level flow | 7 | To do |
| 9 | Inventory and equipment | 3, 5 | To do |
| 10 | Polish and full integration | all | To do |

## Phase 4: HUB world (done)

- The game starts on the island (`assets/hub/hub.tmj`, written by `write_hub()` in
  `tools/make_sample_content.py`).
- Walk in four directions and diagonally with WASD or the arrows. Water, bamboo and landmarks
  are solid. The camera follows and stops at the map edge.
- Monument in the middle; Colosseum north, Item Shop east, Ancient south, boat west. Nothing
  can be used yet: each has a `Destination` point for Phase 6.
- Temporary until Phase 5: Esc opens the old main menu, and Esc there returns to the island.
  Finishing or quitting a level still goes to level select.
- Tests: `TopDownWalkerTest`, `HubSessionTest`, `HubFlow` in the system suite.

## Phase 5: Pause menu, New Game and Settings

Continue, New Game with confirmation, Inventory (the existing screen for now), Settings, plus
Quit as a fifth option. Pausing in a level can return to the HUB. New: `ui/screens/PauseScreen`.
Done when no screen can trap you.

## Phase 6: Destinations and interactions

Colosseum (locked until Island 2 is complete), Item Shop with the existing items, Ancient showing
relics, and the boat, all on the interact key. New: `hub/Interaction`. The boat opens a
temporary world list.

## Phase 7: Adventure map

Illustrated map with eight islands, map pieces, arrow navigation, hover and locked states.
New: `ui/screens/MapScreen`.

## Phase 8: Level selection and level flow

Themed five-level screen, boss styling, next level or return to the HUB, map piece reward.
New: `ui/screens/LevelSelectScreen`.

## Phase 9: Inventory and equipment

Melee, ranged, magic and skin tabs driven by the catalogs; magic starts empty. Equipped choices
survive a restart and apply in levels. New: `ui/screens/InventoryScreen`.

## Phase 10: Polish and full integration

HUB art, transitions, sounds, documentation, window-size checks, and a full-flow system test with
keyboard only and mouse only.

## Defaults in use

- HUB movement: WASD and arrows both walk.
- Relics: you keep each one; the Ancient spends a balance of found minus spent.
- Islands 6 to 8 are locked placeholders until named.
- New Game resets coins, relics, upgrades, weapons and skins, but not settings or controls.
