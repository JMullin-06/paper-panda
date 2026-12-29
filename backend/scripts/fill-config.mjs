// The checks and substitutions behind deploy-config.mjs, kept apart so they can be tested.

/**
 * @param {any} config
 * @param {string | undefined} environment
 * @param {Record<string, string | undefined>} values
 */
export function deployConfig(config, environment, { D1_DATABASE_ID, ALLOWED_ORIGIN }) {
  if (environment !== 'preview' && environment !== 'production') {
    throw new Error('Name the environment: preview or production.');
  }
  if (!/^[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}$/i.test(D1_DATABASE_ID ?? '')) {
    throw new Error('Set D1_DATABASE_ID to the database ID that "wrangler d1 create" printed.');
  }
  // The Worker compares this with the Origin header exactly: no path, no trailing slash.
  if (!URL.canParse(ALLOWED_ORIGIN ?? '') || new URL(ALLOWED_ORIGIN).origin !== ALLOWED_ORIGIN ||
      !ALLOWED_ORIGIN.startsWith('https://')) {
    throw new Error('Set ALLOWED_ORIGIN to the site address, such as https://example.pages.dev');
  }
  const result = structuredClone(config);
  const target = result.env[environment];
  target.vars.ALLOWED_ORIGIN = ALLOWED_ORIGIN;
  target.d1_databases[0].database_id = D1_DATABASE_ID;
  return result;
}
