// Drives the page the way a player does. Nothing here needs a hook inside the game.

// PP_URL is a deployed site. Otherwise serve.js serves a local folder.
const ENTRY = process.env.PP_URL ? './' : require('./serve').entry;

// Long enough for the game to see a press on a slow, software-rendered browser.
const HOLD_MS = 120;
const SETTLE_MS = 400;

async function open(page) {
  await page.goto(ENTRY);
  // Stop as soon as the page reports an error, and say what it was.
  await page.locator('#play:visible, #error:visible').waitFor({ timeout: 60_000 });
  if (await page.locator('#error').isVisible()) {
    throw new Error(`The page failed to load: ${await page.locator('#error').innerText()}`);
  }
}

async function play(page) {
  await page.locator('#play').click();
  await page.locator('#loading').waitFor({ state: 'hidden' });
  await page.waitForTimeout(1500); // the first frames
}

async function press(page, ...keys) {
  for (const key of keys) {
    await page.keyboard.press(key, { delay: HOLD_MS });
    await page.waitForTimeout(SETTLE_MS);
  }
}

async function hold(page, key, milliseconds) {
  await page.keyboard.down(key);
  await page.waitForTimeout(milliseconds);
  await page.keyboard.up(key);
  await page.waitForTimeout(150);
}

// HUB pause menu -> Settings, with Master volume (the first row, 80% on a new save) selected.
async function openSettings(page) {
  await press(page, 'p', 'ArrowDown', 'ArrowDown', 'ArrowDown', 'Enter');
}

// hold(), but timed on the page's clock, drawing a frame every 100 ms of it.
async function holdOnPageClock(page, key, milliseconds) {
  const advance = async (time) => {
    for (let left = time; left > 0; left -= 100) await page.clock.fastForward(Math.min(left, 100));
  };
  await page.keyboard.down(key);
  await advance(milliseconds);
  await page.keyboard.up(key);
  await advance(150);
}

// From the HUB's starting spot to the boat, then map -> level select -> level 1. The walk is
// timed: the panda moves at a fixed speed, and the boat can be used from a little way off.
// By the wall clock a slow browser falls short, as the game drops time from frames over 250 ms.
// `onPageClock` avoids that; the test must call page.clock.install() before open().
async function startFirstLevel(page, { onPageClock = false } = {}) {
  const walk = onPageClock ? holdOnPageClock : hold;
  if (onPageClock) await page.clock.pauseAt(await page.evaluate(() => Date.now()) + 1000);
  await walk(page, 'a', 770);
  await walk(page, 'w', 690);
  await walk(page, 'a', 2980);
  if (onPageClock) await page.clock.resume();
  await press(page, 'e', 'Enter', 'Enter');
  await page.waitForTimeout(1000);
}

// The save file as stored in IndexedDB, parsed, or null if there is none yet. A build with
// accounts keeps one per account.
function readSave(page) {
  return readSaveOf(page, process.env.PP_ACCOUNTS === '0' ? '' : require('./api').ACCOUNT.accountId);
}

// The same for a given account; '' for the save of a build without accounts.
function readSaveOf(page, accountId) {
  const account = accountId ? `accounts/${accountId}/` : '';
  return page.evaluate((folder) => new Promise((resolve, reject) => {
    const opening = indexedDB.open('/libsdl');
    opening.onerror = () => reject(opening.error);
    opening.onsuccess = () => {
      const database = opening.result;
      const files = database.transaction('FILE_DATA').objectStore('FILE_DATA');
      const reading = files.get(`/libsdl/PaperPanda/PaperPanda/${folder}save.json`);
      reading.onerror = () => reject(reading.error);
      reading.onsuccess = () => {
        database.close();
        const file = reading.result;
        resolve(file ? JSON.parse(new TextDecoder().decode(file.contents)) : null);
      };
    };
  }), account);
}

module.exports = { ENTRY, open, play, press, hold, openSettings, startFirstLevel, readSave, readSaveOf };
