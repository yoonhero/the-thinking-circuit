const test = require('node:test');
const assert = require('node:assert/strict');
const { join } = require('node:path');
const { pathToFileURL } = require('node:url');
const { chromium } = require('playwright');

test('두 입력을 교환해도 단자 역할은 고정되고 차의 부호가 바뀐다', async () => {
  const browser = await chromium.launch({ channel: 'chrome' });
  try {
    const page = await browser.newPage();
    const url = pathToFileURL(join(__dirname, 'relu-multiply.html'));
    url.hash = 'subtract';
    await page.goto(url.href);
    const result = page.locator('#subtract [data-signal="sub"]');
    assert.equal(await result.textContent(), '3');
    const shape = page.locator('#subtract image');
    const initial = await shape.boundingBox();
    await page.getByRole('button', { name: '두 입력 교환' }).click();
    assert.equal(await result.textContent(), '−3');
    const start = page.getByRole('textbox', { name: '시작값' });
    const take = page.getByRole('textbox', { name: '뺄 값' });
    for (const [a, b, expected] of [[2, 2, '0'], [5, -2, '7'], [-2, 3, '−5'], [0.5, -2, '2.5']]) {
      await start.fill(String(a));
      await take.fill(String(b));
      assert.equal(await result.textContent(), expected);
      assert.deepEqual(await shape.boundingBox(), initial);
    }
    await page.getByRole('link', { name: '전체 비교' }).click();
    await page.locator('body:not(.focus-sub)').waitFor();
    assert.equal(await page.locator('figure:visible').count(), 4);
  } finally {
    await browser.close();
  }
});
