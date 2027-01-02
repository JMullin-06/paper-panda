// Writes wrangler.deploy.json: wrangler.jsonc plus the values that must not be committed.
//
//   D1_DATABASE_ID=... ALLOWED_ORIGIN=https://... npm run config -- preview
//
import { writeFileSync } from 'node:fs';
import { experimental_readRawConfig } from 'wrangler';
import { deployConfig } from './fill-config.mjs';

try {
  const { rawConfig } = experimental_readRawConfig({ config: 'wrangler.jsonc' });
  const result = deployConfig(rawConfig, process.argv[2], process.env);
  writeFileSync('wrangler.deploy.json', JSON.stringify(result, null, 2) + '\n');
  console.log('Wrote wrangler.deploy.json for ' + process.argv[2] + '.');
} catch (error) {
  console.error(error.message);
  process.exit(1);
}
