const { test, expect } = require('@playwright/test');
const game = require('./game');
const api = require('./api');

// Every test fails on a console error, an uncaught exception or a failed download.
let problems;

test.beforeEach(async ({ page }) => {
  await api.signedIn(page); // these are tests of the game behind the login screen
  problems = [];

  // Firefox can report this browser-generated error when an old page
  // is torn down during navigation or reload. It is not a game exception.
  const isNavigationError = (message) =>
    message.includes('InvalidStateError: Navigated away from page');

  page.on('console', (message) => {
    if (
      message.type() === 'error' &&
      !isNavigationError(message.text())
    ) {
      problems.push(message.text());
    }
  });

  page.on('pageerror', (error) => {
    if (!isNavigationError(error.message)) {
      problems.push(error.message);
    }
  });

  page.on('response', (response) => {
    if (response.status() >= 400) {
      problems.push(`${response.status()} ${response.url()}`);
    }
  });
});


const savedVolume = async (page) => (await game.readSave(page))?.settings.masterVolume;

test('loads, starts from Play and draws the game', async ({ page, browserName }) => {
  await game.open(page);
  await game.play(page);
  await expect(page.locator('#error')).toBeHidden();
  // A blank canvas compresses to almost nothing.
  const picture = await page.locator('#canvas').screenshot();
  expect(picture.length).toBeGreaterThan(10_000);
  // Only Chromium: elsewhere this also depends on the machine having a sound device.
  if (browserName === 'chromium') {
    await expect.poll(() => page.evaluate(() => Module.SDL3?.audioContext?.state)).toBe('running');
  }
  expect(problems).toEqual([]);
});

// A machine with no sound output, as CI runners can be. The game must run without reporting errors.
test('runs without sound output', async ({ page }) => {
  await page.addInitScript(() => {
    window.AudioContext = window.webkitAudioContext = function () {
      throw new Error('no audio device');
    };
  });
  await game.open(page);
  await game.play(page);
  await expect(page.locator('#error')).toBeHidden();
  expect(problems).toEqual([]);
});

// Audio is opened by main(), and the strictest browsers only allow that from inside a click.
test('the game starts inside the Play click', async ({ page }) => {
  await game.open(page);
  const startedInClick = await page.evaluate(() => {
    document.getElementById('play').click();
    return Module.calledRun === true; // set by Emscripten as it calls main()
  });
  expect(startedInClick).toBe(true);
});

test('keyboard input changes a setting that survives a reload', async ({ page }) => {
  await game.open(page);
  await game.play(page);
  await game.openSettings(page);
  await game.press(page, 'ArrowLeft');
  await expect.poll(() => savedVolume(page)).toBeCloseTo(0.7);

  await page.reload();
  await page.locator('#play').waitFor({ state: 'visible' });
  await game.play(page);
  await game.openSettings(page);
  // One more step down from 70% shows that the game, not just the browser, kept the value.
  await game.press(page, 'ArrowLeft');
  await expect.poll(() => savedVolume(page)).toBeCloseTo(0.6);
  expect(problems).toEqual([]);
});

test('walks to the boat and starts level 1', async ({ page }) => {
  await page.clock.install(); // the walk is timed on it
  await game.open(page);
  await game.play(page);
  await game.startFirstLevel(page, { onPageClock: true });
  // Starting a level records it as the last one played.
  await expect.poll(async () => (await game.readSave(page))?.progress.lastPlayed || '')
    .not.toBe('');
  expect(problems).toEqual([]);
});

test('says so when the game cannot be downloaded', async ({ page }) => {
  await page.route('**/paperpanda.wasm', (route) => route.abort());
  await page.goto(game.ENTRY);
  await expect(page.locator('#error')).toBeVisible();
  await expect(page.locator('#play')).toBeHidden();
});
