import { describe, expect, it } from 'vitest';
import { deployConfig } from '../scripts/fill-config.mjs';

const ID = '01234567-89ab-cdef-0123-456789abcdef';
const base = () => {
  const target = () => ({ vars: { ALLOWED_ORIGIN: '' }, d1_databases: [{ database_id: '' }] });
  return { env: { preview: target(), production: target() } };
};
const good = { D1_DATABASE_ID: ID, ALLOWED_ORIGIN: 'https://paper-panda.example' };

describe('deploy configuration', () => {
  it('fills in one environment and leaves the other', () => {
    const result = deployConfig(base(), 'preview', good);
    expect(result.env.preview.vars.ALLOWED_ORIGIN).toBe(good.ALLOWED_ORIGIN);
    expect(result.env.preview.d1_databases[0].database_id).toBe(ID);
    expect(result.env.production).toEqual(base().env.production);
  });

  it.each([
    ['no environment', undefined, good],
    ['no database', 'preview', { ALLOWED_ORIGIN: good.ALLOWED_ORIGIN }],
    ['a trailing slash', 'preview', { ...good, ALLOWED_ORIGIN: good.ALLOWED_ORIGIN + '/' }],
    ['plain HTTP', 'production', { ...good, ALLOWED_ORIGIN: 'http://paper-panda.example' }],
  ])('refuses %s', (_, environment, values) => {
    expect(() => deployConfig(base(), environment, values)).toThrow();
  });
});
