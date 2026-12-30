// Measures the web build in Chromium: download size, load time, the cost of a frame and memory.
// Usage: npm run profile [-- --cpu=4]   (--cpu slows the processor that many times)
// The figures depend on the machine. Compare runs from the same one; nothing here passes or fails.
const fs = require('fs');
const path = require('path');
const zlib = require('zlib');
const { chromium } = require('@playwright/test');
const { serve, root } = require('./serve');
const game = require('./game');
const api = require('./api');

const cpu = Number((process.argv.find((a) => a.startsWith('--cpu=')) || '=1').split('=')[1]);
const FILES = ['paperpanda.html', 'shell.css', 'shell.js', 'paperpanda.js', 'paperpanda.wasm',
  'paperpanda.data'];
const kb = (bytes) => Math.round(bytes / 1024);
const mb = (bytes) => +(bytes / 1024 / 1024).toFixed(1);

// Runs in the page before its own scripts: times every animation frame callback and keeps hold
// of the game's WebAssembly memory.
function instrument() {
  window.ppFrames = [];
  const request = window.requestAnimationFrame.bind(window);
  window.requestAnimationFrame = (callback) => request((time) => {
    const start = performance.now();
    callback(time);
    window.ppFrames.push({ at: start, cost: performance.now() - start });
  });
  for (const name of ['instantiate', 'instantiateStreaming']) {
    const original = WebAssembly[name];
    WebAssembly[name] = (...args) => original(...args).then((result) => {
      for (const value of Object.values((result.instance || result).exports)) {
        if (value instanceof WebAssembly.Memory) window.ppMemory = value;
      }
      return result;
    });
  }
}

async function frames(page, scene, milliseconds = 5000) {
  await page.evaluate(() => { window.ppFrames.length = 0; });
  await page.waitForTimeout(milliseconds);
  const list = await page.evaluate(() => window.ppFrames);
  const cost = list.map((f) => f.cost).sort((a, b) => a - b);
  const at = (fraction) => +cost[Math.floor(fraction * (cost.length - 1))].toFixed(1);
  const seconds = (list[list.length - 1].at - list[0].at) / 1000;
  return { scene, fps: +((list.length - 1) / seconds).toFixed(1), medianMs: at(0.5), p95Ms: at(0.95),
    worstMs: at(1) };
}

async function memory(page, session, when) {
  await session.send('HeapProfiler.collectGarbage');
  const { metrics } = await session.send('Performance.getMetrics');
  return { when, wasmMB: mb(await page.evaluate(() => window.ppMemory.buffer.byteLength)),
    jsHeapMB: mb(metrics.find((m) => m.name === 'JSHeapUsedSize').value) };
}

async function newPage(browser, base) {
  const page = await browser.newPage({ baseURL: base, viewport: { width: 1280, height: 800 } });
  await page.addInitScript(instrument);
  await api.signedIn(page);
  const session = await page.context().newCDPSession(page);
  await session.send('Performance.enable');
  await session.send('Emulation.setCPUThrottlingRate', { rate: cpu });
  return { page, session };
}

(async () => {
  console.log('Download size (KB)');
  console.table(FILES.map((name) => {
    const bytes = fs.readFileSync(path.join(root, name));
    return { file: name, raw: kb(bytes.length), gzip: kb(zlib.gzipSync(bytes).length),
      brotli: kb(zlib.brotliCompressSync(bytes).length) };
  }));

  const server = await serve(0);
  const base = `http://127.0.0.1:${server.address().port}/game/`;
  const browser = await chromium.launch(
    process.env.PP_CHROMIUM ? { executablePath: process.env.PP_CHROMIUM } : {});

  const load = [];
  for (const network of ['local', '10 Mbit/s, 40 ms']) {
    const { page, session } = await newPage(browser, base);
    if (network !== 'local') {
      await session.send('Network.enable');
      await session.send('Network.emulateNetworkConditions', { offline: false, latency: 40,
        downloadThroughput: 10e6 / 8, uploadThroughput: 10e6 / 8 });
    }
    const start = Date.now();
    await game.open(page);
    const ready = Date.now() - start;
    // main() runs inside the Play click, so this is how long the page is busy starting.
    const startup = await page.evaluate(() => {
      const before = performance.now();
      document.getElementById('play').click();
      return Math.round(performance.now() - before);
    });
    load.push({ network, untilPlayMs: ready, startupMs: startup });
    await page.close();
  }
  console.log(`Load (CPU slowed ${cpu}x; files are served uncompressed)`);
  console.table(load);

  const { page, session } = await newPage(browser, base);
  await game.open(page);
  await game.play(page);
  const scenes = [await frames(page, 'HUB')];
  const usage = [await memory(page, session, 'HUB')];
  await game.startFirstLevel(page);
  scenes.push(await frames(page, 'level 1'));
  usage.push(await memory(page, session, 'level 1, first time'));
  await game.press(page, 'p');
  scenes.push(await frames(page, 'pause menu'));
  // Return to HUB (the panda stays by the boat), then in and out again, to show up leaks.
  const leave = ['ArrowDown', 'ArrowDown', 'ArrowDown', 'ArrowDown', 'Enter'];
  await game.press(page, ...leave);
  for (let visit = 2; visit <= 21; visit++) {
    await game.press(page, 'e', 'Enter', 'Enter');
    await page.waitForTimeout(500);
    if (visit % 10 === 1) usage.push(await memory(page, session, `level 1, visit ${visit}`));
    await game.press(page, 'p', ...leave);
  }

  console.log('Frames (cost is the game\'s own work in each animation frame)');
  console.table(scenes);
  console.log('Memory');
  console.table(usage);
  const save = await game.readSave(page);
  if (!save || !save.progress.lastPlayed) throw new Error('No level was started: figures are wrong');

  await browser.close();
  server.close();
})().catch((error) => {
  console.error(error);
  process.exit(1);
});
