import { env } from 'cloudflare:workers';
import { beforeEach, describe, expect, it } from 'vitest';

const bytes = new Uint8Array([1, 2, 3]);
const addAccount = (id: string, username: string) =>
  env.DB.prepare('INSERT INTO accounts VALUES (?1, ?2, ?3, ?4, ?4, ?5, 0)')
    .bind(id, username, username.toLowerCase(), bytes, 'test')
    .run();
const count = async (table: string) =>
  (await env.DB.prepare(`SELECT count(*) AS n FROM ${table}`).first<{ n: number }>())!.n;

describe('migration 0001', () => {
  beforeEach(async () => {
    await env.DB.prepare('DELETE FROM accounts').run();
    await addAccount('a', 'Panda');
  });

  it('keeps usernames unique whatever their case', async () => {
    await expect(addAccount('b', 'PANDA')).rejects.toThrow(/UNIQUE/);
  });

  it('keeps one save per account and slot, and needs the account to exist', async () => {
    const insert = (account: string) =>
      env.DB.prepare(
        "INSERT INTO saves (account_id, revision, data, last_mutation_id, updated_at) VALUES (?1, 1, '{}', 'm', 0)",
      ).bind(account).run();
    await insert('a');
    await expect(insert('a')).rejects.toThrow(/UNIQUE/);
    await expect(insert('nobody')).rejects.toThrow(/FOREIGN KEY/);
  });

  it('removes sessions and saves with their account', async () => {
    await env.DB.batch([
      env.DB.prepare('INSERT INTO sessions VALUES (?1, ?2, 0, 0, 1)').bind(bytes, 'a'),
      env.DB.prepare(
        "INSERT INTO saves (account_id, revision, data, last_mutation_id, updated_at) VALUES ('a', 1, '{}', 'm', 0)",
      ),
    ]);
    await env.DB.prepare("DELETE FROM accounts WHERE id = 'a'").run();
    expect(await count('sessions')).toBe(0);
    expect(await count('saves')).toBe(0);
  });
});
