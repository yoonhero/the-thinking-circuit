async (page) => {
  // Run with playwright-cli run-code --filename=docs/design/ui/smoke.js.
  // Use a fresh browser session on the bundled renderer's preview of preview.html.
  await page.setViewportSize({ width: 1440, height: 980 });
  await page.emulateMedia({ reducedMotion: 'reduce' });
  await page.reload();
  const f = page.frameLocator('iframe');
  const frame = () => page.frames().find(x => x.parentFrame());
  const saved = () => frame().evaluate(() => openai.widgetState.privateContent);
  const box = async locator => {
    for (let i=0; i<3; i++) {
      const rect = await locator.boundingBox();
      if (rect) return rect;
      await frame().evaluate(() => new Promise(requestAnimationFrame));
    }
    throw Error('Control detached while measuring its pointer target.');
  };
  const assert = (condition, message) => { if (!condition) throw Error(message); };
  const action = name => f.getByRole('button', { name, exact: true });
  const port = (id, side, i = 0) => f.locator(`[data-port-node="${id}"][data-side="${side}"][data-index="${i}"]`);
  const connect = async (from, to, i = 0) => { await port(from, 'out').click(); await port(to, 'in', i).click(); };
  const capture = async name => {
    await page.mouse.move(10, 10);
    await f.locator('#nnc-workbench').screenshot({ path: `output/playwright/direct-${name}.png` });
  };
  const acceptReplacement = async () => { const confirm=f.locator('[data-action="confirm-replace"]'); if(await confirm.count())await confirm.click(); };
  const choose = async id => { await action('문제 목록').click(); await f.locator(`[data-puzzle="${id}"]`).click(); await acceptReplacement(); };
  const place = async (name, x, y) => {
    const b = await f.locator('.board').boundingBox();
    await action(name + ' 놓기').click();
    await page.mouse.click(b.x + x, b.y + y);
  };
  await choose('sort');
  await capture('empty');
  await action('전체 검사').click();
  assert((await saved()).check.results.every(r => r.waiting), 'Incomplete outputs must wait, not fail.');

  await place('빼기', 300, 210);
  await action('실행 취소').click();
  assert((await saved()).nodes.length === 4, 'Placement undo');
  await action('다시 실행').click();
  await place('ReLU', 580, 210);
  await place('빼기', 920, 145);
  await place('더하기', 920, 385);
  // Drag the remaining ReLU directly out of the tray.
  const tray = await action('ReLU 놓기').boundingBox();
  const b = await f.locator('.board').boundingBox();
  await page.mouse.move(tray.x + 40, tray.y + 30);
  await page.mouse.down();
  await page.mouse.move(b.x + 580, b.y + 385, { steps: 8 });
  await page.mouse.up();
  assert((await saved()).nodes.length === 9, 'Tray drag');
  for (const [from, to, i] of [
    ['a','n1',0], ['b','n1',1], ['n1','n2',0], ['a','n3',0], ['n2','n3',1],
    ['n2','n4',0], ['b','n5',0], ['n5','n4',1], ['n3','out-lo',0], ['n4','out-hi',0]
  ]) await connect(from, to, i);
  await action('전체 검사').click();
  let data = await saved();
  assert(data.check.results.filter(r => r.pass).length === 4 && data.caseIndex === 4, '4/6 and first counterexample 5');
  const inspected = data.edges.find(e => e.from === 'n5' && e.to === 'n4');
  await f.locator(`button[data-wire="${inspected.id}"]`).click();
  assert(await f.locator('.wire-number').textContent() === '0', 'Selected current value');
  await capture('failure');
  await connect('a', 'n5');
  assert((await saved()).edges.length === 10, 'Do not overwrite an occupied input.');
  await page.keyboard.press('Escape');
  await connect('n4', 'n1');
  assert((await saved()).edges.length === 10, 'Reject a cycle.');
  await page.keyboard.press('Escape');
  await f.locator('[data-node="n5"]').click();
  await action('선택 삭제').click();
  await f.getByRole('button', { name: '되돌리기', exact: true }).click();
  assert((await saved()).nodes.length === 9 && (await saved()).edges.length === 10, 'Delete toast restores node and attached wires.');
  await f.locator('[data-node="n5"]').click();
  await action('선택 삭제').click();
  await connect('b', 'n4', 1);
  await action('전체 검사').click();
  data = await saved();
  assert(data.check.pass && data.edges.length === 9, 'Repair must pass all 6 cases with 9 wires.');
  assert(await f.getByRole('textbox').count() === 0, 'No prediction prompt.');
  await capture('pass');

  // Replug an occupied input; undo restores its original endpoint and verdict.
  await place('ReLU', 580, 385);
  const added = (await saved()).nodes.find(n => !data.nodes.some(old => old.id === n.id));
  const from = await box(port('n4', 'in', 1));
  const to = await box(port(added.id, 'in'));
  await page.mouse.move(from.x + 14, from.y + 14);
  await page.mouse.down();
  await page.mouse.move(to.x + 14, to.y + 14, { steps: 8 });
  await page.mouse.up();
  assert((await saved()).edges.some(e => e.from === 'b' && e.to === added.id), 'Replug to another input');
  await action('실행 취소').click();
  await action('실행 취소').click();
  assert(await action('회로 저장').count() === 1, 'Undo restores the checked graph.');
  await action('회로 저장').click();
  const name = 'compare_swap';
  await f.getByRole('textbox', { name: '회로 이름', exact: true }).fill(name);
  await capture('naming');
  await action('저장').click();
  assert((await saved()).folded === name, 'Name and fold');
  await capture('folded');
  await action('회로 펼치기').click();
  assert((await saved()).edges.length === 9, 'Unfold retains the circuit.');
  assert(await action('내 회로 접기').count()===1,'Saving opens the dock.');
  await capture('dock');
  await action('내 회로 접기').click();

  await choose('neuron');
  for (const [name, x] of [['상수 곱하기',330],['상수 더하기',650],['ReLU',990]]) await place(name, x, 270);
  for (const [from, to] of [['x','n1'],['n1','n2'],['n2','n3'],['n3','out-y']]) await connect(from, to);
  const w = f.locator('[data-constant="n1"]'), bias = f.locator('[data-constant="n2"]');
  await w.fill('1.5'); await w.press('Enter');
  await bias.fill('-2'); await bias.press('Enter');
  await f.locator('[data-case="3"]').click();
  await action('전체 검사').click();
  assert((await saved()).check.pass, 'Neuron 4/4');
  await w.fill('0.5'); await w.press('Enter');
  await action('실행 취소').click();
  assert((await saved()).nodes.find(n => n.id === 'n1').value === 1.5, 'Constant undo');
  await w.fill('-');
  assert(await w.inputValue() === '-', 'Keep unfinished numeric input.');
  await w.press('Escape');
  assert(await w.inputValue() === '1.5', 'Escape restores the original number.');
  await bias.fill('-12.5'); await bias.press('Enter');
  assert((await saved()).nodes.find(n => n.id === 'n2').value === -12.5, 'Negative decimal');
  await action('실행 취소').click();
  await capture('constants');

  const layout = [];
  for (const width of [1440, 1100]) {
    await page.setViewportSize({ width, height: 1000 });
    await action('설정').focus(); await page.keyboard.press('f');
    const dimensions = await frame().evaluate(() => ({ viewport: innerWidth, scrollWidth: document.documentElement.scrollWidth }));
    assert(dimensions.scrollWidth === dimensions.viewport, 'No page overflow.');
    layout.push({ windowWidth: width, ...dimensions });
    await capture('desktop-' + width);
  }
  await page.setViewportSize({ width: 1440, height: 980 });
  await action('설정').click();
  assert(await f.locator('.game-head').evaluate(el => el.inert), 'Modal background is inert.');
  await page.keyboard.press('Tab');
  assert(await frame().evaluate(() => !!document.activeElement.closest('[role="dialog"]')), 'Modal focus trap');
  await page.keyboard.press('Escape');
  await choose('sort');
  const board = await f.locator('.board').boundingBox();
  await page.mouse.click(board.x + 700, board.y + 90);
  await page.keyboard.press('1'); await page.keyboard.press('Enter');
  await page.keyboard.press('Control+z');
  assert((await saved()).nodes.length === 4, 'Keyboard placement and undo');
  await page.keyboard.press('Space');
  assert((await saved()).check.results.every(r => r.waiting), 'Space checks the board.');
  await page.reload();
  await action('내 회로 펼치기').click();
  assert(await action(name+' 놓기').count()===1, 'Saved circuit persists in the dock.');
  const chip=await action(name+' 놓기').boundingBox(),boardBox=await f.locator('.board').boundingBox();
  await page.mouse.move(chip.x+chip.width/2,chip.y+chip.height/2);await page.mouse.down();
  await page.mouse.move(boardBox.x+650,boardBox.y+270,{steps:10});await page.mouse.up();
  let placed=await saved();const circuit=placed.nodes.find(n=>n.kind==='circuit');
  assert(!!circuit&&placed.nodes.length===5,'Drop a saved circuit as one connected component.');
  await connect('a',circuit.id,0);await connect('b',circuit.id,1);
  await port(circuit.id,'out',0).click();await port('out-lo','in').click();
  await port(circuit.id,'out',1).click();await port('out-hi','in').click();
  await action('전체 검사').click();
  assert((await saved()).check.pass,'Both saved-circuit outputs pass all six cases.');
  assert(await action('선 9 / 10').count()===1,'Internal wires and input fanout retain their cost.');
  await capture('composite');
  await f.locator('[data-node="'+circuit.id+'"]').click();await action('선택 삭제').click();
  await action('되돌리기').click();assert((await saved()).nodes.some(n=>n.kind==='circuit'),'Composite delete/undo.');
  return { sort: '4/6 → 6/6', neuron: '4/4', savedCircuit: 'dragged from dock → 6/6, wire cost 9', layout, nativeGameTest: false };
}
