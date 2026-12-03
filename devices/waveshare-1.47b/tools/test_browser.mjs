// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import fs from 'node:fs';
import http from 'node:http';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
const { chromium } = await import(process.env.PLAYWRIGHT_MODULE ? pathToFileURL(process.env.PLAYWRIGHT_MODULE).href : 'playwright');

if (!process.argv[2] || !process.argv[3]) throw new Error('Usage: node test_browser.mjs EXPORTED_SITE SCREENSHOT_DIR');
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
  '.md': 'text/markdown; charset=utf-8',
  '.png': 'image/png',
  '.gif': 'image/gif',
};

function startStaticServer(rootDir) {
  return new Promise((resolve) => {
    const server = http.createServer((req, res) => {
      const urlPath = decodeURIComponent((req.url || '/').split('?')[0]);
      let rel = urlPath.endsWith('/') ? urlPath + 'index.html' : urlPath;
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
    server.listen(0, '127.0.0.1', () => {
      resolve({ server, port: server.address().port });
    });
  });
}

const { server, port } = await startStaticServer(SITE_DIR);
const baseUrl = `http://127.0.0.1:${port}/devices/waveshare-1.47b/`;
console.log(`Serving exported Pages bundle at ${baseUrl}`);

const browser = await chromium.launch({
  ...(process.env.CHROME_PATH ? {executablePath: process.env.CHROME_PATH} : {}),
  headless: true,
  args: ['--enable-webgl', '--ignore-gpu-blocklist'],
});

const consoleErrors = [];
const pageErrors = [];
const externalUrls = [];

try {
  // 1. DESKTOP CHECKS (1280 x 840)
  const desktopCtx = await browser.newContext({ viewport: { width: 1280, height: 840 }, deviceScaleFactor: 2 });
  const page = await desktopCtx.newPage();

  page.on('console', (msg) => {
    if (msg.type() === 'error') consoleErrors.push(msg.text());
  });
  page.on('pageerror', (err) => pageErrors.push(String(err)));
  page.on('request', (req) => {
    const u = req.url();
    if (!u.startsWith(`http://127.0.0.1:${port}/`) && !u.startsWith('data:') && !u.startsWith('blob:')) {
      externalUrls.push(u);
    }
  });

  await page.goto(baseUrl, { waitUntil: 'networkidle' });
  await page.waitForFunction(() => Boolean(window.__OPENTOY_VIEWER__));

  // Verify initial diagnostics & WebGL active
  const initDiag = await page.evaluate(() => window.__OPENTOY_VIEWER__.getScreenDiagnostics());
  assert.equal(initDiag.webglActive, true, 'Expected Three.js WebGL context active');
  assert.equal(initDiag.orientation, 'ROT1');
  assert.equal(initDiag.state.appShort, 'EYES1');
  assert.equal(initDiag.state.personaName, 'CURIOUS');
  assert.equal(initDiag.state.batteryText, 'BAT --');
  assert.deepEqual(initDiag.screenBoxMm.min, [-15.375, -8.695, 3.62]);
  assert.deepEqual(initDiag.screenBoxMm.max, [16.975, 8.695, 3.62]);

  // Verify zero horizontal overflow on desktop
  const deskOverflow = await page.evaluate(() => document.documentElement.scrollWidth <= window.innerWidth);
  assert.equal(deskOverflow, true, 'Unexpected horizontal overflow on desktop');

  await page.evaluate(() => window.__OPENTOY_VIEWER__.stepManual(350));
  await page.screenshot({ path: path.join(SHOT_DIR, 'desktop-hero-eyes1.png') });

  // Front view preset
  await page.click('[data-cam-preset="front"]');
  await page.waitForTimeout(120);
  await page.screenshot({ path: path.join(SHOT_DIR, 'desktop-front-eyes1.png') });

  // Regression: refit after resizing an existing desktop viewer to a narrow, tall stage.
  await page.setViewportSize({width: 980, height: 1400});
  await page.waitForTimeout(200);
  let bounds = await page.evaluate(() => window.__OPENTOY_VIEWER__.getScreenDiagnostics().projectedBoardBounds);
  assert.ok(bounds.minX > -0.98 && bounds.maxX < 0.98 && bounds.minY > -0.98 && bounds.maxY < 0.98,
    `Board clipped after resize: ${JSON.stringify(bounds)}`);
  await page.setViewportSize({width:1280, height:840});
  await page.waitForTimeout(150);

  // Regression: cancel a real 3D BOOT press and restore orbit on pointer cancellation / blur.
  for (const cancelEvent of ['pointercancel', 'blur']) {
    await page.click('[data-cam-preset="rear"]');
    await page.waitForTimeout(100);
    const button = await page.evaluate(() => window.__OPENTOY_VIEWER__.getScreenDiagnostics().buttonPositions.boot);
    await page.mouse.move(button.x, button.y);
    await page.mouse.down();
    await page.waitForTimeout(100);
    assert.equal(await page.evaluate(() => window.__OPENTOY_VIEWER__.adapter.getState().rawBootPressed), true);
    if (cancelEvent === 'pointercancel') await page.locator('#stage-canvas').dispatchEvent('pointercancel', {pointerId:1});
    else await page.evaluate(() => window.dispatchEvent(new Event('blur')));
    await page.mouse.up();
    await page.waitForTimeout(60);
    const diagnostic = await page.evaluate(() => window.__OPENTOY_VIEWER__.getScreenDiagnostics());
    assert.equal(diagnostic.state.rawBootPressed, false, `${cancelEvent} left BOOT pressed`);
    assert.equal(diagnostic.orbitEnabled, true, `${cancelEvent} left orbit disabled`);
  }
  await page.click('[data-app-id="2"]');
  await page.click('[data-cam-preset="rear"]');
  const reset3d = await page.evaluate(() => window.__OPENTOY_VIEWER__.getScreenDiagnostics().buttonPositions.reset);
  await page.mouse.click(reset3d.x, reset3d.y);
  await page.waitForTimeout(100);
  assert.equal(await page.evaluate(() => window.__OPENTOY_VIEWER__.adapter.getState().activeApp), 0, '3D RESET click must reset');
  await page.click('[data-cam-preset="front"]');

  // Real pointer short tap (<800ms) on #btn-boot -> cycles EYES1 -> EYES2
  await page.locator('#btn-boot').scrollIntoViewIfNeeded();
  const bootBox = await page.locator('#btn-boot').boundingBox();
  await page.mouse.move(bootBox.x + bootBox.width / 2, bootBox.y + bootBox.height / 2);
  await page.mouse.down();
  await page.waitForTimeout(130);
  await page.mouse.up();
  await page.waitForTimeout(90);
  let st = await page.evaluate(() => window.__OPENTOY_VIEWER__.adapter.getState());
  assert.equal(st.appShort, 'EYES2', `Expected short tap to cycle to EYES2, got ${st.appShort}`);
  assert.equal(st.buttonShort, 1);

  // Real pointer hold (>=800ms) on #btn-boot -> opens ROOT menu once, release-gated
  await page.mouse.down();
  await page.waitForTimeout(920);
  st = await page.evaluate(() => window.__OPENTOY_VIEWER__.adapter.getState());
  assert.equal(st.menuPage, 'ROOT', 'Expected >=800ms hold to open ROOT menu while still held');
  assert.equal(st.focus, 0);
  assert.equal(st.buttonLong, 1);
  await page.screenshot({ path: path.join(SHOT_DIR, 'desktop-menu-root.png') });
  // Release pointer -> must NOT advance focus or fire short press!
  await page.mouse.up();
  await page.waitForTimeout(90);
  st = await page.evaluate(() => window.__OPENTOY_VIEWER__.adapter.getState());
  assert.equal(st.menuPage, 'ROOT');
  assert.equal(st.focus, 0, 'Hold release must not leak a short press');
  assert.equal(st.buttonShort, 1);

  // Navigate to APPS -> Unavailable detail card -> BACK
  await page.click('#btn-boot-tap');
  await page.waitForTimeout(190);
  await page.click('#btn-boot-hold');
  await page.waitForTimeout(960);
  st = await page.evaluate(() => window.__OPENTOY_VIEWER__.adapter.getState());
  assert.equal(st.menuPage, 'APPS');
  for (let i = 0; i < 6; i++) {
    await page.click('#btn-boot-tap');
    await page.waitForTimeout(170);
  }
  await page.click('#btn-boot-hold');
  await page.waitForTimeout(960);
  st = await page.evaluate(() => window.__OPENTOY_VIEWER__.adapter.getState());
  assert.equal(st.detailCatalogIdx, 0);
  assert.equal(st.unavailableId, 'nearby-buddy');
  await page.screenshot({ path: path.join(SHOT_DIR, 'desktop-unavail-card.png') });

  // Gravity Water with simulated tilt & shake in 3D Hero view
  await page.click('[data-cam-preset="angled"]');
  await page.click('[data-app-id="2"]');
  await page.locator('#slider-tilt-x').fill('0.64');
  await page.locator('#slider-tilt-x').dispatchEvent('input');
  await page.locator('#slider-tilt-y').fill('0.44');
  await page.locator('#slider-tilt-y').dispatchEvent('input');
  await page.click('#btn-imu-shake');
  await page.waitForTimeout(350);
  await page.screenshot({ path: path.join(SHOT_DIR, 'desktop-water-tilt.png') });

  // Hello / Diag in Front Screen view (check unclipped cyan border & corner ticks)
  await page.click('[data-cam-preset="front"]');
  await page.click('[data-app-id="5"]');
  await page.waitForTimeout(160);
  await page.screenshot({ path: path.join(SHOT_DIR, 'desktop-hello-front.png') });

  // Orientation ROT1 -> ROT3 UV check
  await page.click('#btn-shortcut-rot');
  await page.waitForTimeout(80);
  const rot3Diag = await page.evaluate(() => window.__OPENTOY_VIEWER__.getScreenDiagnostics());
  assert.equal(rot3Diag.orientation, 'ROT3');
  await page.screenshot({ path: path.join(SHOT_DIR, 'desktop-hello-rot3.png') });
  await page.click('#btn-shortcut-rot');

  // Rear PCB preset
  await page.click('[data-cam-preset="rear"]');
  await page.waitForTimeout(160);
  await page.screenshot({ path: path.join(SHOT_DIR, 'desktop-rear-pcb.png') });

  // Boot-held gate across Hardware RESET
  await page.click('[data-cam-preset="angled"]');
  await page.check('#chk-hold-boot-reset');
  await page.click('#btn-reset');
  await page.waitForTimeout(100);
  st = await page.evaluate(() => window.__OPENTOY_VIEWER__.adapter.getState());
  assert.equal(st.buttonBootIgnored, true, 'Expected boot-held gate active after reset with BOOT held');
  const bootDomText = await page.locator('#st-boot').textContent();
  assert.equal(bootDomText, 'BOOT-HELD GATE');
  await page.waitForTimeout(920);
  st = await page.evaluate(() => window.__OPENTOY_VIEWER__.adapter.getState());
  assert.equal(st.playing, true, 'Boot-held BOOT must not open menu after 800ms');
  await page.uncheck('#chk-hold-boot-reset');
  await page.waitForTimeout(90);
  st = await page.evaluate(() => window.__OPENTOY_VIEWER__.adapter.getState());
  assert.equal(st.buttonBootIgnored, false);
  assert.equal(st.activeApp, 0);

  // Opt-in Autoplay Tour & Pause
  await page.click('#btn-tour');
  assert.equal(await page.evaluate(() => window.__OPENTOY_VIEWER__.tourActive), true);
  assert.equal(await page.locator('#tour-banner').isHidden(), false);
  await page.waitForFunction(() => window.__OPENTOY_VIEWER__.adapter.getState().activeApp === 2, null, {timeout:16000});
  assert.ok(Math.abs(Number(await page.locator('#slider-tilt-x').inputValue()) - 0.55) < 0.02);
  assert.equal(Number(await page.locator('#slider-tilt-y').inputValue()), 0.48);
  await page.locator('#slider-tilt-y').fill('0.22');
  // Let the scripted 180 ms shake finish before checking steady tilt.
  await page.waitForFunction(() => Math.abs(window.__OPENTOY_VIEWER__.adapter.getState().mappedAx - 0.55) < 0.02, null, {timeout:2000});
  await page.click('#btn-pause');
  assert.equal(await page.evaluate(() => window.__OPENTOY_VIEWER__.paused), true);
  assert.equal(await page.evaluate(() => window.__OPENTOY_VIEWER__.tourActive), false);

  await desktopCtx.close();

  // 2. MOBILE COARSE-POINTER CHECKS (375 x 812 & 320 x 640 reflow)
  const mobileCtx = await browser.newContext({
    viewport: { width: 375, height: 812 },
    isMobile: true,
    hasTouch: true,
    deviceScaleFactor: 2,
  });
  const mPage = await mobileCtx.newPage();
  mPage.on('console', (msg) => {
    if (msg.type() === 'error') consoleErrors.push(msg.text());
  });
  mPage.on('pageerror', (err) => pageErrors.push(String(err)));

  await mPage.goto(baseUrl, { waitUntil: 'networkidle' });
  await mPage.waitForFunction(() => Boolean(window.__OPENTOY_VIEWER__));
  await mPage.waitForTimeout(200);

  const mob375Ok = await mPage.evaluate(() => {
    const noOverflow = document.documentElement.scrollWidth <= window.innerWidth;
    const tapHeight = document.getElementById('btn-boot-tap').getBoundingClientRect().height;
    return { noOverflow, tapHeight };
  });
  assert.equal(mob375Ok.noOverflow, true, 'Unexpected horizontal overflow at 375px');
  assert.ok(mob375Ok.tapHeight >= 44, `Expected >=44px coarse target height, got ${mob375Ok.tapHeight}`);
  await mPage.screenshot({ path: path.join(SHOT_DIR, 'mobile-375-hero.png'), fullPage: false });

  await mPage.setViewportSize({ width: 320, height: 640 });
  await mPage.waitForTimeout(150);
  const mob320NoOverflow = await mPage.evaluate(
    () => document.documentElement.scrollWidth <= window.innerWidth
  );
  assert.equal(mob320NoOverflow, true, 'Unexpected horizontal overflow at 320px');
  await mPage.screenshot({ path: path.join(SHOT_DIR, 'mobile-320-reflow.png'), fullPage: false });

  await mobileCtx.close();
  const reducedCtx = await browser.newContext({viewport:{width:375,height:812}, reducedMotion:'reduce'});
  const reducedPage = await reducedCtx.newPage();
  await reducedPage.goto(baseUrl);
  await reducedPage.waitForFunction(() => Boolean(window.__OPENTOY_VIEWER__));
  assert.equal(await reducedPage.evaluate(() => window.__OPENTOY_VIEWER__.paused), true);
  const frozenFrames = await reducedPage.evaluate(() => window.__OPENTOY_VIEWER__.adapter.getState().frames);
  await reducedPage.waitForTimeout(200);
  assert.equal(await reducedPage.evaluate(() => window.__OPENTOY_VIEWER__.adapter.getState().frames), frozenFrames);
  await reducedPage.click('#btn-boot-tap');
  assert.equal(await reducedPage.evaluate(() => window.__OPENTOY_VIEWER__.adapter.getState().activeApp), 1);
  await reducedCtx.close();

  assert.deepEqual(consoleErrors, [], `Unexpected console errors: ${JSON.stringify(consoleErrors)}`);
  assert.deepEqual(pageErrors, [], `Unexpected page errors: ${JSON.stringify(pageErrors)}`);
  assert.deepEqual(externalUrls, [], `Unexpected external CDN/network requests: ${JSON.stringify(externalUrls)}`);

  console.log('ALL PLAYWRIGHT CHROME DESKTOP + MOBILE CHECKS PASSED!');
} finally {
  await browser.close();
  server.close();
}
