// What a save may look like: the format of src/save/SaveFile.cpp, versions 1 to 3. The server
// can't tell whether progress was earned; it keeps out what the game could not read back, and
// anything far larger than the game writes. Fields it doesn't know are allowed within the
// general bounds, so a new field in the same version does not stop saving.
import type { JsonObject } from './validate';

const MAX_DEPTH = 6; // data.progress.levels.<key>.coins[i] is the deepest the game goes
const MAX_STRING = 64;
const MAX_ENTRIES = 512;
const INT32 = 2 ** 31 - 1;

type Check = (value: unknown) => boolean;

const isObject = (value: unknown): value is JsonObject =>
  typeof value === 'object' && value !== null && !Array.isArray(value);

const bool: Check = (value) => typeof value === 'boolean';
const num: Check = (value) => typeof value === 'number' && Number.isFinite(value);
const int: Check = (value) => Number.isInteger(value) && Math.abs(value as number) <= INT32;
const str: Check = (value) => typeof value === 'string';
const list = (item: Check): Check => (value) => Array.isArray(value) && value.every(item);
const map = (item: Check): Check => (value) => isObject(value) && Object.values(value).every(item);
/** An object whose named fields, where present, pass their checks. */
const fields = (shape: Record<string, Check>): Check => (value) =>
  isObject(value) &&
  Object.entries(shape).every(([name, check]) => !Object.hasOwn(value, name) || check(value[name]));

const level = fields({
  complete: bool,
  coins: list(int),
  secrets: list(int),
  brokenWalls: list(int),
  hearts: list(int),
  bossDefeated: bool,
  checkpoint: int,
});

const progress = fields({
  coins: int,
  lastPlayed: str,
  abilities: map(bool),
  weapons: map(str),
  levels: map(level),
  relics: list(str),
  relicsSpent: int,
  mapPieces: list(str),
  upgrades: map(int),
  cosmetics: list(str),
  equipped: str,
});

const settings = fields({
  masterVolume: num,
  musicVolume: num,
  sfxVolume: num,
  fullscreen: bool,
  windowWidth: int,
  windowHeight: int,
  vsync: bool,
  integerScaling: bool,
});

// Version 1 and 2 files may hold {"mouse": n} entries, which the game drops.
const bindings = map(list(fields({ key: str })));

function withinBounds(value: unknown, depth: number): boolean {
  if (typeof value === 'string') return value.length <= MAX_STRING;
  if (typeof value !== 'object' || value === null) return true;
  if (depth >= MAX_DEPTH) return false;
  const entries = Object.entries(value);
  return (
    entries.length <= MAX_ENTRIES &&
    entries.every(([key, child]) => key.length <= MAX_STRING && withinBounds(child, depth + 1))
  );
}

export function isSaveData(data: unknown): data is JsonObject {
  // Bounds first: they keep the checks after them cheap and shallow.
  if (!isObject(data) || !withinBounds(data, 0)) return false;
  const { version } = data;
  if (version !== 1 && version !== 2 && version !== 3) return false;
  return (
    Object.hasOwn(data, 'progress') &&
    progress(data.progress) &&
    fields({ settings, bindings })(data)
  );
}
