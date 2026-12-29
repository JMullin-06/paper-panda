# Paper Panda web port: audit and roadmap

Prepared by Claude · December 28, 2026 · `web-development` at `88b4489`

## Summary

The port is very feasible without rewriting the game. It has one SDL window, a fixed-step loop, about 2.3 MB of assets, no font files and no game-created threads. Four things must change before a browser build can work:

1. **Box2D 3.1.0 should fail to configure under Emscripten.** Its CMake file contains `if (BOX2D_DISABLE_SIMD OFF)`, which CMake rejects. I reproduced the error for that line on its own with CMake 3.28. Box2D 3.1.1 fixes it.
2. **`Game::run()` is a blocking `while` loop.** The browser needs one frame per `requestAnimationFrame` callback.
3. **Emscripten disables C++ exception catching by default.** Save recovery, audio fallback and level loading depend on `try`/`catch`.
4. **Saves would vanish on reload.** The default filesystem is in memory, so it needs IDBFS and explicit syncing.

**What was verified:** a native GCC Debug build with tests passed 480 of 480 tests (302 unit, 119 integration, 59 system). Emscripten was **not** installed or run, so all browser behavior below comes from reading the code and dependency sources. No repository files were changed.

## Current architecture

| Area | How it works now | Web impact |
| --- | --- | --- |
| Build | CMake 3.24+, C++20. `paperpanda_core` static library plus a small `main.cpp` | Good split: add a web target without duplicating game code |
| Dependencies | SDL 3.2.8, Box2D 3.1.0, nlohmann/json 3.11.3, vendored stb\_image; GoogleTest for tests | Box2D is the blocker; the others need compile verification |
| Loop | 60 Hz fixed update, interpolated rendering, frame time capped at 0.25 s | Timing logic can be kept as is |
| Screens | `Game` owns a state machine: HUB, menus, levels, overlays | No change needed |
| Rendering | `SDL_Renderer`, 640×360 logical size, letterbox or integer scaling | Maps to WebGL through SDL |
| Text | SDL debug font | No fonts to load |
| Input | `InputManager` uses scancodes; mouse drives menus only; `AttackInput` resolves arrow diagonals | Browser key conflicts to handle |
| Audio | Own mixer in an SDL audio stream callback, WAV files | Runs on the main thread in the browser |
| Assets | Relative `assets/...` paths, also inside JSON data | Preload at the same paths; no path rewrites |
| Saves | JSON in `SDL_GetPrefPath`, with `.tmp`, `.bak` and corrupt-file recovery | Keep the format; change where it persists |
| Tests and CI | Three GoogleTest suites; GCC, Clang, ASan/UBSan, coverage, production build | Keep native; add a web build and smoke test |

Mouse combat is already gone, so the browser only has to preserve arrow-key attacks.

### Native-only assumptions

- **Working directory:** assets load relative to it. In the browser, preloading at `/assets` with the working directory `/` satisfies this.
- **Exit:** the pause menu has **Quit**, which would freeze a web page. The final save also relies on the loop ending, which never happens when a tab closes.
- **Window:** the game sets window size, minimum size and fullscreen itself. In a browser, the page owns layout and fullscreen needs a user gesture.
- **Developer keys:** Debug builds use F1–F9, which collide with browser keys such as F5.
- **Threads:** only SDL’s audio callback and a mutex. No pthreads are needed, so hosting needs no special COOP/COEP headers.

## Design decisions

- **Loop:** split `run()` into a shared `tick()`. Native keeps its `while` loop; web passes `tick()` to `emscripten_set_main_loop_arg`. This avoids Asyncify and its size and speed cost.
- **Platform code:** put it in `src/platform/`, with one native and one web source file chosen by CMake, to keep `#ifdef`s out of gameplay.
- **Box2D:** move both builds to 3.1.1 so physics is identical, then rerun all tests. If any behavior changes, keep 3.1.0 natively and patch only its CMake line for web.
- **Assets:** preload everything into one `.data` file. At this size, lazy loading is not worth it.
- **Toolchain:** try emsdk 7.0.4 first and pin whatever Phase 1 proves. SDL 3.2.8 is much older than that release, so compatibility is unconfirmed.
- **Future backend:** keep `SaveFile`’s JSON as the exchange format and put persistence behind one small interface. No accounts or cloud code now.

## Roadmap

A minimal playable build arrives at the end of Phase 3. Every phase also ends with: native tests passing, a `.patch` in `patches/web-development/`, apply commands, and a summary with real results.

### Phase 1: Feasibility spike and audit record

- **Objective:** prove the toolchain and dependencies compile before touching the game’s build.
- **Files:** new `docs/WEB_PORT_AUDIT.md`. Experiments stay outside the repo.
- **Work:** install emsdk; compile SDL, Box2D and json in a throwaway project; confirm the Box2D failure and fix; try SDL audio and rendering samples; pin versions.
- **Dependencies:** emsdk, CMake, Ninja, Python 3. Some environments block the emsdk download host, in which case another package source is needed.
- **Testing:** native baseline; spike compiles and runs.
- **Done when:** exact emsdk, SDL and Box2D versions are recorded with evidence.
- **Risks:** SDL 3.2.8 may not build or play audio with a new Emscripten (for example, its use of `dynCall`). The fallback is a newer SDL 3 release or an older emsdk.

### Phase 2: Build system integration

- **Objective:** separate native and web configurations in one CMake project.
- **Files:** `CMakeLists.txt`; new `cmake/Web.cmake`, `CMakePresets.json`; `.gitignore`.
- **Work:** apply the Box2D decision; add `if(EMSCRIPTEN)` settings: `-fwasm-exceptions` on all C++ and at link, asset preload, memory growth, a larger stack, `.html` output. Keep native commands unchanged.
- **Dependencies:** versions from Phase 1.
- **Testing:** all native CI configurations; `emcmake cmake` configures and builds.
- **Done when:** native needs no Emscripten and web produces `.html`, `.js`, `.wasm` and `.data`.
- **Risks:** a system SDL3 being picked up by `find_package`; GCC or Clang warnings that differ under `emcc`.

### Phase 3: Minimal playable build

- **Objective:** reach the HUB and play a level over local HTTP.
- **Files:** `src/core/Game.hpp`, `Game.cpp`, `src/main.cpp`; new `src/platform/Platform.hpp`, `PlatformNative.cpp`, `PlatformWeb.cpp`.
- **Work:** extract `tick()`; give `Game` a lifetime that outlasts `main`; hide or replace **Quit** on web; log fatal startup errors to the page console.
- **Dependencies:** a local server such as `python3 -m http.server`.
- **Testing:** native tests; manual walk from HUB to map to level to completion.
- **Done when:** a level can be completed in Chrome with no console errors.
- **Risks:** destruction order and stack size. Saves do not persist yet.

### Phase 4: Rendering, input and timing

- **Objective:** match native behavior on screen and keyboard.
- **Files:** `Game.cpp`, `Renderer.cpp`, `InputManager.cpp`, `SettingsScreens.cpp`, `PauseScreen.cpp`, platform files.
- **Work:** high-DPI canvas and resizing with correct aspect ratio; stop the game resizing the window on web; hide the Window size setting; stop arrows and Space scrolling the page; pause on hidden tab or blur and clear held keys; add an alternative pause key; restrict risky bindings such as Ctrl.
- **Dependencies:** none new.
- **Testing:** new unit tests for web-specific menu rows and pause logic; manual checks of diagonals, mouse and trackpad, 1× and 2× displays, 60 and 120+ Hz.
- **Done when:** menus work by keyboard and mouse, nothing stretches, and tab switching causes no jumps or stuck keys.
- **Risks:** **Escape also exits browser fullscreen**, and the game may not receive that press. Ctrl+W closes the tab, and W is the default Move up.

### Phase 5: Assets and audio

- **Objective:** every asset loads and sound behaves well.
- **Files:** `cmake/Web.cmake`, `AudioManager.cpp` if needed, platform files.
- **Work:** verify every world and level from the preloaded files; test under a subpath URL; open or resume audio after a user gesture; keep running silently on failure; tune buffer size.
- **Dependencies:** none new.
- **Testing:** existing data tests natively; browser check of all levels, music changes, ducking and volume settings; console free of missing-file warnings.
- **Done when:** all assets load and audio starts after the first click or key.
- **Risks:** SDL mixes on the main thread through a deprecated browser audio API, so long frames may crackle.

### Phase 6: Saves and persistence

- **Objective:** progress and settings survive reloads and browser restarts.
- **Files:** `SaveFile.cpp/.hpp`, `Game.cpp`, platform files; new `web/pre.js`.
- **Work:** mount IDBFS at `/libsdl` and load it **before** `main`; sync after each save; flush unsaved changes when the tab is hidden; if storage cannot be read, warn and never overwrite it; keep the save format and native paths.
- **Dependencies:** link with `-lidbfs.js`.
- **Testing:** unit tests for the persistence hook and failure cases; browser tests for reload, corrupt save, backup recovery and private browsing.
- **Done when:** coins, unlocks, checkpoints, inventory, bindings and settings persist, and old native saves still load.
- **Risks:** syncing is asynchronous and may not finish if a tab is killed; two open tabs can overwrite each other; browsers can clear site storage.

### Phase 7: Web page, fullscreen and loading

- **Objective:** a polished page with the game as the focus.
- **Files:** new `web/shell.html`, `shell.css`, `shell.js`.
- **Work:** 16:9 canvas; loading progress; readable error for load failure or missing WebAssembly/WebGL; click-to-play (also unlocks audio); fullscreen button; short controls guide; reconcile the in-game Fullscreen setting and F11 with browser rules; use Keyboard Lock where supported.
- **Dependencies:** none; plain HTML, CSS and JavaScript.
- **Testing:** slow network, blocked `.wasm`, resize, entering and leaving fullscreen.
- **Done when:** loading, errors and fullscreen behave in each target browser.
- **Risks:** Keyboard Lock is not available in Firefox or Safari, so the alternative pause key matters.

### Phase 8: Performance, compatibility and regression

- **Objective:** confirm parity and guard it in CI.
- **Files:** new `tests/web/` smoke test; `.github/workflows/ci.yml`; `docs/TESTING.md`.
- **Work:** Playwright smoke test (load, start, input, reload, save kept); web build job; profile load time, frame time and memory.
- **Dependencies:** Node.js and Playwright, for tests only.
- **Testing:** all native jobs plus a manual matrix in Chrome, Firefox, Safari and Edge.
- **Done when:** the matrix passes, or each gap is documented and accepted.
- **Risks:** Playwright’s WebKit is not real Safari; Safari needs a manual check on Apple hardware.

### Phase 9: Deployment and documentation

- **Objective:** a static `dist/` folder anyone can host.
- **Files:** new `docs/WEB.md`, deploy workflow or host config; `README.md`.
- **Work:** package as `index.html` plus assets with relative URLs; cache-safe file names; document emsdk setup, local serving and deployment to GitHub Pages, Cloudflare Pages, Netlify and Vercel; check `.wasm` is served as `application/wasm`.
- **Dependencies:** a hosting account of your choice.
- **Testing:** clean-clone build from the docs; test deploy under a subpath.
- **Done when:** a public URL loads and plays, and saves persist there.
- **Risks:** stale caches mixing old `.js` with new `.wasm`; saves are tied to the site’s origin, so changing domains loses them.

## Requirement coverage

| Requirement | Phases |
| --- | --- |
| Native build preserved | All |
| WebAssembly build | 1–3 |
| Rendering, input, game loop | 3, 4 |
| Assets and audio | 5 |
| Persistence, future backend boundary | 6 |
| Browser interface and fullscreen | 7 |
| Browser tests and compatibility | 8 |
| Deployment and documentation | 9 |

Mobile touch controls are out of scope. The `src/platform/` boundary and action-based input leave room to add them.

## Results: Phases 1 and 2 (December 28, 2026)

The sections above are the original audit. This section records what was then measured.

### Pinned versions

| Tool | Version | Note |
| --- | --- | --- |
| Emscripten | 4.0.9 | 7.0.4 could not be tried: its download host was blocked. 4.0.9 came from conda-forge |
| Binaryen | 123 | Matches what Emscripten 4.0.9 expects; emsdk bundles it |
| SDL | 3.2.8 | Unchanged |
| Box2D | 3.1.1 | Was 3.1.0, on both native and web |
| nlohmann/json | 3.11.3 | Unchanged |

### Evidence

- Box2D 3.1.0 failed under `emcmake` at `if (BOX2D_DISABLE_SIMD OFF)`, as predicted.
- A temporary probe ran all five levels for 7,200 ticks each under scripted input and logged
  player and enemy positions every tick. The native logs on 3.1.0 and 3.1.1 were byte-identical.
- 3.1.1 no longer builds with `-Werror` by default, so the GCC workaround was removed.
- A scratch copy with a temporary frame callback loaded level 1 in headless Chromium, with
  assets from `paperpanda.data`, a caught C++ exception and SDL audio opened. Sound was not
  listened to, and no other browser was tried.

### Building for the web

With [emsdk](https://emscripten.org/docs/getting_started/downloads.html), CMake 3.24+ and Ninja:

```bash
./emsdk install 4.0.9 && ./emsdk activate 4.0.9 && source ./emsdk_env.sh   # in the emsdk folder
emcmake cmake --preset web-release                                         # in the game folder
cmake --build --preset web-release
```

Output is `build-web-release/paperpanda.{html,js,wasm,data}`. `web-debug` works the same way.

Browsers will not load the game from a `file://` path, so serve the folder:

```bash
python3 -m http.server 8000 -d build-web-release   # then open http://localhost:8000/paperpanda.html
```

Native presets are optional (`cmake --preset native-release`, `cmake --build --preset
native-release`, `ctest --preset native-release`); the existing `cmake -S . -B build` commands
still work.

## Results: Phase 3 (December 28, 2026)

- `Game::tick()` runs one frame. `Game::run()` loops on it natively, and
  `src/platform/PlatformWeb.cpp` calls it from `emscripten_set_main_loop`.
- The HUB menu has no **Quit** in the browser.
- In headless Chromium, scripted key presses went HUB, boat, map, level select, then completed
  level 1 of the Bamboo Forest and started level 2, with no console errors. The script read the
  panda's position from a log line added to a scratch copy. Levels 2 to 5 were not played.
- A missing data file logs `Fatal: ...` to the browser console.
- Fixed from Phase 2: deleting an asset did not repackage `paperpanda.data`.

Known until later phases: saves are lost on reload (Phase 6); the page is Emscripten's default
shell (Phase 7); the game still tries to size its own window, and browser key conflicts are not
handled (Phase 4).

## Results: Phase 4 (December 28, 2026)

### What changed

- `platform::Rules` says whether the game owns its window, whether the browser keeps some keys, and
  which extra pause key there is. Native tests run the real `Game` with the browser's rules.
- `web/shell.html` is a minimal page: the canvas fills the window and the game letterboxes itself
  inside it, at the display's pixel density. Phase 7 builds the real page on top of it.
- In the browser the game no longer sizes its window, and Settings has no **Window size** or
  **VSync** row. VSync off would replace display-paced frames with a `setTimeout` loop. The saved
  desktop values are left alone.
- Hiding the window or tab now pauses a level and releases held keys, on both platforms. Time spent
  hidden is not replayed.
- **P** pauses and goes back like Escape in the browser, unless the player has bound P to an action.
- Ctrl, Alt, Command/Windows and F1–F12 can't be bound in the browser. A save that binds one gets
  that action's default back.
- Integer scaling falls back to fit when the canvas is smaller than 640×360, instead of drawing
  nothing.

### Evidence

- Native: 498 of 498 tests in GCC Debug, GCC Release, Clang Debug and GCC with ASan/UBSan.
- Headless Chromium, using a scratch copy with temporary logging and a key that starts level 1:
  - The canvas matched the window at 1280×720, 900×800 and 500×300 and through live resizes, with a
    2560×1440 backing store at 2×. A click hit the right button at 1× and 2×.
  - Arrows and Space were cancelled, held or repeated, and a page made scrollable did not move.
  - Simulated blur and hidden-tab events paused level 1 and released a held key.
  - A one-second key press on the HUB walked 120–124 px with animation frames paced by a timer. The
    headless browser drew at most 60 frames a second, so 120 Hz and above were **not** exercised.

### Not verified

Firefox, Safari and Edge; real high-refresh and high-DPI displays; a physical trackpad; a real tab
switch (the events were simulated); arrow diagonals in combat.

### Known limits

- The game cancels every key it receives, so F5, F12 and Ctrl/Command shortcuts that a page is
  allowed to block do nothing while it has focus.
- In-game fullscreen and browser fullscreen are not reconciled yet (Phase 7).
- Fatal errors appear only in the browser console until Phase 7.

## Results: Phase 5 (December 28, 2026)

### What changed

- The web build resumes audio from inside key, pointer and touch events. SDL 3.2.8 only retries
  from a timer on browsers that report `navigator.userActivation`, and never retries once audio
  has started, so audio suspended later stayed silent.
- If the browser cannot create an `AudioContext`, the game now starts without sound. Before, a
  constructor that threw stopped the game from starting.
- No build changes were needed for assets. The buffer stays at SDL's default of 2048 frames.

### Evidence

Headless Chromium, served from a `/deep/sub/path/` URL:

- All 148 files under `assets/` are in `paperpanda.data`, byte for byte. No request returned 404
  or higher (favicon ignored) and the console showed no missing-file warnings.
- Blocked autoplay was simulated (context starts suspended, `resume()` refused outside an input
  event). Before the fix it stayed suspended after a key press; after it, audio played.
- A context suspended during play resumed on the next key press.
- With no Web Audio, or a constructor that throws, the game started and logged one audio error.
- In a temporary instrumented copy, levels 1 to 5 loaded in 4 to 11 ms. The menu, forest and boss
  tracks were requested (the boss by moving the panda into its arena), pausing lowered the music
  level to about 30%, and zero music or master volume was silent.
- Buffer: at 60 frames a second no audio blocks were dropped, level loads included. At about
  30 frames a second (software rendering), roughly 10% were late with 2048 frames and 2 to 3%
  with 4096. 4096 would delay every sound effect by about another 45 ms.

### Not verified

Nothing was listened to: output was measured as signal level. Firefox, Safari (including the real
autoplay rule simulated above), Edge and physical audio hardware were not tried.

### Known limits

- If slow machines crackle, set `SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES` to `2048` before opening
  audio on the web (SDL doubles it).
- Music keeps playing while the tab is hidden.
- The resume code uses SDL's internal `Module.SDL3.audioContext`. Check it when updating SDL.
- The browser warns that `ScriptProcessorNode`, which SDL uses, is deprecated.

## Results: Phase 6 (December 28, 2026)

### What changed

- `web/pre.js` mounts IndexedDB storage (IDBFS) at `/libsdl`, reads it before `main()`, and queues
  writes so only one sync runs at a time.
- `SaveStorage` is the one interface between saving and where saves are kept. `SaveFile` calls it
  after it writes, archives or moves a file. On the desktop it does nothing.
- In the browser, unsaved progress is written after 2 seconds, and at once when the tab is hidden.
  The desktop keeps its old save points.
- If browser storage can't be read (or has not answered after 10 seconds), the game says so, still
  runs, and never writes to storage. A failed write shows a message and is retried.
- The save format and the desktop save path are unchanged.

### Evidence

- Native GCC Debug: 510 of 510 tests (12 new).
- Web release build with Emscripten 4.0.9 and Binaryen 123, run in headless Chromium:
  - A changed setting survived a reload and a new browser process. A planted save with coins,
    unlocks, levels, checkpoint, relics, map piece, upgrades, cosmetic, settings and a binding
    kept every value through a load and a rewrite. A version 1 save loaded.
  - A damaged save was recovered from its backup. With both damaged, both were kept for inspection.
  - With `open` throwing, no IndexedDB, `open` never answering and reads failing, the game started
    and the stored save was unchanged afterwards.
  - A simulated quota error showed the message, and the save was written once storage worked again.
  - Progress survived closing the tab 3 seconds after a change, or 0.5 seconds after a simulated
    hidden-tab event. A temporary test hook supplied the progress.

### Not verified

Firefox, Safari and Edge; real private-browsing modes; a real tab switch or a real tab close by
hand; progress earned by playing a level in the browser.

### Known limits

- **A tab closed, reloaded or navigated away right after a change loses that change.** This
  happened in every such trial, because the write to IndexedDB had no time to finish. The autosave
  delay keeps the window to about 2 seconds.
- Two tabs of the game overwrite each other's progress: the last one to save wins.
- The browser can clear site storage, and private windows drop it when closed.
- The database is named `/libsdl`, so other Emscripten SDL games on the same origin share it.
- A desktop save can't be imported into the browser.

## Results: Phase 7 (December 28, 2026)

### What changed

- `web/shell.html`, `shell.css` and `shell.js` make the page: a 16:9 game area, loading progress,
  a Play button, a Fullscreen button, a controls list and error messages. The build copies the
  stylesheet and script beside `paperpanda.html`, so deploy all six files.
- `main()` waits for the Play button, so the game starts, and opens audio, inside a click or
  key press.
- The page owns fullscreen. The Settings row and F11 ask it through `platform::PageScreen`. The
  saved desktop fullscreen choice is neither applied nor changed in the browser.
- The page stops the fullscreen event reaching SDL. When SDL saw it, the canvas stopped resizing
  and the picture stretched on screens that are not 16:9.
- Where the browser has Keyboard Lock, Escape goes to the game in fullscreen. Elsewhere the page
  says to pause with P.
- Without WebGL or WebAssembly exceptions, or from `file://`, the page explains instead of starting.

### Evidence

- Native: 513 of 513 tests in GCC Debug, GCC Release, Clang Debug and GCC with ASan/UBSan
  (3 new), with no compiler warnings.
- Web release build with Emscripten 4.0.9, in headless Chromium, served from a subpath:
  - A slowed download moved the progress bar. Missing `.wasm`, `.data` and `.js` files, `file://`,
    a missing `WebAssembly.Tag`, disabled WebGL and a simulated lost context each showed a message.
  - Pressing Enter on Play started the game with a running audio context.
  - The canvas buffer matched its on-screen size in and out of fullscreen at 1x and 2x, including
    16:10 and wide screens.
  - The button, the Settings row and F11 entered and left fullscreen. A saved setting survived a
    reload.

### Not verified

Firefox, Safari and Edge; holding Escape under Keyboard Lock; fullscreen on a real monitor; a real
network failure partway through a download; audible sound.

### Known limits

- The controls list on the page shows the default keys, not rebound ones.
- Pixel scaling set to Integer draws at 1x with a wide border while the game area is smaller
  than 1280x720.
- The page hides SDL from fullscreen events. Recheck this when updating SDL.

## Results: Phase 8 (December 28, 2026)

### What changed

- `tests/web/` has a Playwright smoke test and a profiler. See `TESTING.md`.
- CI builds the web target and runs the smoke test. Firefox and WebKit may fail without failing
  the workflow until they have passed there once. CI itself has not run yet.
- Fixed: `main()` did not run inside the Play click, despite what Phase 7 recorded. Emscripten
  starts it from a timer while `Module.setStatus` exists. The page now removes `setStatus` first.

### Compatibility

| | Chromium 1243 | Firefox 162 | WebKitGTK 2.52.6 | Safari | Edge |
| --- | --- | --- | --- | --- | --- |
| Load, Play, draw | Pass | Pass | Pass | Not tested | Not tested |
| Keyboard; setting kept across reload | Pass | Pass | Pass | Not tested | Not tested |
| Walk to boat, start level 1 | Pass | Pass | Pass | Not tested | Not tested |
| Audio context running after Play | Pass | Pass | Pass | Not tested | Not tested |
| Fullscreen button | Not rerun (Phase 7) | Pass | Pass | Not tested | Not tested |

Chromium ran headless under Playwright. Firefox and WebKitGTK ran under Selenium on a virtual
display and sound device. WebKitGTK shares Safari's engine but is not Safari.

Nowhere tested: audible sound, combat, levels 2 to 5, mouse menus, a real tab switch, high-refresh
or high-DPI displays.

### Performance

Chromium with software rendering on a 2-core Linux container. **Frame rates from it say nothing
about real hardware**; the game's own cost per frame is the more useful figure.

| Measure | Full speed | CPU slowed 4x |
| --- | --- | --- |
| Click Play to started | about 0.2 s | about 0.6 s |
| Frame cost in level 1, median / 95th percentile | 0.3 / 0.5 ms | 1.4 / 5.4 ms |
| Page ready at 10 Mbit/s | about 3.7 s | about 3.8 s |

- Download: 4.1 MB uncompressed, 1.75 MB with gzip, 1.25 MB with Brotli. Serve it compressed
  (Phase 9).
- WebAssembly memory stayed at 17.4 MB through 21 visits to level 1. The JavaScript heap went from
  2.7 to 3.0 MB.

## Results: Phase 9 (December 28, 2026)

### What changed

- `cmake --build --preset web-release --target dist` writes a static site to `dist/`
  (`cmake/PackageWeb.cmake`): `index.html`, and everything else in `build/<hash>/`.
- `web/shell.js` sets `locateFile`, so the `.wasm` and `.data` load from the script's folder.
- Cache rules for Netlify and Cloudflare Pages (`web/host/_headers`) and Vercel
  (`web/host/vercel.json`); a manually started GitHub Pages workflow.
- CI packages `dist/` and runs the Chromium smoke test against it as well.
- The smoke tests accept a packaged folder (`PP_WEB_DIR`) or a deployed site (`PP_URL`).
- New `README.md` and `docs/WEB.md`.

### Evidence

- Clean clone: `dist` built with the documented commands and Emscripten 4.0.9; native-release
  preset, 513/513 tests passed.
- Chromium smoke tests, 5/5 each: unpackaged build, `dist/` under `/game/`, and `dist/` served by
  `wrangler pages dev` (Cloudflare's local emulator) through `PP_URL`.
- In that emulator: `.wasm` was `application/wasm` with Brotli; files under `build/` were
  `immutable`; `index.html` was revalidated; `.data` was not compressed.
- Redeploy over the same address with a changed file: the new folder loaded, with no failed
  requests, and the saved volume was kept. In 5 of 6 runs a further change was also saved; in the
  first run the value stayed at the old setting. The cause was not found (a missed key press is the
  likely one).

### Not verified

- **No public deployment.** No host account was available, so the phase's "done when" is open.
- The GitHub Pages workflow and the CI changes have not run.
- Netlify and Vercel config and CLI commands, and compression on any real host.
- Firefox and WebKit against `dist/`.

### Known limits

- On GitHub Pages `index.html` may be cached briefly after a release and point at removed files.
- A page left open across a release has already loaded its files; no update prompt is shown.
