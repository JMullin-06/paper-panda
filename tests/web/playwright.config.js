const { defineConfig, devices } = require('@playwright/test');

const { entry } = require('./serve');

const port = 8123;
// PP_URL tests a deployed site instead of a local build, e.g. https://user.github.io/paper-panda/
const deployed = process.env.PP_URL && process.env.PP_URL.replace(/\/?$/, '/');
// Point at an already installed Chromium instead of the one Playwright downloads.
const launchOptions = process.env.PP_CHROMIUM ? { executablePath: process.env.PP_CHROMIUM } : {};

module.exports = defineConfig({
  testDir: '.',
  testIgnore: 'e2e/**', // playwright.e2e.config.js
  timeout: 120_000,
  expect: { timeout: 15_000 },
  workers: 1, // the game is timed: two at once slow each other down
  forbidOnly: !!process.env.CI,
  // 'github' puts each failure's message on the run page; the full logs need a sign-in.
  reporter: process.env.CI ? [['list'], ['github'], ['html', { open: 'never' }]] : 'list',
  use: {
    baseURL: deployed || `http://127.0.0.1:${port}/game/`,
    viewport: { width: 1280, height: 800 },
    trace: 'retain-on-failure',
  },
  webServer: deployed ? undefined : {
    command: `node serve.js ${port}`,
    url: `http://127.0.0.1:${port}/game/${entry === './' ? '' : entry}`,
    reuseExistingServer: !process.env.CI,
  },
  projects: [
    { name: 'chromium', use: { ...devices['Desktop Chrome'], viewport: { width: 1280, height: 800 }, launchOptions } },
    { name: 'firefox', use: { ...devices['Desktop Firefox'], viewport: { width: 1280, height: 800 } } },
    { name: 'webkit', use: { ...devices['Desktop Safari'], viewport: { width: 1280, height: 800 } } },
  ],
});
