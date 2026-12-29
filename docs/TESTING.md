# Paper Panda — Testing Architecture

Status: unit, integration and system suites are in place. Gameplay-subsystem tests, property/fuzz
tests and performance work are unfinished; see [Status and remaining work](#status-and-remaining-work).

## Quick start

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build -j
ctest --test-dir build --output-on-failure -j

ctest --test-dir build -L unit            # label filter (also: integration, system)
ctest --test-dir build -R 'unit\.Save'    # name filter
ctest --test-dir build -N                 # list tests without running
```

A normal build (`BUILD_TESTING` off, the default) fetches no test dependencies and builds no
test code; only the game and `paperpanda_core` are produced.

| Goal | Command |
|---|---|
| Sanitizers | `-DPP_SANITIZERS="address;undefined"` (any gcc/clang list; applied to the game and its tests, not to SDL/Box2D) |
| Coverage | `-DPP_COVERAGE=ON`, run ctest, then `gcovr -r . --object-directory build --filter 'src/' --exclude-throw-branches --print-summary --html-details coverage.html` |
| Release + tests | `-DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON` |

## Web build

`tests/web/` drives the real page with key presses and reads the save back from IndexedDB. The game
has no test hooks. Build the web version first (see `WEB_PORT_AUDIT.md`), then, with Node.js 20+:

```bash
cd tests/web
npm ci
npx playwright install chromium        # add firefox and webkit to run those too
npx playwright test --project=chromium
npm run profile                        # size, load, frame cost, memory; -- --cpu=4 slows the CPU
```

`PP_WEB_DIR` tests another build folder (such as the packaged `dist/`), `PP_URL` tests a deployed
site, and `PP_CHROMIUM` uses an installed Chromium.

The walk to the boat is timed, not steered, so moving the boat or the HUB's starting spot, or
changing walking speed, breaks "walks to the boat and starts level 1". The settings test expects
Master volume to be first in the list and 80% on a new save.

Check these by hand in Chrome, Edge, Firefox and Safari before a release:

1. Sound is audible as soon as you press Play, and there is no crackle.
2. Finish level 1, reload, and see that the coins and the unlocked level are still there.
3. Fight with the arrow keys, diagonals included.
4. Enter fullscreen, press Escape, and pause with P.
5. Switch tabs during a level: it is paused when you return, with no key stuck.
6. On a high-refresh display, the panda walks at the usual speed.

## Architecture

```
paperpanda_core  (static lib: all game code except main.cpp)
   ├── paperpanda          exe: main.cpp only
   └── pp_test_support     test-only helpers + GoogleTest/GoogleMock
          ├── pp_unit_tests          label "unit"         tests/unit/**
          ├── pp_integration_tests   label "integration"  tests/integration/**
          └── pp_system_tests        label "system"       tests/system/**
```

Test sources are globbed (`CONFIGURE_DEPENDS`): **add a `*Test.cpp` to the right folder and rebuild**;
no CMake edit is needed. Each CTest test is one GoogleTest case, named `<label>.<Suite>.<Case>`,
so filters and failure output are per-case. Every test process runs with
`SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy SDL_RENDER_DRIVER=software`, set by
`tests/helpers/HeadlessEnv.cpp` before `main()` (older CMake splits such a list in CTest).

### Directories

| Path | Purpose |
|---|---|
| `tests/unit/` | One class or function in isolation. No window, no game loop. Subfolders mirror `src/`. |
| `tests/integration/` | Real subsystems together (Level + Physics + Player + LevelSession) in a headless SDL environment. |
| `tests/system/` | Complete workflows through the real `Game`, driven by `GameTestAccess.hpp`. |
| `tests/helpers/` | `TestSupport` (TempDir, asset/data paths), `Headless` (SDL window/renderer fixture, `ScriptedInput`), `GameData` (loads shipped data as `Game` does), `PhysicsAssert` (tolerances). |
| `tests/mocks/` | GoogleMock doubles (reserved; none needed yet, see ADR-6). |
| `tests/data/{valid,invalid}`, `tests/fixtures/`, `tests/property/`, `tests/fuzz/`, `tests/performance/` | Reserved for later stages. |

### Determinism rules (enforced by the helpers)

* Simulation advances only by explicit `dt` (`test::kDt = 1/60`, the game's fixed step). No sleeps, no wall clock.
* Input is real `SDL_Event`s fed to the real `InputManager` via `ScriptedInput`.
* Filesystem tests use `TempDir` (unique per test, removed on destruction). Tests share no mutable state.
* One SDL window/renderer per *suite*; physics/level/session objects are per-test and destroyed first.

## Testing Architecture Decision Record

| # | Decision | Alternatives | Rationale | Trade-offs | Consequences |
|---|---|---|---|---|---|
| 1 | **GoogleTest + GoogleMock v1.17.0**, via FetchContent pinned to a tag | Catch2, doctest | Mature CMake/CTest integration (`gtest_discover_tests`), value- and type-parameterised tests used heavily here, built-in mocking, sanitizer-friendly, C++17 minimum (project is C++20) | Heavier than doctest; macro-style API | One framework for unit/integration/system; mocks available without a second dependency |
| 2 | **Extract `paperpanda_core` static library**; exe is `main.cpp` only | Compile sources twice; `#include .cpp` files; test only via the exe | Tests link the exact objects the game ships, with no duplicate compilation | Production `CMakeLists.txt` changed (behaviour unchanged; baseline and new builds both warning-free) | Any new source file is added once, to `paperpanda_core` |
| 3 | **Tests opt-in** (`BUILD_TESTING`, default OFF); `include(CTest)` after declaring the option | Default ON | Production/CI-release builds fetch and compile nothing test-related | Contributors must pass a flag | `-DBUILD_TESTING=ON` matches the requested workflow |
| 4 | **Headless via SDL's dummy video driver + software renderer**, not a Renderer mock | Abstract `Renderer` behind an interface; mock it | Zero production changes; `Level`/`LevelSession` run completely unmodified, so integration tests cross the real boundary | Needs SDL built with the dummy driver (always true for SDL3 source builds); renderer output is not visually verified | Logic-level system tests are feasible now. Pixel/visual checks are a separate future layer |
| 5 | **Drive input with real SDL events through `InputManager`** | Add an input interface/fake | The seam already exists (`processEvent`/`endTick`); tests then also cover binding dispatch and edge handling | Slightly lower-level than a fake | No production refactor needed for input |
| 6 | **No mocks yet** | Mock `Level`/`PhysicsWorld` | Gameplay code takes concrete `Level&`/`PhysicsWorld&`; real objects are cheap headless and catch more. Mocking deterministic logic would only duplicate it | Failures can localise less precisely | `tests/mocks/` exists for when a true boundary appears (e.g. an audio sink) |
| 7 | **Sanitizers as a CMake option (`PP_SANITIZERS`)**, applied to our code only | Instrument dependencies too | Keeps third-party builds unchanged | Lifetime bugs inside SDL/Box2D can be missed | ASan+UBSan+LSan run is clean |
| 8 | **Coverage via gcov/gcovr (`PP_COVERAGE`)**, core library only, throw-branches excluded | lcov; llvm-cov | Works with the existing gcc; excluding exception branches stops nlohmann/STL internals from deflating branch % | Not line-exact vs llvm-cov | Numbers below are comparable run to run |
| 9 | **Physics assertions use a documented slop tolerance (0.25 px)**, and *bounded-penetration + must-settle* properties | Assert `!overlapsSolid` literally | Measured: Box2D leaves resting bodies ~0.013 px inside floors (linear slop 0.005 m × 32 px/m = 0.16 px); strict assertions fail on correct behaviour | A genuine shallow-tunnelling bug under 0.25 px would be tolerated | Tolerances are named constants in `PhysicsAssert.hpp` with their derivation |
| 10 | **Characterisation tests are labelled as such** in the test name/comment | Silently assert current behaviour | Makes "this documents today's behaviour, change deliberately" explicit | None | See the colour-narrowing test |
| 11 | **Box2D `-Wno-error=maybe-uninitialized` on GCC** (one line in `CMakeLists.txt`) | Bump Box2D; patch it; avoid Release | Original commit cannot build Release on GCC 13 (finding F1). Warning is kept, only not fatal, and only for that target | Hides a (false-positive) warning from becoming an error | Release builds and a Release CI leg are possible |
| 12 | **CI: ubuntu-24.04 only** (gcc Debug/Release, clang Debug, ASan+UBSan, coverage, production-build) | Add Windows/macOS | The project has MSVC branches, but I could verify only Linux; shipping unverified legs would make CI red for unrelated reasons | No cross-platform signal | Add legs once someone can verify them (see remaining work) |

## Findings (defects, risks, observations)

| ID | Severity | Finding | Status |
|---|---|---|---|
| F1 | **High (build)** | The original commit **fails to build in Release with GCC 13.3**: Box2D v3.1.0's hard-coded `-Werror` trips a false-positive `-Wmaybe-uninitialized` in `distance.c`. Verified on an untouched checkout of `main`. | Fixed in build system (ADR-11) |
| F2 | Low | `src/core/Game.cpp:37` `levelLabel` uses `char buf[16]` for `"Level %02d"`; GCC -O2 warns of truncation for ints ≥ 10⁹. Unreachable with levels 1–12. | Not changed (production code untouched); report only |
| F3 | Info | `assets/enemies.json` is a **0-byte stray file**; the game loads `assets/data/enemies.json`. | Reported |
| F4 | Info | `worlds.json` declares 5 worlds × 12 levels (60); only `bamboo_forest` levels 1–4 and 12 exist. Reported (never failing) by `ShippedData.PlannedContentReport`. | Tracked |
| F5 | Info | `EnemyDatabase` narrows colour channels to 8 bits, so `[256, 300, -1]` silently becomes `(0, 44, 255)` instead of being rejected. Pinned by a characterisation test. | Behaviour documented, not changed |
| F6 | Info | Sprinting into a wall penetrates it up to ~2.3 px for ~6 ticks (Box2D soft contact), ending flush. Bounded by one tick of travel; not tunnelling. | Property test added |
| F7 | Info | `WorldDef::levelPath()` assumes its `{NN}` token exists (validated only in `WorldDatabase::load`); a hand-built `WorldDef` without it would hit `std::string::replace` with `npos`. Not reachable through the loader. | Reported |

No test in this suite has revealed a gameplay logic defect so far. F1 is the only functional defect found.

## Test quality evidence

* **Mutation spot-checks.** Four deliberate production bugs were injected (level-1 unlock boundary, `spendCoins` exact-balance boundary, knockback-resist upper bound, accepting future save versions). All four were caught (the suite went red); production code was then restored. This is a spot-check of 4 mutants, not a mutation score.
* **Sanitizers.** 194/194 pass under ASan + UBSan + LeakSanitizer.
* **Determinism.** A scripted 480-tick run is asserted bit-for-bit identical across two independent sessions.

## Current measurements

479 tests (302 unit, 119 integration, 58 system), all passing in Debug, Release and Debug with ASan/UBSan/LeakSanitizer. Measured
on Linux with GCC, headless.

Coverage, last measured before the HUB and menu overhaul (gcovr, `src/`, throw branches excluded): **69.3 % lines (4963/7163), 58.6 % branches,
82.1 % functions.** The thinnest areas are drawing code (`Backdrop`, `EnemyArt`, `LevelProps`,
`Hud`), and `Checkpoint`, `Coin`, `Collectible` and `Projectile`.

## Screenshots

The system suite can write the main screens to PNG for visual review. The images are 640x360,
drawn by the software renderer. Give an absolute path:

```bash
PP_SCREENSHOT_DIR="$PWD/shots" ctest --test-dir build -R 'system\.Screenshots'
```

`tests/helpers/Screenshot.hpp` captures any other frame. `PP_DEV_TOOLS` is visible to tests,
so developer-only behaviour can be asserted for both Debug and Release builds.

## HUB, menus and map

Generated art is committed. Rebuild it from the project root after changing a script:

| Script | Writes |
|---|---|
| `tools/make_hub_art.py` | HUB tiles and landmarks |
| `tools/make_menu_art.py` | location menu themes |
| `tools/make_map_art.py` | Adventure Map |
| `tools/make_level_select_art.py` | level select; rerun if an island is renamed |

Developer builds add **F8** (next time of day; F1 shows the phase), **F9** (next map piece, which
is saved) and **F7** (unlock all). Release builds ignore them.

Check these by hand, on real hardware:

1. Frame rate on the HUB at night, when the most lights are drawn.
2. A full 10-minute day: sunset and night blend in without jumps.
3. Walk round all four landmarks and try the interact key on every side.
4. Read every themed menu at your own window size.
5. Get each in-level popup (died, level complete, ability, map piece) and check nothing you need
   to see is hidden behind it.

## Level checks

`tests/unit/data/IslandProgressionTest.cpp` checks that each Island 1 level can be finished with the abilities earned so far, that abilities are picked up before they are needed, and that only level 5 has a boss. It uses `tests/helpers/Reachability.hpp`, a generous tile-grid approximation: a failure means a gap or ledge is very likely impossible, while a pass does not show that a jump is comfortable. It ignores hazards, treats gates as open and does not model moving or collapsing platforms (the test fails if a level adds one).

## Full-flow and window checks

`tests/system/AdventureFlowTest.cpp` plays from first launch to a restart: every HUB place, the
map, all five Island 1 levels, the map piece, the inventory, settings, New Game and Quit.

* **KeyboardOnly** walks the HUB with real key presses.
* **MouseOnly** does everything by clicking, except walking, which has no mouse control; the test
  places the panda at each landmark.
* Fights and platforming are skipped by teleporting, so the levels' difficulty is not tested.
* **EveryWindowShape** clicks through menus at seven window sizes from 640x360 to 2560x1080, with
  both scaling modes. The window cannot be made smaller than 640x360.

The headless driver cannot show how things look or sound. Check these by hand before a release:

1. Walk the whole HUB: landmarks draw in front of and behind the panda correctly; footsteps sound.
2. Fades between HUB, map, level select and levels look smooth; the pause menu opens at once.
3. Toggle fullscreen (F11) and both pixel-scaling modes on your own display.
4. Boarding the boat and equipping an item each play their sound at a sensible volume.

## Adding tests for a new feature

1. Put the test next to its peers: `tests/unit/<area>/<Thing>Test.cpp`, or `tests/integration/<area>/...` if it needs a `Level`/`LevelSession`.
2. Unit tests that touch files: use `test::TempDir`. Shipped data: `test::assetPath("data/...")`.
3. Gameplay-in-a-level tests: derive from `test::HeadlessTest`, build a `LevelSession`, drive with `ScriptedInput`, advance with `kDt`. Destroy the session in `TearDown()` before the suite renderer goes away.
4. Boundaries: use `TEST_P` with a `PrintTo` or name generator so CTest names stay readable.
5. Physics assertions: use `PhysicsAssert.hpp`; never compare floats with `==` unless asserting determinism.
6. When a bug is fixed, add a regression test that fails without the fix.

## Status and remaining work

| Stage | State |
|---|---|
| Audit, framework, core unit tests | Done; `TiledMap`, `Items` and `BossDef` error paths are incomplete |
| Gameplay subsystem unit tests | Partial (no dedicated tests for enemy states, projectiles, platforms, camera, HUD) |
| Integration | Levels 1 to 5, combat, HUB |
| System | Menus, HUB flow, full adventure by keyboard and by mouse |
| Property / fuzz | Not started |
| Performance, clang-tidy, Valgrind | Not started |
| CI | Runs on pull requests and pushes to `main`, not on pushes to `hub-development` |

Windows and macOS are untested. `.clang-format` exists but no format gate is enforced.
