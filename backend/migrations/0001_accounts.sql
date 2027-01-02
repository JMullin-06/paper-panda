-- Accounts, sessions and saves. See docs/accounts/SCHEMA.md. Times are Unix seconds, UTC.
-- Never edit an applied migration: add the next number instead.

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
