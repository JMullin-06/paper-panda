# Paper Panda — Testing Architecture

Status: **Stages 1–2 complete, Stage 3 largely complete, Stage 5 started.** Stages 4 and 6–10 are
not finished; see [Status and remaining work](#status-and-remaining-work). Every number in this
document was measured on the commit it ships with; nothing is estimated.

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
| Sanitizers | `-DPP_SANITIZERS="address;undefined"` (any gcc/clang list; applied to all targets incl. SDL/Box2D) |
| Coverage | `-DPP_COVERAGE=ON`, run ctest, then `gcovr -r . --object-directory build --filter 'src/' --exclude-throw-branches --print-summary --html-details coverage.html` |
| Release + tests | `-DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON` |

## Architecture

```
paperpanda_core  (static lib: all game code except main.cpp)
   ├── paperpanda          exe: main.cpp only
   └── pp_test_support     test-only helpers + GoogleTest/GoogleMock
          ├── pp_unit_tests          label "unit"         tests/unit/**
          ├── pp_integration_tests   label "integration"  tests/integration/**
          └── pp_system_tests        label "system"       tests/system/**   (none yet)
```

Test sources are globbed (`CONFIGURE_DEPENDS`): **add a `*Test.cpp` to the right folder and rebuild**;
no CMake edit is needed. Each CTest test is one GoogleTest case, named `<label>.<Suite>.<Case>`,
so filters and failure output are per-case. Every test process runs with
`SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy SDL_RENDER_DRIVER=software`.

### Directories

| Path | Purpose |
|---|---|
| `tests/unit/` | One class or function in isolation. No window, no game loop. Subfolders mirror `src/`. |
| `tests/integration/` | Real subsystems together (Level + Physics + Player + LevelSession) in a headless SDL environment. |
| `tests/system/` | Complete workflows (reserved; empty). |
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
| 7 | **Sanitizers as a global CMake option (`PP_SANITIZERS`)**, applied to dependencies too | Instrument only our code | Mixed instrumented/uninstrumented objects cause false positives and miss lifetime bugs across SDL/Box2D | Longer first build | ASan+UBSan+LSan run is 194/194 clean at this commit |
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

## Current measurements (commit-local)

194 tests (174 unit, 20 integration), all passing in Debug, Debug+ASan/UBSan, and a coverage build. Total CTest time under 1 s in parallel.

Coverage (gcovr, `src/`, throw/unreachable branches excluded): **32.7 % lines (1728/5277), 32.8 % branches, 42.5 % functions.**

| Component | Lines | Notes |
|---|---|---|
| SaveFile | 99.5 % | Round trip, corruption recovery, 14 malformed documents |
| ProgressState | 98.6 % | Unlock rules, first-time-only discoveries, currency boundaries, loadout |
| EnemyDef (loader) | 100 % | Every validation rule at its boundary |
| Settings, Abilities | 100 % | |
| Theme / BossDef / Items / TiledMap / WorldDatabase loaders | 70–84 % | Loaded via shipped data; error paths not all covered |
| Level | 64 % | Real shipped levels, out-of-bounds rule, blockers |
| Player | 49 % | Movement, jump, wall contact, determinism |
| Enemy | 44 % | Constructed by sessions only; **no state-machine tests yet** |
| LevelSession | 28 % | Movement only; combat, pickups, checkpoints, boss untested |
| Boss | not re-measured | Frog boss behaviour tests added after this measurement |
| Game, Platform, Breakable, Checkpoint, Coin, Collectible, Projectile, AbilityPickup, Menu, Hud, AudioManager, Backdrop | 0 % | **Not yet tested** |

These totals are far below the Stage-17 targets (≥ 90 % line / ≥ 85 % branch on critical logic). They are not claimed to be met.

## Level checks

`tests/unit/data/IslandProgressionTest.cpp` checks that each Island 1 level can be finished with the abilities earned so far, that abilities are picked up before they are needed, and that only level 5 has a boss. It uses `tests/helpers/Reachability.hpp`, a generous tile-grid approximation: a failure means a gap or ledge is very likely impossible, while a pass does not show that a jump is comfortable. It ignores hazards, treats gates as open and does not model moving or collapsing platforms (the test fails if a level adds one).

## Coverage matrix (planned vs. actual)

| Component | Unit | White-box | Integration | System |
|---|---|---|---|---|
| Abilities, Settings, ProgressState | Done | Done | n/a | pending |
| SaveFile | Done | Done | pending (save↔progress↔game) | pending |
| EnemyDef/BossDef/Items/Theme/World loaders | Enemy done; others partial | Enemy done | Shipped-data cross-refs done | n/a |
| TiledMap | Shipped maps only | **pending** (error paths) | via Level | n/a |
| Level | via integration | partial | Done (loading, OOB, blockers) | pending |
| Player | via integration | **pending** (state machine, coyote/buffer timing) | Movement done | pending |
| Enemy | **pending** | **pending** (Idle/Patrol/Detect/Chase/Attack/Hurt/Dead transitions) | **pending** | pending |
| Boss | Definition validation | Phases, attack cycle, tongue, leap (charge/slam/rain **pending**) | Frog boss on the level 5 floor | pending |
| Combat (Hit/Hurtable, sword, boomerang) | **pending** | **pending** | **pending** | pending |
| Projectile, Platform, Breakable, Checkpoint, Coin, Collectible, AbilityPickup, TrainingDummy | **pending** | **pending** | **pending** | pending |
| LevelSession | n/a | **pending** | Movement only | pending |
| Camera | **pending** | **pending** | n/a | n/a |
| Renderer/Backdrop/Particles/HUD/Menu | **pending** (render-command / layout logic) | n/a | smoke only | visual layer deferred |
| AudioManager | **pending** (needs a fake sink or dummy audio) | | | |
| Game (init/loop/state) | **pending** | | | pending |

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
| 1 Audit & baseline | **Done** (baseline: Debug builds, 0 warnings, no tests; Release did not build, F1) |
| 2 Framework & architecture | **Done** (GoogleTest, CTest labels, sanitizers, coverage, headless harness) |
| 3 Core unit/white-box | **Mostly done** for progress/save/settings/loaders; TiledMap and Items/BossDef error paths incomplete |
| 4 Gameplay subsystem unit tests | **Not done** (Enemy, Boss, combat, projectiles, platforms, breakables, camera, HUD) |
| 5 Integration | **Started** (level loading, player-in-level) |
| 6 System/E2E | **Not started** (`tests/system` empty; CI tolerates that) |
| 7 Data / property / fuzz | Data validation **done**; property-based and fuzz **not started** (RapidCheck + libFuzzer planned) |
| 8 Memory / performance / static analysis | Sanitizers **done and verified**; performance benchmarks, clang-tidy, Valgrind **not started** |
| 9 CI | Workflow **written, YAML-validated, never executed on GitHub** |
| 10 Final verification | Not done |

Known gaps in what *is* written: the CI file has not run on GitHub; Windows/macOS are untested; `.clang-format` exists but no format gate is enforced (it would likely fail on existing code); no coverage threshold gate yet (set one only after the Stage 4 numbers exist).
