# Accounts roadmap

One phase at a time, on `login-development`, each delivered as `phase-NN-short-name.patch`. Every
phase keeps native and web builds working, adds tests, updates these documents and stops for review.

| Phase | Work | Done when |
|---|---|---|
| 1 | Audit and architecture (these documents) | Every requirement is covered; no source changed |
| 2 | Backend foundation: `backend/` (TypeScript, Wrangler, Vitest in the Workers runtime), migration 0001, routing, validation, errors, headers, `functions/api/[[path]].ts`, preview and production settings, CI job, production guard in the deploy workflow, temporary scrypt probe | Local tests pass; the probe works on the Free plan in production and is removed |
| 3 | Register, login, session, logout, session tag, scrypt, decoy hash, rate limits, local HTTPS | Tests: duplicate names in any case, simultaneous signup, injection strings, oversized bodies, generic errors, throttling, expiry, revoked token, bad origin |
| 4 | `AccountService` (web, unavailable, fake), login and create screens, HTML inputs, SDL keyboard hint, art script, loading hint | Headless screen tests; Playwright for inputs and double submit |
| 5 | Startup flow: split the `Game` constructor, session check, retry, one active tab, `PP_ACCOUNTS` if chosen | Reload, new context with a kept cookie, expired session, offline start, second tab; smoke tests log in |
| 6 | `GET` and `PUT /api/save`, validation, revisions, replay, preserved copy | Isolation, concurrency, stale, replay, session change, malformed, oversized and worst-case saves |
| 7 | Game sync: serialization to strings, per-account cache, queue, flush, conflict screen, import | Delays, failures, reordering, 409; empty never replaces cloud; restart while offline |
| 8 | Logout in both pause menus, confirmation, full reset | Two accounts repeatedly, nothing leaks |
| 9 | End to end on Chromium, Firefox and WebKit; sanitizers; review of headers, cookies, logs and dependencies | Findings fixed |
| 10 | Deploy migrations, Worker, then Pages; secrets; live HTTPS check; operations, backup and troubleshooting docs | Full acceptance cycle on the live site |

## Progress

- Phase 1: done.
- Phase 2: done. The scrypt probe succeeded on the Free plan in production and was deleted. Times
  seen by the caller (not CPU time): without hashing, 10 of 10, median 58 ms, slowest 305 ms; hashing
  one at a time, 30 of 30, median 236 ms, slowest 513 ms; 10 at once, 10 of 10, median 1813 ms,
  slowest 1821 ms.
- Phase 3: done in code and local tests. The cookie has been checked over local HTTPS with curl, not
  yet in a browser.
- Phase 4: done. Login and create-account screens, behind the `PP_ACCOUNTS` CMake option (off by
  default until Phase 5 settles the hosts without a backend). Signing in goes to the HUB with this
  browser's save; a reload asks again. Browser tests answer the API themselves and ran on Chromium
  only. CI does not build with `PP_ACCOUNTS` yet.

- Phase 5: done. The game opens by checking the session; the save is neither read nor written
  until signed in. Retry screen, one active tab, `PP_ACCOUNTS` on by default (off for GitHub Pages).
  Browser tests use a stand-in API and ran on Chromium only. Against the real local backend only the
  session check of a logged-out browser was seen working; the real cookie across a restart has not
  been checked in a browser.

- Phase 6: done. `GET` and `PUT /api/save` with validation, revisions, retry safety and the preserved
  copy. No migration was needed. The game does not call them yet. Writes are not rate limited.

- Phase 7: done. The game loads the account's save and syncs it: per-account cache, retries,
  conflict question, one-time import of the anonymous save after creating an account. Register,
  upload, browser restart, second browser and stale write were run against the real local backend.

- Phase 8: done. Log out from either pause menu, with confirmation, flush, server logout, a warning
  when progress can't be sent, and a full reset between players.

- Phase 9: done except Firefox and WebKit, which are left to CI. Security review: added the page's
  security headers (`web/host/_headers`), a save write limit, a patched `ws` in local tooling;
  removed an inline handler; the import question is asked again if the page closed on it.
  End-to-end test against the real local backend added (`tests/web/e2e/`).

## Needed from the repository owner

| Before | What |
|---|---|
| Phase 2 | Cloudflare login to run the probe; the preview database and binding (SETUP.md) |
| Phase 10 | The production database, and an API token with Workers and D1 edit rights for the workflow |
| Phase 2 | If the probe fails: choose Workers Paid (about US$5 a month) or a weaker hash, with its risk explained |
| Phase 4 | A web build baseline (ARCHITECTURE.md §14) |
| Phase 5 | What to do about hosts without a backend (ARCHITECTURE.md §12) |

The scrypt probe is deployed by hand as its own temporary Worker, not through the Pages workflow.
