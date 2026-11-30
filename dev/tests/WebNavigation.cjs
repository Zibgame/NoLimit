// Development-only browser check. Install playwright-core in out/browser-check.
const assert = require('node:assert/strict');
const { chromium } = require('../../out/browser-check/node_modules/playwright-core');

(async () => {
  const browser = await chromium.launch({
    executablePath: process.env.NOLIMIT_CHROME || 'C:/Program Files/Google/Chrome/Application/chrome.exe',
    headless: true,
  });
  try {
    for (const offline of [false, true]) {
      const page = await browser.newPage({ viewport: { width: 1440, height: 1000 } });
      page.setDefaultTimeout(6000);
      const errors = [];
      page.on('pageerror', error => errors.push(error.message));
      if (offline) await page.route('**/api/**', route => route.abort());
      else await page.route('**/api/settings', route => route.fulfill({ json: { revision: 0 } }));
      await page.goto(process.env.NOLIMIT_WEB_URL || 'http://127.0.0.1:9876', { waitUntil: 'load' });
      await page.locator(offline ? '#connection.offline' : '#connection.online').waitFor();
      assert.deepEqual(errors, [], 'Interface initialization must not throw');
      assert.equal(await page.locator('#tiger-controls [data-setting]').count() > 0, true);
      const names = await page.locator('[data-tab]').evaluateAll(elements => elements.map(element => element.dataset.tab));
      for (const name of [...names, ...names.toReversed()]) {
        await page.locator(`[data-tab="${name}"]`).click();
        assert.equal(await page.locator('.nav-item.active').getAttribute('data-tab'), name);
        const visible = await page.locator('[data-panel]').evaluateAll(elements =>
          elements.filter(element => !element.hidden).map(element => element.dataset.panel));
        assert.deepEqual(visible, [name], 'Exactly the selected panel must be visible');
        assert.ok((await page.locator('#breadcrumb').textContent()).trim());
        assert.deepEqual(errors, [], `Menu ${name} must not throw`);
      }
      if (!offline) {
        // Intercept persistence: verify late-built controls without changing
        // the user's real settings or enabling any engine action.
        const [request] = await Promise.all([
          page.waitForRequest(request => request.url().endsWith('/api/settings') && request.method() === 'PATCH'),
          page.locator('[data-setting="tiger.mouseSensitivity"]').evaluate(element => {
            element.value = '1.25';
            element.dispatchEvent(new Event('input', { bubbles: true }));
          }),
        ]);
        assert.equal(request.postDataJSON().tiger.mouseSensitivity, 1.25);
        await page.locator('[data-tab="tiger"]').click();
        await page.locator('.keybind-capture[data-target="tiger.aimKeybind"]').click();
        const [keyRequest] = await Promise.all([
          page.waitForRequest(request => request.url().endsWith('/api/settings') && request.method() === 'PATCH'),
          page.keyboard.press('k'),
        ]);
        assert.equal(keyRequest.postDataJSON().tiger.aimKeybind, 'KeyK');
        assert.equal(Object.hasOwn(keyRequest.postDataJSON(), 'tiger.aimKeybind'), false);
      } else {
        assert.equal(await page.locator('.keybind-capture').first().isDisabled(), true);
      }
      await page.close();
      console.log(`Navigation: all ${names.length} menus passed (${offline ? 'engine disconnected' : 'engine connected'}).`);
    }
  } finally {
    await browser.close();
  }
})().catch(error => { console.error(error); process.exitCode = 1; });
