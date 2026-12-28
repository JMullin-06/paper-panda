# Web port: feasibility record (Phase 1)

Date: 2026-12-28. Base: `web-development` at `88b4489`.

## Result

The game builds to WebAssembly and runs in headless Chromium with two source
changes made in a throwaway copy: a Box2D version bump and a frame-callback
loop. It also needs new build flags. None of those changes are in this commit.

## Versions tested

| Component | Version | Note |
| --- | --- | --- |
| Emscripten | 4.0.9 | from conda-forge |
| Binaryen | 123 | official release binary (see below) |
| SDL | 3.2.8 | unchanged |
| Box2D | 3.1.1 | project pins 3.1.0 |
| nlohmann/json | 3.11.3 | unchanged |
| Browser | Chromium 158, headless, software WebGL | |

**Pin Emscripten 4.0.9 for Phase 2.** Emscripten 7.x was not tested, and neither
was installing 4.0.9 through `emsdk` (its download host was unreachable here).
The conda-forge package pulled in Binaryen 117, which fails at link time with
`Unknown option '--no-stack-ir'`. Replacing it with Binaryen 123 fixed that.
This is a packaging problem and is not expected with `emsdk`.

## Blockers

| Blocker | Evidence | Fix |
| --- | --- | --- |
| Box2D 3.1.0 does not configure | Unmodified project fails at `box2d/src/CMakeLists.txt:166`: `if given arguments: "BOX2D_DISABLE_SIMD" "OFF"` | Box2D 3.1.1 |
| `Game::run()` never yields | Page starts, then stops responding; screenshot fails | `emscripten_set_main_loop_arg` |
| Exceptions are not caught by default | Small `throw`/`catch` program exits 1 by default and catches with `-fwasm-exceptions` | `-fwasm-exceptions` at compile and link |
| Saves are not persistent | Save path is `/libsdl/PaperPanda/PaperPanda/save.json`; no IDBFS is mounted (from code and SDL source, reload not tested) | IDBFS, Phase 6 |

## What the spike showed

Spike settings, on top of Box2D 3.1.1:

- Compile: `-DCMAKE_CXX_FLAGS=-fwasm-exceptions`
- Link: `-fwasm-exceptions -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1MB
  -sINITIAL_MEMORY=64MB --preload-file=<repo>/assets@/assets`
- Loop: the body of the `while` in `Game::run()` moved into a callback passed to
  `emscripten_set_main_loop_arg`; `Game` made `static` in `main()`.

Observed working:

- HUB rendering, walking, pause menu
- Boat, adventure map, level select, Level 1, coin pickup
- Audio context `running`, with non-zero samples from the mixer
- No compiler warnings when the 49 game and entry-point steps were rebuilt

Output size (Release, uncompressed): `.wasm` 1.87 MB, `.data` 2.20 MB,
`.js` 0.20 MB.

## Box2D 3.1.1 on native

With only the tag changed, GCC Debug and GCC Release each passed 480 of 480
tests. Clang, ASan/UBSan, coverage and Windows or macOS builds were not run.
Passing tests do not prove that game feel is identical, so play a few levels
after Phase 2.

## Seen in the spike, to handle later

- The pause menu still shows **Quit** (Phase 3).
- A thin horizontal line crosses the screen in some HUB frames. Cause unknown;
  not compared with a native build (Phase 4).
- The default Emscripten page lets the canvas overflow the window (Phase 7).
- The browser warns that `ScriptProcessorNode`, used by SDL audio, is
  deprecated (Phase 5).

## Not tested

Firefox, Safari, Edge, real GPU rendering, audible sound quality, mouse input,
fullscreen, resizing, focus loss, high-DPI, high refresh rates, save reload,
level completion, and worlds other than the first.

## Reproducing the baseline failure

With `emsdk` 4.0.9 active, from the repository root:

```sh
emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=Release
```

Configuration should stop with the Box2D error above.
