// The rules for usernames and passwords (docs/accounts/ARCHITECTURE.md §5.1).
import { ApiError } from './http';
import { onlyFields, type JsonObject } from './validate';

const USERNAME = /^[A-Za-z0-9_]{3,16}$/;
export const PASSWORD_MIN = 10;
export const PASSWORD_MAX = 128;

export interface Credentials {
  username: string;
  password: string; // NFC
  valid: boolean; // follows the rules
}

export function readCredentials(body: JsonObject): Credentials {
  onlyFields(body, ['username', 'password']);
  const { username, password } = body;
  if (typeof username !== 'string' || typeof password !== 'string') throw new ApiError('invalid_request');
  const normal = password.normalize('NFC');
  const length = [...normal].length; // code points
  const valid =
    USERNAME.test(username) && length >= PASSWORD_MIN && length <= PASSWORD_MAX &&
    !/\p{Surrogate}/u.test(normal); // unpaired halves would all encode alike
  return { username, password: normal, valid };
}
