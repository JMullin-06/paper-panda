# HUB, menus, map and level select overhaul: final report

Base: `1ef27b7` on `hub-development`. Ten phases, one patch each.

## Changes
- **HUB:** a 32x22-tile mountain town with a western port, larger buildings facing the centre, the
  Colosseum largest, paved roads, lanterns and props, and interaction from every accessible side.
- **Day and night:** a 10-minute cycle on the HUB, with lanterns, shadows and the Shrine's glow.
- **Menus:** themes for the HUB, Item Shop, Colosseum, Ancient Shrine and boat. Pause, settings,
  controls, inventory and in-level popups use the HUB theme.
- **Inventory and shop:** only unlocked content is listed; `Items` replaces `Keepsakes`; the shop
  has Skins, Melee, Range, Magic and Items, with a skin preview.
- **Adventure Map:** a torn parchment map of the HUB and eight islands, also an inventory item.
- **Level select:** a Bamboo Forest theme; all five cards share one structure.
- **Fixes:** plain relic counter; "Ancient Shrine" everywhere it is shown.

## How it works
**Time of day.** `src/hub/TimeOfDay.*` is pure logic: day 4 minutes, sunset 2, night 4, with 30
second blends. It advances on the HUB and in levels, stops in menus and popups, starts in daylight
on each launch and is not saved. Only `HubSession` draws with it. F8 steps phases in developer builds.

**Map and unlocking.** Nothing new is saved. An island is *restored* when its map piece is owned,
*sketched* (selectable) when the existing unlock rule opens it, and otherwise *missing*. Opened
from the inventory inside a level, the map is view only.

**Menus.** `src/ui/UiTheme.*` holds each look's colours and art; `Game::themeId()` picks one per
state without changing layout or navigation. The inventory and shop share `TabbedList`. Level
select art and colours are named per island in `assets/data/themes.json`.

**New systems:** `TimeOfDay`, `UiTheme`, `TabbedList`, `PandaPreview` and four art scripts.

## Verification
- 479 tests (302 unit, 119 integration, 58 system), up from 416, pass in Debug, Release and
  ASan/UBSan. The production build without tests compiles and starts.
- A save written by a build of `1ef27b7` loads with its levels, map piece, relic and coins.
- The patches for phases 1 to 9 apply in order to `1ef27b7` and reproduce the pushed source.
- The art scripts reproduce the committed images.

## Acceptance criteria (section 9 of the brief)
| # | Result | Evidence |
|---|---|---|
| 1, 2, 5 | Met | layout tests and screenshots; size of detail is a visual judgement |
| 3 | Met | orientation tests and screenshots |
| 4 | Met | tests on every accessible side of all four |
| 6 | Met | HUB tests and screenshots |
| 7, 8, 9 | Met | clock and flow tests, screenshots of all three phases |
| 10 | Met | theme tests and screenshots; inventory and popups fixed in phase 10 |
| 11, 12 | Met | inventory and shop tests |
| 13, 14, 15 | Met | map tests with 0 to 8 pieces, save and reload |
| 16, 17 | Met | level select tests and screenshots |
| 18, 19 | Met | counter and naming tests |
| 20 | Met in tests | old-save load above; feel and timing need a playtest |

## Not done or not verified
- No playtest on real hardware: frame rate, sound, feel and fullscreen are unchecked.
- Windows and macOS are untested, and CI does not run on pushes to `hub-development`.
- The game has no gamepad support, so controller input could not be preserved or tested.
- Only Bamboo Forest has levels. The other seven islands have map art only.
- The shop's Magic and Items sections are empty because nothing is sold in them yet.
- The HUB is top-down, so sunset and night "sky" are a tint and haze, not a visible sky.
- Older formatting differences remain in some files that were unformatted before the overhaul.

## Patches
`patches/polishing_quality-of-life/polishing_quality-of-life_v1.patch` to `_v9.patch` (phases 1 to
9), then `phase_10_integration.patch`.

## Tests added or changed

Added:
- `tests/helpers/Screenshot.cpp`
- `tests/helpers/Screenshot.hpp`
- `tests/integration/hub/HubArtTest.cpp`
- `tests/integration/hub/HubTownTest.cpp`
- `tests/system/AdventureMapTest.cpp`
- `tests/system/DeveloperToolsTest.cpp`
- `tests/system/MenuThemeTest.cpp`
- `tests/system/ScreenshotTest.cpp`
- `tests/system/TimeOfDayFlowTest.cpp`
- `tests/unit/hub/TimeOfDayTest.cpp`
- `tests/unit/ui/HudTest.cpp`

Changed:
- `tests/CMakeLists.txt`
- `tests/integration/hub/HubSessionTest.cpp`
- `tests/system/AdventureFlowTest.cpp`
- `tests/system/GameTestAccess.hpp`
- `tests/system/MenuNavigationTest.cpp`
- `tests/unit/hub/InteractionTest.cpp`
- `tests/unit/ui/InventoryScreenTest.cpp`
- `tests/unit/ui/LevelSelectScreenTest.cpp`
- `tests/unit/ui/MapScreenTest.cpp`
- `tests/unit/ui/PlaceScreensTest.cpp`
- `tests/unit/ui/ScreensTest.cpp`

Removed:

## Files created and modified

Source, data, tools and docs (images under `assets/sprites/hub/` and `assets/ui/` are summarised):

**Created:** `docs/OVERHAUL_REPORT.md`, `src/hub/TimeOfDay.cpp`, `src/hub/TimeOfDay.hpp`, `src/ui/UiTheme.cpp`, `src/ui/UiTheme.hpp`, `src/ui/screens/PandaPreview.cpp`, `src/ui/screens/PandaPreview.hpp`, `src/ui/screens/TabbedList.cpp`, `src/ui/screens/TabbedList.hpp`, `tools/make_hub_art.py`, `tools/make_level_select_art.py`, `tools/make_map_art.py`, `tools/make_menu_art.py`

**Modified:** `CMakeLists.txt`, `assets/data/themes.json`, `assets/data/worlds.json`, `assets/hub/hub.tmj`, `assets/tilesets/hub.tsj`, `assets/tilesets/hub_tiles.png`, `docs/TESTING.md`, `src/core/Game.cpp`, `src/core/Game.hpp`, `src/gameplay/AbilityPickup.cpp`, `src/gameplay/AbilityPickup.hpp`, `src/hub/HubSession.cpp`, `src/hub/HubSession.hpp`, `src/hub/Interaction.cpp`, `src/hub/Interaction.hpp`, `src/progress/ProgressState.hpp`, `src/render/Particles.cpp`, `src/render/Particles.hpp`, `src/render/Renderer.cpp`, `src/render/Renderer.hpp`, `src/render/Texture.hpp`, `src/render/Theme.cpp`, `src/render/Theme.hpp`, `src/ui/Hud.cpp`, `src/ui/Hud.hpp`, `src/ui/Menu.cpp`, `src/ui/Menu.hpp`, `src/ui/screens/InventoryScreen.cpp`, `src/ui/screens/InventoryScreen.hpp`, `src/ui/screens/LevelSelectScreen.cpp`, `src/ui/screens/LevelSelectScreen.hpp`, `src/ui/screens/MapScreen.cpp`, `src/ui/screens/MapScreen.hpp`, `src/ui/screens/PlaceScreens.cpp`, `src/ui/screens/PlaceScreens.hpp`, `src/ui/screens/ShopScreen.cpp`, `src/ui/screens/ShopScreen.hpp`, `src/world/WorldDatabase.cpp`, `src/world/WorldDatabase.hpp`, `tools/make_sample_content.py`

**Removed:** `assets/sprites/hub_landmarks.png`

**Image folders created:** `assets/sprites/hub/`, `assets/ui/` (location themes, `map/`, `bamboo/`).
