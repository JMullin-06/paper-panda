# Account API

Status: every endpoint below works. The game loads and syncs its save through them.

Same origin as the game, under `/api`. JSON in and out. Every response has `Cache-Control: no-store`.

## Common rules

| Rule | Applies to |
|---|---|
| `Origin` equals the configured origin | every `POST` and `PUT` |
| `Content-Type: application/json` and `X-PP-Request: 1` | every `POST` and `PUT` (logout sends `{}`) |
| `X-PP-Session-Tag` matches the cookie's session | `PUT /api/save`, `POST /api/logout` |
| Body at most 61,440 bytes (60 KiB) | every request |

The account always comes from the session cookie. No request names an account. Unknown body fields
are rejected.

Errors are always:

```json
{ "error": { "code": "invalid_credentials", "message": "Wrong username or password." } }
```

| Status | `code` | Meaning |
|---|---|---|
| 400 | `invalid_request` | bad JSON, field or save document |
| 401 | `invalid_credentials` | login failed, for either reason |
| 401 | `unauthenticated` | no valid session |
| 403 | `forbidden` | origin or header check failed |
| 409 | `username_taken` | register |
| 409 | `revision_conflict` | stale save; body also has `"revision": n` |
| 409 | `session_changed` | session tag does not match |
| 413 | `too_large` | body over the limit |
| 415 | `unsupported_type` | not JSON |
| 429 | `rate_limited` | with `Retry-After` in seconds |
| 404 | `not_found` | unknown path |
| 405 | `method_not_allowed` | with `Allow` |
| 500 | `internal` | no detail |
| 503 | `unavailable` | the API or its database can't be reached |

The checks run in this order: path and method, origin and `X-PP-Request`, content type, size, JSON.

## Endpoints

### `GET /api/health`

200 `{ "ok": true }` once the database and its tables answer, otherwise 503. No session needed.

### `POST /api/register`

```json
{ "username": "Panda_1", "password": "correct horse battery" }
```

201, session cookie, `{ "accountId": "<uuid>", "username": "Panda_1", "sessionTag": "..." }`.
Errors: 400, 409 `username_taken`, 429. Rules: ARCHITECTURE.md §5.1.

### `POST /api/login`

Same body. 200, a new session cookie, same response as register. Errors: 400, 401
`invalid_credentials`, 429.

### `GET /api/session`

200 `{ "accountId", "username", "sessionTag" }`, or 401.

### `POST /api/logout`

Body `{}`. 204 and the cookie cleared. Also 204 if the session had already ended. Errors: 403, 409
`session_changed` (the tag is missing or belongs to another session: nothing is revoked).

### Limits

Counted for each client address (IPv6 by /64). A 429 carries `Retry-After`.

| What | Limit |
|---|---|
| Failed logins, one username | 5 in 15 minutes; a 2 s pause after the third and 4 s after the fourth |
| Failed logins, all usernames | 30 in 15 minutes |
| Attempts to register, with valid fields | 5 in an hour |

A login with a name or password that breaks the rules gets 401 without being counted, since no
account can have it.

### `GET /api/save`

200 `{ "revision": 4, "data": { ...save.json... } }`. A new account gets `{ "revision": 0,
"data": null }`. Errors: 401.

### `PUT /api/save`

```json
{ "baseRevision": 4, "mutationId": "<uuid>", "replace": false, "data": { "version": 3, "progress": {} } }
```

200 `{ "revision": 5 }`.

- The write happens only if `baseRevision` is the stored revision; otherwise 409
  `revision_conflict`.
- If `mutationId` equals the last one applied, the stored revision is returned and nothing changes.
  Only the last is remembered: an older retry gets 409, which is safe.
- `replace: true` (New Game, "Keep this device's") first copies the current save to
  `preserved_data`. It still needs the right `baseRevision`.
- `data` must be an object with `version` 1 to 3 and a `progress` object; `settings` and `bindings`,
  if present, are objects. Field types, string lengths, list sizes and nesting depth are bounded
  (`backend/src/savedata.ts`): strings and keys 64, entries per list or object 512, depth 6. Unknown
  fields are kept if within those bounds. A new save version must be accepted here before the game
  that writes it is released.
- At most 30 writes a minute per account, then 429 with `Retry-After`.
- Errors: 400, 401, 409 `revision_conflict` or `session_changed`, 413, 429.

Errors: 400, 401, 403, 409, 413, 415.
