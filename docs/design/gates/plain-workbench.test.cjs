const test = require('node:test');
const assert = require('node:assert/strict');
const { join } = require('node:path');
const { pathToFileURL } = require('node:url');
const { chromium } = require('playwright');

test('뺄셈의 순서와 고정한 수가 회로 끝까지 반영된다', async () => {
  const browser = await chromium.launch({ channel: 'chrome' });
  try {
    const page = await browser.newPage();
    await page.goto(pathToFileURL(join(__dirname, 'plain-workbench.html')).href);
    const start = page.getByRole('textbox', { name: '시작값' });
    const take = page.getByRole('textbox', { name: '뺄 값' });
    const factor = page.getByRole('textbox', { name: '곱셈의 고정값' });
    const signals = () => page.locator('#difference, #rectified, #result').allTextContents();
    assert.deepEqual(await signals(), ['3', '3', '6']);

    await page.getByRole('button', { name: '두 입력 교환' }).click();
    assert.deepEqual(await signals(), ['−3', '0', '0']);
    await page.getByRole('button', { name: 'ReLU 계산식' }).press('Enter');
    assert.equal(await page.locator('#equation').textContent(), 'ReLU(−3) = 0');

    await start.fill('−1.25');
    await take.fill('−4');
    await factor.fill('−0.5');
    await factor.press('Enter');
    assert.deepEqual(await signals(), ['2.75', '2.75', '−1.375']);
    const cap = page.locator('#fixed-box');
    const initialBounds = await cap.boundingBox();
    await factor.fill('−123.75');
    const longerBounds = await cap.boundingBox();
    assert(longerBounds.width > initialBounds.width);
    assert(Math.abs(initialBounds.x + initialBounds.width - longerBounds.x - longerBounds.width) < 0.1);
    await factor.press('Escape');
    assert.equal(await factor.inputValue(), '−0.5');
    await factor.fill('−');
    await factor.press('Tab');
    assert.equal(await factor.inputValue(), '−0.5');

    await page.getByRole('link', { name: '조각 목록' }).click();
    await page.getByRole('heading', { name: '조각 목록' }).waitFor();
    assert.equal(await page.locator('#pieces figure:visible').count(), 9);
    await page.getByRole('link', { name: '회로 작업대' }).click();
    await page.getByRole('heading', { name: '회로 작업대' }).waitFor();
    assert.deepEqual(await signals(), ['2.75', '2.75', '−1.375']);
  } finally {
    await browser.close();
  }
});
