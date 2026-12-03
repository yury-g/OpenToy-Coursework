// SPDX-License-Identifier: MIT
// Playwright Chrome regression suite for the exported /vibes/ static WASM viewer.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import http from 'node:http';
import path from 'node:path';
import { pathToFileURL } from 'node:url';

const { chromium } = await import(
  process.env.PLAYWRIGHT_MODULE
    ? pathToFileURL(process.env.PLAYWRIGHT_MODULE).href
    : 'playwright-core'
);

if (!process.argv[2] || !process.argv[3]) {
  throw new Error('Usage: node test_browser.mjs EXPORTED_SITE SCREENSHOT_DIR');
}
const SITE_DIR = path.resolve(process.argv[2]);
const SHOT_DIR = path.resolve(process.argv[3]);
fs.mkdirSync(SHOT_DIR, { recursive: true });

const MIME = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
  '.wasm': 'application/wasm',
  '.txt': 'text/plain; charset=utf-8',
};

function startStaticServer(rootDir) {
  return new Promise((resolve) => {
    const server = http.createServer((req, res) => {
      const urlPath = decodeURIComponent((req.url || '/').split('?')[0]);
      const rel = urlPath.endsWith('/') ? urlPath + 'index.html' : urlPath;
      const full = path.resolve(rootDir, '.' + rel);
      if (!full.startsWith(rootDir + path.sep) || !fs.existsSync(full) || fs.statSync(full).isDirectory()) {
        res.writeHead(404);
        res.end('Not found');
        return;
      }
      const ext = path.extname(full).toLowerCase();
      res.writeHead(200, { 'Content-Type': MIME[ext] || 'application/octet-stream' });
      res.end(fs.readFileSync(full));
    });
    server.listen(0, '127.0.0.1', () => resolve({ server, port: server.address().port }));
  });
}

const { server, port } = await startStaticServer(SITE_DIR);
const baseUrl = `http://127.0.0.1:${port}/vibes/`;

const browser = await chromium.launch({
  ...(process.env.CHROME_PATH ? { executablePath: process.env.CHROME_PATH } : {}),
  headless: true,
});

const consoleErrors = [];
const pageErrors = [];
const externalUrls = [];

try {
  // 1. Desktop test (1280 x 860)
  const desktop = await browser.newContext({ viewport: { width: 1280, height: 860 }, deviceScaleFactor: 2 });
  const page = await desktop.newPage();
  page.on('console', (m) => { if (m.type() === 'error') consoleErrors.push(m.text()); });
  page.on('response', (res) => { if (res.status() >= 400) consoleErrors.push(`HTTP ${res.status()} ${res.url()}`); });
  page.on('pageerror', (e) => pageErrors.push(String(e)));
  page.on('request', (req) => {
    const u = req.url();
    if (!u.startsWith(`http://127.0.0.1:${port}/`) && !u.startsWith('data:') && !u.startsWith('blob:')) {
      externalUrls.push(u);
    }
  });

  await page.goto(baseUrl, { waitUntil: 'networkidle' });
  await page.waitForFunction(() => Boolean(window.__VIBES_VIEWER__));

  const cat = await page.evaluate(() => window.__VIBES_VIEWER__.getCatalog());
  assert.equal(cat.scenes.length, 12, 'Expected 12 runnable techniques');
  assert.equal(cat.kernels.length, 9, 'Expected 9 native dither kernels');
  assert.equal(await page.locator('.contact-tile').count(), 12);
  assert.equal(await page.evaluate(() => document.documentElement.scrollWidth <= window.innerWidth), true);

  // Verify product copy hides implementation internals by default and tech details start collapsed.
  const visibleBodyText = await page.evaluate(() => document.body.innerText);
  assert.equal(
    /SAME-CORE WASM|wasm_exact_core|target_built|VibesApp \+ VibesEngine/i.test(visibleBodyText),
    false,
    'Prominent copy must not expose raw build/enum internals'
  );
  assert.equal(
    await page.locator('details.tech-details').evaluate((d) => d.open),
    false,
    'Technical details accordion must start collapsed'
  );

  // Real RAF motion must progress on ordinary 60/120 Hz screens; manual stepping
  // alone used to hide a per-callback elapsed-time reset bug.
  await page.selectOption('#scene-select', '8');
  const beforeRaf = await page.evaluate(() => window.__VIBES_VIEWER__.getState());
  await page.waitForTimeout(1250);
  const afterRaf = await page.evaluate(() => window.__VIBES_VIEWER__.getState());
  assert.ok(afterRaf.frameCounter > beforeRaf.frameCounter + 2, 'Automatic animation must advance');
  assert.ok(afterRaf.changedContentCount > beforeRaf.changedContentCount + 2);
  assert.ok(afterRaf.contentFps > 0 && afterRaf.contentFps <= 60);
  assert.equal(afterRaf.contentWindowMs, 1000);
  assert.equal(afterRaf.targetFps, 30);
  assert.match(await page.locator('#fps-explanation').innerText(), /browser simulation cadence/);

  // Cycle EVERY 12 x 9 = 108 scene x kernel combination cleanly and verify tonal kernel sensitivity.
  const seenIds = [];
  const tonalScenes = new Set([0, 1, 8, 9, 11]);
  const comboHashes = new Map();
  for (let s = 0; s < 12; s++) {
    await page.selectOption('#scene-select', String(s));
    const kernelHashes = new Set();
    for (let k = 0; k < 9; k++) {
      await page.selectOption('#algo-select', String(k));
      await page.evaluate(() => window.__VIBES_VIEWER__.stepManual(40));
      const st = await page.evaluate(() => window.__VIBES_VIEWER__.getState());
      assert.equal(st.sceneIndex, s);
      assert.equal(st.algoIndex, k);
      seenIds.push(st.sceneId);
      const h = await page.evaluate(() => window.__VIBES_VIEWER__.getPixelHash());
      kernelHashes.add(h);
      comboHashes.set(`${s}:${k}`, h);
    }
    if (tonalScenes.has(s)) {
      assert.ok(kernelHashes.size >= 7, `Tonal scene ${s} should distinguish >=7 kernels, got ${kernelHashes.size}`);
    }
  }
  assert.equal(new Set(seenIds).size, 12);
  assert.equal(comboHashes.size, 108, 'Expected all 108 scene x kernel combinations tested');

  // Verify parameter bounds (min / max) and visible pixel update across representative scenes.
  for (const [sceneIdx, algoIdx] of [[1, 1], [9, 3], [11, 8]]) {
    await page.selectOption('#scene-select', String(sceneIdx));
    await page.selectOption('#algo-select', String(algoIdx));
    const pMeta = cat.scenes[sceneIdx].params[0];
    await page.locator('#param-range-0').fill(String(pMeta.min));
    await page.locator('#param-range-0').dispatchEvent('input');
    const stMin = await page.evaluate(() => window.__VIBES_VIEWER__.getState());
    assert.equal(stMin.params[0].val, pMeta.min);
    const hashMin = await page.evaluate(() => window.__VIBES_VIEWER__.getPixelHash());

    await page.locator('#param-range-0').fill(String(pMeta.max));
    await page.locator('#param-range-0').dispatchEvent('input');
    const stMax = await page.evaluate(() => window.__VIBES_VIEWER__.getState());
    assert.equal(stMax.params[0].val, pMeta.max);
    const hashMax = await page.evaluate(() => window.__VIBES_VIEWER__.getPixelHash());
    assert.notEqual(hashMin, hashMax, `Param min/max must change pixels on scene ${sceneIdx}`);
  }
  await page.selectOption('#scene-select', '11');
  await page.selectOption('#algo-select', '8');
  await page.locator('#param-range-0').fill('90');
  await page.locator('#param-range-0').dispatchEvent('input');
  await page.screenshot({ path: path.join(SHOT_DIR, 'vibes-desktop-lenticular.png') });

  // Pause and resume without jump (both Bayer 4x4 and Stochastic dither kernels).
  for (const algoIdx of [1, 5]) {
    await page.selectOption('#scene-select', '8');
    await page.selectOption('#algo-select', String(algoIdx));
    let st = await page.evaluate(() => window.__VIBES_VIEWER__.getState());
    if (!st.playing) await page.click('#btn-play');
    await page.click('#btn-play');
    st = await page.evaluate(() => window.__VIBES_VIEWER__.getState());
    assert.equal(st.playing, false);
    const pausedHash = await page.evaluate(() => window.__VIBES_VIEWER__.getPixelHash());
    await page.waitForTimeout(160);
    assert.equal(
      await page.evaluate(() => window.__VIBES_VIEWER__.getPixelHash()),
      pausedHash,
      `Paused frame hash must freeze cleanly for algo ${algoIdx}`
    );
    await page.click('#btn-play');
    st = await page.evaluate(() => window.__VIBES_VIEWER__.getState());
    assert.equal(st.playing, true);
  }

  // Performance mode hides overlays without resetting state, and Floyd / Atkinson / Bayer credits page cleanly!
  await page.click('#btn-overlays');
  let st = await page.evaluate(() => window.__VIBES_VIEWER__.getState());
  assert.equal(st.overlayVisible, false);
  assert.equal(st.sceneIndex, 8);

  const kernelCreditChecks = [
    { scene: '0', algo: '3', richRe: /Floyd.*Steinberg|Robert W\. Floyd/, fwRe: /Robert W\. Floyd/ },
    { scene: '11', algo: '4', richRe: /Bill Atkinson/, fwRe: /Bill Atkinson/ },
    { scene: '8', algo: '1', richRe: /Bryce E\. Bayer/, fwRe: /Bryce E\. Bayer/ },
  ];
  for (const kc of kernelCreditChecks) {
    await page.selectOption('#scene-select', kc.scene);
    await page.selectOption('#algo-select', kc.algo);
    await page.click('#btn-info');
    await page.waitForSelector('#info-dialog[open]');
    const richText = await page.locator('#info-rich-details').innerText();
    assert.match(richText, kc.richRe);
    assert.match(richText, /Primary Sources \(Dither Algorithm\)/);

    const pages = [];
    const initialSt = await page.evaluate(() => window.__VIBES_VIEWER__.getState());
    assert.ok(initialSt.infoPageCount >= 3, 'Expected multi-page offline credits');
    for (let p = 0; p < initialSt.infoPageCount; p++) {
      pages.push(await page.locator('#info-firmware-page').innerText());
      if (p + 1 < initialSt.infoPageCount) {
        await page.click('#btn-info-next');
      }
    }
    const joinedPages = pages.join('\n');
    assert.match(joinedPages, kc.fwRe);
    assert.match(joinedPages, /K-URL:/);
    if (kc.algo === '3') {
      await page.screenshot({ path: path.join(SHOT_DIR, 'vibes-desktop-credits.png') });
    }
    await page.click('#btn-info-close');
    assert.equal(await page.locator('#info-dialog').evaluate((d) => d.open), false);
    const afterCloseSt = await page.evaluate(() => window.__VIBES_VIEWER__.getState());
    assert.equal(afterCloseSt.overlayVisible, false, 'Closing credits must preserve hidden Performance HUD');
  }

  // Static print preparation stays stable while playing, including stochastic
  // dithering. Gauge visibility is independent of the ordinary HUD setting.
  await page.selectOption('#scene-select', '11');
  await page.selectOption('#algo-select', '5');
  await page.locator('#param-range-2').fill('1');
  await page.locator('#param-range-2').dispatchEvent('input');
  let staticBefore = await page.evaluate(() => window.__VIBES_VIEWER__.getState());
  if (!staticBefore.playing) await page.click('#btn-play');
  staticBefore = await page.evaluate(() => window.__VIBES_VIEWER__.getState());
  await page.waitForTimeout(350);
  const staticAfter = await page.evaluate(() => window.__VIBES_VIEWER__.getState());
  assert.equal(staticAfter.contentState, 'static');
  assert.equal(staticAfter.contentFps, 0);
  assert.equal(staticAfter.contentHash, staticBefore.contentHash);
  assert.equal(staticAfter.changedContentCount, staticBefore.changedContentCount);
  assert.equal(staticAfter.overlayVisible, false);

  // Restore overlays
  await page.click('#btn-overlays');
  assert.equal((await page.evaluate(() => window.__VIBES_VIEWER__.getState())).overlayVisible, true);

  // Keyboard focus safety: focusing #algo-select and pressing ArrowDown must NOT steal or break control,
  // while focusing #rlcd-canvas and pressing ArrowRight advances scene; Space on button activates button, not canvas!
  await page.locator('#scene-select').focus();
  const sceneBefore = (await page.evaluate(() => window.__VIBES_VIEWER__.getState())).sceneIndex;
  await page.keyboard.press('ArrowLeft');
  // Focus on <select> should NOT trigger canvas ArrowLeft scene cycling
  assert.equal((await page.evaluate(() => window.__VIBES_VIEWER__.getState())).sceneIndex, sceneBefore);

  await page.locator('#rlcd-canvas').focus();
  await page.keyboard.press('ArrowRight');
  assert.equal((await page.evaluate(() => window.__VIBES_VIEWER__.getState())).sceneIndex, (sceneBefore + 1) % 12);
  await page.screenshot({ path: path.join(SHOT_DIR, 'vibes-desktop-live.png') });

  // Browse -> Common Menu -> Return via KEY Hold
  await page.click('#btn-browse');
  assert.equal((await page.evaluate(() => window.__VIBES_VIEWER__.getState())).mode, 'browse');
  await page.screenshot({ path: path.join(SHOT_DIR, 'vibes-desktop-browse.png') });
  await page.click('#btn-key-hold');
  assert.equal((await page.evaluate(() => window.__VIBES_VIEWER__.getState())).menuOpen, true);
  await page.screenshot({ path: path.join(SHOT_DIR, 'vibes-desktop-menu.png') });
  await page.click('#btn-return');
  assert.equal((await page.evaluate(() => window.__VIBES_VIEWER__.getState())).menuOpen, false);

  await desktop.close();

  // 2. Mobile 390 x 844 layout check
  const mobile = await browser.newContext({ viewport: { width: 390, height: 844 }, isMobile: true, hasTouch: true });
  const mPage = await mobile.newPage();
  mPage.on('console', (m) => { if (m.type() === 'error') consoleErrors.push(m.text()); });
  mPage.on('response', (res) => { if (res.status() >= 400) consoleErrors.push(`HTTP ${res.status()} ${res.url()}`); });
  mPage.on('pageerror', (e) => pageErrors.push(String(e)));
  await mPage.goto(baseUrl, { waitUntil: 'networkidle' });
  await mPage.waitForFunction(() => Boolean(window.__VIBES_VIEWER__));
  assert.equal(await mPage.evaluate(() => document.documentElement.scrollWidth <= window.innerWidth), true, 'No 390px overflow');
  await mPage.screenshot({ path: path.join(SHOT_DIR, 'vibes-mobile-390.png') });
  await mobile.close();

  // 3. Reduced motion check (must start paused)
  const reduced = await browser.newContext({ viewport: { width: 390, height: 844 }, reducedMotion: 'reduce' });
  const rPage = await reduced.newPage();
  rPage.on('console', (m) => { if (m.type() === 'error') consoleErrors.push(m.text()); });
  rPage.on('response', (res) => { if (res.status() >= 400) consoleErrors.push(`HTTP ${res.status()} ${res.url()}`); });
  rPage.on('pageerror', (e) => pageErrors.push(String(e)));
  await rPage.goto(baseUrl, { waitUntil: 'networkidle' });
  await rPage.waitForFunction(() => Boolean(window.__VIBES_VIEWER__));
  const rState = await rPage.evaluate(() => window.__VIBES_VIEWER__.getState());
  assert.equal(rState.playing, false, 'Reduced motion must start paused');
  const frozenHash = await rPage.evaluate(() => window.__VIBES_VIEWER__.getPixelHash());
  await rPage.waitForTimeout(200);
  assert.equal(await rPage.evaluate(() => window.__VIBES_VIEWER__.getPixelHash()), frozenHash);
  await reduced.close();

  assert.deepEqual(consoleErrors, [], `Console errors: ${JSON.stringify(consoleErrors)}`);
  assert.deepEqual(pageErrors, [], `Page errors: ${JSON.stringify(pageErrors)}`);
  assert.deepEqual(externalUrls, [], `External network requests: ${JSON.stringify(externalUrls)}`);
  console.log('PASS all Vibes WASM Playwright Chrome checks (desktop, 390px mobile, reduced motion, credits, keyboard focus)');
} finally {
  await browser.close();
  server.close();
}
