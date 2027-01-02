# Accounts, login and cloud save: architecture

Status: the backend foundation and accounts (Phases 2 and 3) exist. Screens and cloud save are still
design.
See [ROADMAP.md](ROADMAP.md), [API.md](API.md), [SCHEMA.md](SCHEMA.md) and [SETUP.md](SETUP.md).

Audited on 29 December 2026 at commit `56e9365` (`login-development`, `main`, `hub-development` and
`web-development` all pointed to it). Where this document and the code disagree, the code wins.

## 1. Requirements

| Area | Requirement | Met by | Phase |
|---|---|---|---|
| Login screen | First screen of the browser game, original paper/fantasy art, username, password, Login, distinct "Create Account" card, errors for bad credentials, network and other, loading state, no double submit | §6 | 4 |
| Create account | Username, password, confirmation, way back; unique ignoring case; documented rules; validated on client and server; errors leak nothing | §5.1, §6, API.md | 3, 4 |
| Persistent login | Survives refresh and restart; checked at startup; bad session returns to login; logout revokes on the server; no credential in script-readable storage | §5.2, §7 | 3, 5 |
| Cloud save | Load after login; debounced autosave and important events; same save format; account from the session; validated; failures never damage a good save; empty never replaces non-empty; offline queue; revisions; tabs and devices defined | §8 | 6, 7 |
| Logout | Pause menu with confirmation; stop play and saving, flush, revoke, clear memory, return to login; deletes no account or cloud save | §9 | 8 |
| Security | Salted hashes, no custom crypto, constant-time comparison, parameterized SQL, rate limits without lockout, generic errors, no stack traces, size limits, CSRF and origin checks, HTTPS and headers, sessions that expire, minimal data, no secrets in the repo, no password logging | §10 | 2, 3, 9 |
| Infrastructure | Free for a small player base; limits documented | §11 | 2, 10 |
| Schema | Later: username change, recovery, several devices, more worlds, history, deletion | SCHEMA.md | 2 |

Acceptance: create an account (duplicates rejected), log in (bad credentials rejected), play, sync,
refresh and restart and still be logged in with progress, have stale and cross-account writes
rejected, survive interrupted requests, log out and leave nothing for the next player, all over HTTPS
in production.

## 2. The code today

| Fact | Where |
|---|---|
| `main()` calls `platform::runGame()`; CMake picks `PlatformNative.cpp` or `PlatformWeb.cpp`; `Rules` holds per-platform behaviour | `src/main.cpp`, `src/platform/` |
| `Game` owns the `State` enum, menus, HUB, levels, saving and the loop. Its constructor creates the window, loads assets, applies the save and calls `enterHub()` | `src/core/Game.{hpp,cpp}` |
| `isMenu()` depends on the order of `State` | `Game.hpp` |
| Text is SDL's 8x8 debug font; there is no text field | `render/Renderer` |
| Pause entries differ between HUB and level; dispatched by `Game::activatePause` | `ui/screens/PauseScreen` |
| `save.json` version 3: `progress`, `settings`, `bindings`. Position is not saved. Versions 1 and 2 migrate on load. `toJson`/`fromJson` are local to the `.cpp` | `save/SaveFile` |
| Writes use `.tmp`, `.bak` and rename. A damaged file is renamed, not deleted | `save/SaveFile.cpp` |
| `SaveStorage` is the persistence seam (`readable`, `commit`, `takeFailure`) | `save/SaveStorage.hpp` |
| The browser autosaves 2 s after `saveDirty_` is set. Level events, purchases and equips save at once; `enterHub()` saves if dirty | `Game.cpp` |
| New Game archives the old file, if it holds progress | `Game::startNewGame` |
| IDBFS is mounted at `/libsdl`; `main()` waits for it; hidden or closing pages call `ppFlushSaves` | `web/pre.js`, `PlatformWeb.cpp` |
| The page has a loading screen with a Play button (it unlocks audio). Its hint says progress stays in this browser | `web/shell.{html,js}` |
| No network code, `functions/` folder, Wrangler configuration or backend exists | |

### Found during the audit

These were not in the handoff and change later phases.

1. **A manual deploy from any branch published to production** (`--branch=main` was hard-coded).
   Fixed in Phase 2: the deployment follows the branch, so only `main` is production. Branches that
   don't have the fix still behave the old way.
2. **Static hosts would stop working.** `pages.yml` deploys to GitHub Pages, and `docs/WEB.md` covers
   Netlify and Vercel. None has a backend, so a mandatory login screen could never be passed. See §12.
3. **SDL listens for keys on the whole window by default** (SDL 3.2.8,
   `SDL_emscriptenevents.c`). HTML inputs need `SDL_HINT_EMSCRIPTEN_KEYBOARD_ELEMENT` set to
   `#canvas` before the window is created.
4. **The page has an inline handler** (`oncontextmenu` on the canvas). A strict Content Security
   Policy blocks it, so it moves to `shell.js`.
5. **`_headers` covers static files only.** Function responses set their own headers in code.
6. **CI runs on pull requests and on pushes to `main`.** Pushes to `login-development` run nothing
   unless a pull request is open.
7. **Browser tests read a fixed save path** and go straight into the game. Both change in Phase 5.
8. **`ppFlushSaves` writes locally only.** It must also start the cloud flush.

## 3. Overview

```
Browser                                       Cloudflare
+----------------------------+   same origin  +--------------------------+
| Game (C++/WASM)            |                | Pages: static files      |
|   AccountService --fetch---+--- /api/* ---->| Pages Function (proxy)   |
|   SaveFile -> IDBFS cache  |                |   | service binding      |
| HTML inputs over the canvas|                | API Worker (backend/)    |
+----------------------------+                |   | Durable Object       |
  cookie: __Host-pp_session                   |   |   (scrypt, limits)   |
                                              |   D1 (accounts, saves)   |
                                              +--------------------------+
```

## 4. Decisions

| Area | Choice | Why | Rejected |
|---|---|---|---|
| Hosting | Pages Function at `/api/*` forwarding to a separate Worker | One origin: a simple cookie and no CORS. A Pages project cannot define a Durable Object | Worker on another origin (cross-site cookies); own server with PostgreSQL (cost, upkeep) |
| Database | D1 | Relational, unique constraints, migrations | KV (eventually consistent); a Durable Object per user (harder uniqueness and administration) |
| Hashing | `node:crypto` scrypt, N=2^14, r=8, p=5, 16-byte salt, in a Durable Object | Built in, memory-hard, one of OWASP's listed scrypt settings. Too slow for the Worker's 10 ms | Argon2id (`node:crypto` on Workers does not support it; a WASM build adds a dependency); PBKDF2 (the runtime is reported to cap it at 100,000 iterations, below OWASP guidance) |
| Sessions | Opaque random token in an `HttpOnly` cookie; server stores its SHA-256 | Survives restarts, unreadable by script, revocable | JWT (hard to revoke); token in browser storage (forbidden) |
| Game to server | `AccountService` interface; web uses `fetch` through `EM_JS`, polled each frame; native says "unavailable"; tests use a fake | Browser handles cookies; no ASYNCIFY; screens testable natively | Emscripten Fetch; blocking calls |
| Text entry | HTML `<input>` elements over the game-drawn art | Password managers, paste, accessibility; no password in game memory | Canvas text fields |
| Sync | Local cache first, then a coalesced upload | Few database writes, play never waits | Upload on every 2 s autosave |
| Conflicts | Optimistic revision; the player chooses; no merge | A stale write cannot win silently | Last write wins; automatic merge |
| Persistence | Cookie for identity; IDBFS for cache and unsent changes, one folder per account | No credential on disk | One shared `save.json` |
| Deploy | Existing workflow plus migrations and Worker deploy; separate preview database | Keeps the pipeline | New host |

The Pages service binding is set in the dashboard, per environment, not in a committed Wrangler file
for the Pages project. Such a file would take over the live project's settings, and a binding to a
Worker that did not exist yet would break the current deployment. The Worker's own configuration is
`backend/wrangler.jsonc`.

The hashing choice depends on the Durable Object's longer CPU limit working on the Free plan.
Phase 2's production probe confirmed that it does (ROADMAP.md, Progress). One Durable Object hashes
one password at a time, so ten simultaneous requests took about 1.8 s each as seen by the caller.
Guards are per client address, so only players sharing an address wait for each other.

## 5. Accounts

### 5.1 Rules

- Username: `^[A-Za-z0-9_]{3,16}$`. Unique on its lower-cased form; shown as typed. Not trimmed.
- Password: 10 to 128 Unicode code points after NFC normalization. No trimming, no composition rules.
- Both sides validate. The server's answer is final.

### 5.2 Sessions

- 32 random bytes, sent as `__Host-pp_session; HttpOnly; Secure; SameSite=Strict; Path=/`.
- Expires after 30 days without use, and 90 days after login regardless. `last_seen_at` and the
  cookie's `Max-Age` are refreshed at most daily.
- Every login issues a new token. Logout deletes the row.
- Local development uses HTTPS (`wrangler --local-protocol https`), because browsers differ on
  `Secure` cookies over `http://localhost`. Checked with curl in Phase 3; browsers, WebKit included,
  are checked when the screens exist (Phase 4).

## 6. Screens

- New states `SessionCheck`, `Login`, `Register` and `CloudLoad` are added **after** `Dead`, so
  `isMenu()` keeps its meaning. `ConfirmLogout` joins `isPanel()`.
- The game draws the background, cards and messages. Art is original, made by a new
  `tools/make_login_art.py`.
- Inputs sit over the canvas and follow its letterbox on resize and fullscreen. They use
  `autocomplete="username"`, `current-password` and `new-password`, live in a `<form>` so Enter
  submits, and are removed from the page after login.
- While a request runs, the buttons are disabled and a second submit is ignored.
- Messages: wrong credentials, too many attempts (with the wait), cannot reach the server, and
  "something went wrong". Server text is never shown raw.

## 7. Startup

1. Page loads; the player presses Play.
2. Game builds window and assets but applies no save and enters no HUB.
3. `GET /api/session`. 401: login screen. Network or server error: Retry.
4. `GET /api/save`. Failure: Retry. Gameplay never starts without an answer.
5. Reconcile with this account's local cache (§8.3), apply, enter the HUB.

The constructor builds the window and assets; `startPlaying()` loads the save, applies it
(`applySave`) and enters the HUB. `saveGame()` does nothing before that, so a hidden tab on the
login screen cannot overwrite the save. With accounts, steps 4 and 5
are `CloudSync` (`src/account/`), and the anonymous save is only read for the import. A second tab waits, and reloads when the first closes.

## 8. Cloud save

### 8.1 Local files

```
/libsdl/PaperPanda/PaperPanda/
  save.json                      the anonymous save, left in place
  accounts/<accountId>/save.json cache, same format
  accounts/<accountId>/sync.json baseRevision, pending, mutationId
```

`<accountId>` is used in a path only if it is a well-formed UUID.

### 8.2 Upload

- `saveGame()` writes the cache and marks it pending.
- At most one request is in flight, and at most one starts every 15 s. Changes made meanwhile are
  coalesced into the next.
- Level completion, boss, ability, map piece, purchase, New Game, logout and a hidden page upload at
  once (a `keepalive` request when the page is hidden, hence the 60 KiB limit).
- A retried request keeps its `mutationId` and data. Retries back off from 2 s to 60 s. What was sent
  is kept in `sync.json`: after a restart, a cloud save equal to it means the write arrived.
- A save equal to the cloud's is never a conflict.
- The upload is the compact JSON form of the same document. Serialization is exposed from
  `SaveFile` without changing the format.

### 8.3 Loading and conflicts

| Cache | Cloud revision | Result |
|---|---|---|
| none or clean | any | use the cloud save (new account at 0: fresh game) |
| pending, `baseRevision` equals cloud | same | use the cache, upload it |
| pending, `baseRevision` behind | newer | ask: "Use cloud save" or "Keep this device's" |

"Keep this device's" uploads with the current revision and `replace: true`. A 409 during play opens
the same question.

Rules that stop an empty save winning:

- Nothing is uploaded until the cloud save has been loaded in this session.
- A save without progress (`ProgressState::hasProgress()` false) is never uploaded over one with
  progress, except by an explicit New Game.
- The server rejects a document without a `progress` object. `fromJson` alone would accept
  `{"version":3}` as an empty game.
- An unreadable cache is set aside as today and the cloud copy is used.

### 8.4 Tabs and devices

- **One active tab per browser**, enforced with the Web Locks API. A second tab says the game is
  already open and waits. Two tabs would otherwise overwrite each other's IDBFS files, since each
  syncs its own in-memory copy of the whole folder.
- The server returns a **session tag** (a hash of the token, useless for authentication) at login and
  session check. Writes and logout echo it. If another tab or a later login changed the cookie, the
  tag no longer matches and the request is refused, so one player's data cannot be written into
  another's save. No request names an account.
- Devices are separated by revisions (§8.3).

### 8.5 Other events

- Connection lost: keep playing, queue, retry.
- Session expired: pause and ask for login. The queue uploads only if the same account returns.
- Anonymous save: after **creating** an account, offer once to import it. Never on login. The file is
  kept.
- New Game is a deliberate overwrite, sent with `replace: true`, so the server preserves the old save.
- Settings and key bindings are part of the save and follow the account. Window fields are ignored by
  the browser build, which does not own its window.
- Native builds stay offline, with local saves and no login.

## 9. Logout and account switching

Confirm, stop gameplay and new saves, flush, `POST /api/logout`, clear memory, show login.

- The entry is the last row of both pause menus, only with accounts.
- Cannot flush: warn. If confirmed, the pending cache stays on this device under that account only.
- Cannot reach logout: say so and allow retry. The cookie is still valid, so the game must not
  pretend the player is logged out.
- After a clean flush and logout, delete that account's cache.
- Reset progress, settings, key bindings (to defaults), HUB position, clock, level session, map reveal,
  `mapPiecesSeen_`, selected tabs, messages and the sync queue.

A cache left after a failed flush holds game progress, not credentials, and is readable by anyone who
can use that browser profile.

## 10. Security

- **Passwords:** salted scrypt, parameters stored per account, `timingSafeEqual`. Unknown usernames
  verify against a decoy hash so timing does not reveal them. Never logged.
- **SQL:** bound parameters only.
- **CSRF and origin:** `SameSite=Strict`, exact `Origin` match, `Content-Type: application/json` and
  an `X-PP-Request: 1` header on writes. CORS is not enabled and is not treated as authentication.
- **Save writes:** 30 a minute per account, counted in memory in the Durable Object named for the
  account, so an eviction resets the count.
- **Rate limits:** in the Durable Object named for the client IP (IPv6 by /64). Login: 5 failures per
  IP and username per 15 minutes with growing delay, 30 per IP. Signup: 5 per IP per hour. No account
  is ever locked for everyone.
- **API Worker exposure:** `workers_dev = false` and no preview URLs or routes, so it is reachable
  only through the binding.
- **Errors and limits:** fixed error codes, no stack traces, 60 KiB request limit checked while
  reading, `Cache-Control: no-store`.
- **Page headers:** HSTS, `X-Content-Type-Options: nosniff`, `Referrer-Policy: no-referrer`,
  `frame-ancestors 'none'`, and a CSP allowing own scripts and `'wasm-unsafe-eval'`. Verified against
  the real build in Phase 9.
- **Data kept:** username, hash, salt, session times and the save. No email. IP addresses appear only
  in short-lived rate-limit counters.

## 11. Cost, performance and limits

Free-tier figures checked on 29 December 2026 against Cloudflare's documentation. Check again before
deploying. Daily limits reset at 00:00 UTC.

| Service | Free limit | Past it |
|---|---|---|
| Workers and Pages Functions | 100,000 requests a day, 10 ms CPU each | `/api` fails until reset; static files unaffected |
| D1 | 5 million rows read and 100,000 written a day; 500 MB per database; 7 days of point-in-time recovery | queries fail until reset |
| Durable Objects (SQLite only) | 100,000 requests and 13,000 GB-s a day; 100,000 rows written | operations fail until reset |

- Estimate, not measured: one upload every 15 s is 240 an hour. At one or two rows written each, D1
  allows very roughly 200 to 400 player-hours of nonstop saving a day. Real play saves far less.
- Estimate: with all eight islands built, a save stays under about 20 KiB compact, inside the
  60 KiB limit. Phase 6 adds a test with a worst-case save.
- Sign-in costs one scrypt run (16 MiB). One Durable Object runs them one at a time per IP.
- The game never blocks on the network after startup.

## 12. Migration and compatibility

- Existing browser saves are untouched and can be imported into a new account.
- Save version stays 3. The server accepts 1 to 3. A future version 4 must be added to the server
  **before** a client that writes it ships.
- Database changes are numbered D1 migrations, additive where possible, applied before the Worker.
- Rollback: redeploy the previous Pages build and Worker. Old clients keep using `save.json`.
- Hosts without a backend (decided in Phase 5): the CMake option `PP_ACCOUNTS` is on by default for
  web and off in `pages.yml`. Self-hosted static builds must pass `-DPP_ACCOUNTS=OFF`.

## 13. Known limitations

- No password recovery, since no email is collected.
- Signup reveals that a username is taken.
- The server checks a save's shape and size, not whether the progress was earned.
- Guessing spread over many addresses is only partly limited.
- One preserved copy, not a history.
- Preview deployments need their own database and allowed origin.

## 14. Baseline before any change

| Check | Result at `56e9365` |
|---|---|
| `cmake --preset native-debug`, build, `ctest --preset native-debug` (GCC 13.3, Ubuntu 24.04) | 517 of 517 passed: 315 unit, 119 integration, 83 system. One compiler warning, in SDL's own code |
| `web-release` build and Playwright tests, measured at `0f4793e` (Phase 3, no game changes) | Built with Emscripten 4.0.9; 6 of 6 passed on Chromium |

Record the web result before Phase 4 by running the commands in `docs/WEB.md` and
`docs/TESTING.md`, or from a CI run.
