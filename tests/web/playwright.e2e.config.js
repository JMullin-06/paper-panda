// The game against the real account API, run locally: the API Worker, and `wrangler pages dev`
// serving dist/ over HTTPS in front of it. Needs `npm ci` in backend/ and a built dist/.
const path = require('path');
const { defineConfig } = require('@playwright/test');
const base = require('./playwright.config');

const root = path.join(__dirname, '../..');
const state = path.join(root, 'backend/.wrangler/e2e'); // emptied each run: accounts and limits
const wrangler = path.join(root, 'backend/node_modules/.bin/wrangler');
const server = (command, cwd, port) => ({
  command, cwd, url: `https://localhost:${port}/api/health`,
  ignoreHTTPSErrors: true, reuseExistingServer: false, timeout: 120_000,
});

module.exports = defineConfig({
  ...base,
  testDir: './e2e',
  testIgnore: [],
  timeout: 240_000,
  use: { ...base.use, baseURL: 'https://localhost:8788/', ignoreHTTPSErrors: true },
  webServer: [
    server(`node -e "require('fs').rmSync('${state.replace(/\\/g, '/')}',{recursive:true,force:true})" && ` +
      `"${wrangler}" d1 migrations apply DB --local --persist-to "${state}" && ` +
      `"${wrangler}" dev --local-protocol https --persist-to "${state}"`, path.join(root, 'backend'), 8787),
    server(`"${wrangler}" pages dev dist --service API=paper-panda-api --local-protocol https ` +
      '--port 8788 --compatibility-date 2026-12-01', root, 8788),
  ],
});
