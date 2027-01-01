# Account API: development and setup

The API is a Worker in `backend/`. The game reaches it at `/api/` through the Pages Function in
`functions/`. Accounts and saves work (API.md); the game starts syncing saves in Phase 7.

The Worker includes a Durable Object, `AuthGuard`, which hashes passwords and counts attempts.
Deploying the Worker creates it from `wrangler.jsonc`; there is nothing to add in the dashboard.
An already deployed Worker needs deploying again to get accounts.

You need Node.js 22 or newer.

## Test

```bash
cd backend
npm ci
npm run typecheck
npm test
```

The tests run in Cloudflare's runtime (workerd) with a throwaway database. They need no account.

## Run locally

Build the web game first (`docs/WEB.md`), so that `dist/` exists. Then, in one terminal:

```bash
cd backend
npm run migrate:local
npm run dev
```

and once that says it is ready, in another, from the repository root:

```bash
backend/node_modules/.bin/wrangler pages dev dist --service API=paper-panda-api \
  --local-protocol https --port 8788 --compatibility-date 2026-12-01
```

Open <https://localhost:8788/api/health> and accept the self-signed certificate. It should show
`{"ok":true}`. The page's binding should be listed as `connected`.

### Try an account

With both servers running:

```bash
curl -k -c cookies.txt https://localhost:8788/api/register \
  -H 'Origin: https://localhost:8788' -H 'X-PP-Request: 1' -H 'Content-Type: application/json' \
  -d '{"username":"Panda_1","password":"correct horse battery"}'
curl -k -b cookies.txt https://localhost:8788/api/session
```

The first prints the new account; the second prints it again, from the cookie. `cookies.txt` holds a
live session, so delete it afterwards.

## The login screens

Web builds have them unless made with `-DPP_ACCOUNTS=OFF`:

```bash
emcmake cmake --preset web-release -DPP_ACCOUNTS=ON   # ON matters only in an old build folder
cmake --build --preset web-release --target dist
```

CMake remembers the option in the build folder; pass `-DPP_ACCOUNTS=OFF` to go back. Run the game
with both servers as above (`https://localhost:8788`). The browser tests need no servers:

```bash
cd tests/web
npx playwright test login.spec.js startup.spec.js
```

For a build without the screens, set `PP_ACCOUNTS=0` when testing.

### End to end, against the real API

With `npm ci` done in `backend/` and `dist/` built, from `tests/web/`:

```bash
npx playwright test -c playwright.e2e.config.js --project=chromium
``` The Cloudflare workflow turns it on for the
`login-development` preview only.

## Set up Cloudflare (once)

Do **preview** first. Run these in `backend/`.

```bash
npx wrangler login
npx wrangler d1 create paper-panda-preview      # and later: paper-panda, for production
```

Each prints a database ID. Put it and the site's address into the environment, then create the
deploy configuration, the tables and the Worker:

```bash
export D1_DATABASE_ID=...                        # PowerShell: $env:D1_DATABASE_ID = "..."
export ALLOWED_ORIGIN=https://login-development.paper-panda.pages.dev
npm run config -- preview
npx wrangler d1 migrations apply DB --remote -c wrangler.deploy.json --env preview
npx wrangler deploy -c wrangler.deploy.json --env preview
```

`ALLOWED_ORIGIN` is the exact address players use: `https`, no path, no trailing slash. Check the
preview address in the dashboard; it differs if the project's `pages.dev` name does.

For production, repeat with `paper-panda`, its ID, the live address and `production`.
`wrangler.deploy.json` is ignored by git.

### Connect the Pages project

In the dashboard: **Workers & Pages → paper-panda → Settings → Bindings → Add → Service binding**.
Choose the environment, name the variable `API` and select the Worker:

| Environment | Worker |
|---|---|
| Preview | `paper-panda-api-preview` |
| Production | `paper-panda-api` |

A binding takes effect at the next deployment. Until one exists, `/api/` answers 503 and the game is
served as before.

### Deploy a preview of the site

**Actions → Deploy Browser Game to Cloudflare Pages → Run workflow**, choosing the branch. `main`
is production; every other branch is a preview. A branch without this guard in its copy of the
workflow still publishes to production, so check before choosing it.

Then open `<preview address>/api/health`.

## Secrets

None are needed yet. Local ones go in `backend/.dev.vars` (ignored by git), deployed ones are set with
`wrangler secret put`. Database IDs and addresses are not secrets, but stay out of the repository.
