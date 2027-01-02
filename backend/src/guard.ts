
// One AuthGuard per client address. It holds that address's rate-limit counters and runs scrypt.
//
// Each method checks the limit, does the work and records the result without awaiting anything,
// so requests sent at the same moment are handled one by one and can't slip past a limit.
import { DurableObject } from 'cloudflare:workers';
import type { Env } from './env';
import { hashPassword, verifyPassword, type Credential } from './password';

export const LOGIN_WINDOW = 15 * 60;
export const SIGNUP_WINDOW = 60 * 60;
/** Failures for one username from one address, per LOGIN_WINDOW. */
export const LOGIN_LIMIT = 5;
/** Failures for any username from one address, per LOGIN_WINDOW. */
export const ADDRESS_LIMIT = 30;
/** Attempts to create an account from one address, per SIGNUP_WINDOW. */
export const SIGNUP_LIMIT = 5;
/** Save writes by one account per WRITE_WINDOW. The game sends about four a minute. */
export const WRITE_LIMIT = 30;
export const WRITE_WINDOW = 60;

export type LoginResult = { retryAfter: number } | { ok: boolean };
export type RegisterResult = { retryAfter: number } | { credential: Credential };

export class AuthGuard extends DurableObject<Env> {
  // In memory only: storing each write would cost as much as it protects. A flood keeps the
  // object, and so the count, alive.
  private writes: number[] = [];


  async login(usernameKey: string, password: string, credential: Credential | null, now: number): Promise<LoginResult> {
    this.forget(now);
    const key = 'login:' + usernameKey;
    const own = this.times("key = ?", key);
    const all = this.times("key LIKE 'login:%'");

    let until = 0;
    if (all.length >= ADDRESS_LIMIT) until = all[all.length - ADDRESS_LIMIT] + LOGIN_WINDOW;
    if (own.length >= LOGIN_LIMIT) {
      until = Math.max(until, own[own.length - LOGIN_LIMIT] + LOGIN_WINDOW);
    } else if (own.length >= 3) {
      // A growing pause before the last attempts: 2 s, then 4 s.
      until = Math.max(until, own[own.length - 1] + 2 ** (own.length - 2));
    }
    if (until > now) return { retryAfter: until - now };

    const ok = verifyPassword(password, credential);
    if (ok) this.ctx.storage.sql.exec('DELETE FROM hits WHERE key = ?', key);
    else this.record(key, now, LOGIN_WINDOW);
    await this.scheduleCleanup(now);
    return { ok };
  }

  async register(password: string, now: number): Promise<RegisterResult> {
    this.forget(now);
    const past = this.times('key = ?', 'signup');
    if (past.length >= SIGNUP_LIMIT) return { retryAfter: past[past.length - SIGNUP_LIMIT] + SIGNUP_WINDOW - now };
    this.record('signup', now, SIGNUP_WINDOW);
    const credential = hashPassword(password);
    await this.scheduleCleanup(now);
    return { credential };
  }

  /** For the guard named for an account. 0 if the write may go ahead, else seconds to wait. */
  saveWrite(now: number): number {
    this.writes = this.writes.filter((at) => at > now - WRITE_WINDOW);
    if (this.writes.length >= WRITE_LIMIT) return this.writes[0] + WRITE_WINDOW - now;
    this.writes.push(now);
    return 0;
  }

  // Addresses are kept no longer than the counters that need them.
  async alarm(): Promise<void> {
    const now = Math.floor(Date.now() / 1000);
    this.forget(now);
    if (this.times('1').length === 0) await this.ctx.storage.deleteAll();
    else await this.ctx.storage.setAlarm((now + SIGNUP_WINDOW) * 1000);
  }

  private times(where: string, ...values: string[]): number[] {
    return this.ctx.storage.sql
      .exec<{ at: number }>(`SELECT at FROM hits WHERE ${where} ORDER BY at`, ...values)
      .toArray()
      .map((row) => row.at);
  }

  private record(key: string, now: number, window: number): void {
    this.ctx.storage.sql.exec('INSERT INTO hits VALUES (?, ?, ?)', key, now, now + window);
  }

  // Every path that uses the table comes through here first. It is made here and not in the
  // constructor because alarm() drops it while the object may stay in memory.
  private forget(now: number): void {
    this.ctx.storage.sql.exec('CREATE TABLE IF NOT EXISTS hits (key TEXT NOT NULL, at INTEGER NOT NULL, expires INTEGER NOT NULL)');
    this.ctx.storage.sql.exec('DELETE FROM hits WHERE expires <= ?', now);
  }

  private async scheduleCleanup(now: number): Promise<void> {
    if ((await this.ctx.storage.getAlarm()) === null) {
      await this.ctx.storage.setAlarm((now + SIGNUP_WINDOW) * 1000);
    }
  }
}

/** The name of an address's guard. IPv6 users hold a whole /64, so that is what is counted. */
export function addressKey(address: string | null): string {
  if (!address) return 'unknown';
  if (!address.includes(':')) return address;
  if (address.includes('.')) return address.slice(address.lastIndexOf(':') + 1); // IPv4-mapped
  const [head, tail] = address.toLowerCase().split('::');
  const groups = head ? head.split(':') : [];
  if (tail !== undefined) {
    const last = tail ? tail.split(':') : [];
    while (groups.length + last.length < 8) groups.push('0');
    groups.push(...last);
  }
  return groups.slice(0, 4).map((group) => parseInt(group, 16).toString(16)).join(':') + '::/64';
}
