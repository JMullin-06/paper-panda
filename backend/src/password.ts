// scrypt, from node:crypto. It takes far more CPU than a Worker request is allowed on the Free
// plan, so only the AuthGuard Durable Object calls this.
import { randomBytes, scryptSync, timingSafeEqual } from 'node:crypto';

// One of OWASP's listed scrypt settings. Stored with each account so it can be raised later.
export const HASH_PARAMS = 'scrypt,n=16384,r=8,p=5';
const KEY_BYTES = 32;
const SALT_BYTES = 16;

export interface Credential {
  hash: Uint8Array;
  salt: Uint8Array;
  params: string;
}

function derive(password: string, salt: Uint8Array, params: string): Buffer {
  const match = /^scrypt,n=(\d+),r=(\d+),p=(\d+)$/.exec(params);
  if (!match) throw new Error('unknown hash parameters');
  const [N, r, p] = match.slice(1).map(Number);
  return scryptSync(password, salt, KEY_BYTES, { N, r, p });
}

export function hashPassword(password: string): Credential {
  const salt = new Uint8Array(randomBytes(SALT_BYTES));
  return { hash: new Uint8Array(derive(password, salt, HASH_PARAMS)), salt, params: HASH_PARAMS };
}

/**
 * False for a missing credential (an unknown username), after the same work as a real check, so
 * that the time taken does not show which usernames exist.
 */
export function verifyPassword(password: string, credential: Credential | null): boolean {
  const target = credential ?? {
    hash: new Uint8Array(KEY_BYTES),
    salt: new Uint8Array(SALT_BYTES),
    params: HASH_PARAMS,
  };
  const equal = timingSafeEqual(derive(password, target.salt, target.params), target.hash);
  return equal && credential !== null;
}
