# Database schema

Status: design. The first migration arrives in Phase 2 as `backend/migrations/0001_accounts.sql`.
Times are Unix seconds, UTC.

```sql
CREATE TABLE accounts (
  id            TEXT PRIMARY KEY,           -- random UUID, never reused
  username      TEXT NOT NULL,              -- as typed
  username_key  TEXT NOT NULL UNIQUE,       -- lower-cased
  password_hash BLOB NOT NULL,
  password_salt BLOB NOT NULL,
  hash_params   TEXT NOT NULL,              -- e.g. scrypt,n=16384,r=8,p=5
  created_at    INTEGER NOT NULL
);

CREATE TABLE sessions (
  token_hash   BLOB PRIMARY KEY,            -- SHA-256 of the cookie token
  account_id   TEXT NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
  created_at   INTEGER NOT NULL,
  last_seen_at INTEGER NOT NULL,            -- updated at most daily
  expires_at   INTEGER NOT NULL
);
CREATE INDEX sessions_account ON sessions(account_id);

CREATE TABLE saves (
  account_id       TEXT NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
  slot             TEXT NOT NULL DEFAULT 'main',
  revision         INTEGER NOT NULL,
  data             TEXT NOT NULL,
  previous_data    TEXT,                    -- the write before this one
  preserved_data   TEXT,                    -- the save before the last replace
  last_mutation_id TEXT NOT NULL,
  updated_at       INTEGER NOT NULL,
  PRIMARY KEY (account_id, slot)
);
```

A new account has no `saves` row; the API reports revision 0.

`previous_data` guards against a bad write, but the next upload, seconds later, replaces it. It cannot
undo a New Game or a wrong conflict choice, so `preserved_data` is written only on `replace`.
Restoring either is a manual operation for now.

## Writing a save

One conditional statement, so concurrent writers cannot both win. D1 takes numbered parameters:
?1 replace (0 or 1), ?2 data, ?3 mutation ID, ?4 now, ?5 account ID, ?6 base revision.

```sql
UPDATE saves SET
  preserved_data = CASE WHEN ?1 THEN data ELSE preserved_data END,
  previous_data = data, data = ?2, revision = revision + 1,
  last_mutation_id = ?3, updated_at = ?4
WHERE account_id = ?5 AND slot = 'main' AND revision = ?6 AND last_mutation_id <> ?3
RETURNING revision;
```

The first write (`baseRevision` 0) is `INSERT ... ON CONFLICT DO NOTHING`. No row returned means: read
the row, and answer success if `last_mutation_id` matches, else 409.

## Sessions

A session is valid if `expires_at > now` and `created_at + 90 days > now`. Expired rows of an account
are deleted when it next logs in.

## Room for later

| Feature | How |
|---|---|
| Username change | update `username` and `username_key`; everything else uses `id` |
| Account recovery | new table of hashed recovery codes or emails |
| Several devices | already several sessions; add a label column |
| More worlds | inside `data`; no schema change |
| Save history | new `save_history` table |
| Slots | `saves.slot` |
| Deletion | delete the account row; sessions and saves cascade |

Rate-limit counters live in the Durable Object's own SQLite storage, not in D1, and are deleted when
their window ends.
