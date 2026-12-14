async (page) => {
  // Run after smoke.js (or dock-smoke.js) on the standalone preview.
  await page.setViewportSize({width:1440,height:900});
  await page.reload();
  const f=page.frameLocator('iframe'),frame=()=>page.frames().find(x=>x.parentFrame());
  const saved=()=>frame().evaluate(()=>openai.widgetState.privateContent);
  const assert=(ok,message)=>{if(!ok)throw Error(message);};
  const button=name=>f.getByRole('button',{name,exact:true});
  const port=(id,side,i=0)=>f.locator(`[data-port-node="${id}"][data-side="${side}"][data-index="${i}"]`);
  const settle=()=>frame().evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve))));
  const worldPoint=async(x,y)=>{const box=await f.locator('.board').boundingBox(),camera=(await saved()).camera;return {x:box.x+x*camera.z+camera.x,y:box.y+y*camera.z+camera.y};};
  const clickWorld=async(x,y)=>{const p=await worldPoint(x,y);await page.mouse.click(p.x,p.y);await settle();};
  const edge=async id=>(await saved()).edges.find(e=>e.id===id);
  const count=async id=>(await edge(id)).bends?.length||0;
  const pathPoint=async(id,fraction=.5)=>{
    const offset=await page.locator('iframe').boundingBox();
    const p=await f.locator(`[data-wire-path="${id}"]`).evaluate((path,t)=>{const p=path.getPointAtLength(path.getTotalLength()*t).matrixTransform(path.getScreenCTM());return {x:p.x,y:p.y};},fraction);
    return {x:p.x+offset.x,y:p.y+offset.y};
  };
  const wireClick=async(id,options={},fraction=.5)=>{const p=await pathPoint(id,fraction);await page.mouse.click(p.x,p.y,options);await settle();};
  const undo=async()=>{await button('실행 취소').click();await settle();};
  const passed=async()=>{assert(await button('회로 저장').count()===1,'Route edits preserve the checked verdict.');assert(await button('선 9 / 10').count()===1,'Waypoints do not cost connections.');};
  const diagonal=async id=>f.locator(`[data-wire-path="${id}"]`).evaluate(path=>{
    const commands=path.getAttribute('d').match(/[MLQ][^MLQ]+/g);let p=null,found=false;
    for(const command of commands){const n=command.slice(1).trim().split(/[ ,]+/).map(Number),end={x:n.at(-2),y:n.at(-1)};if(command[0]==='L'&&p&&Math.abs(p.x-end.x)>.001&&Math.abs(p.y-end.y)>.001)found=true;p=end;}
    return found;
  });
  // Rebuild from the real dock so this test can also be repeated after a failure.
  await button('문제 목록').click();await button('현재 문제 다시 시작').click();
  if(await f.locator('[data-action="confirm-replace"]').count())await f.locator('[data-action="confirm-replace"]').click();
  if(await button('내 회로 펼치기').count())await button('내 회로 펼치기').click();
  await button((await saved()).library[0].name+' 놓기').click();await clickWorld(650,270);
  const placed=(await saved()).nodes.find(n=>n.kind==='circuit');
  for(const [from,to,input,output]of [['a',placed.id,0,0],['b',placed.id,1,0],[placed.id,'out-lo',0,0],[placed.id,'out-hi',0,1]]){await port(from,'out',output).click();await port(to,'in',input).click();}
  await button('전체 검사').click();
  if(await button('내 회로 접기').count())await button('내 회로 접기').click();
  const initial=await saved(),circuit=initial.nodes.find(n=>n.kind==='circuit');
  assert(circuit&&initial.check.pass,'Start with the checked composite from smoke.js.');
  const original=initial.edges.find(e=>e.from==='a'&&e.to===circuit.id);
  assert(await diagonal(original.id),'Default routing allows diagonal segments.');
  await wireClick(original.id);
  assert(await count(original.id)===0,'Single click selects without adding a waypoint.');
  assert(await f.locator('[data-ui="block-actions"]').isHidden(),'A selected wire has no delete button.');
  await page.keyboard.press('Delete');
  assert(!(await edge(original.id)),'Delete removes the selected connection.');
  await undo();
  await page.keyboard.down('Alt');await wireClick(original.id);await page.keyboard.up('Alt');
  assert(!(await edge(original.id)),'Alt click removes the connection.');
  await undo();
  await wireClick(original.id);await page.keyboard.press('Delete');
  await port('a','out').click();await clickWorld(270,85);
  await page.keyboard.down('Shift');await clickWorld(420,120);await page.keyboard.up('Shift');
  await page.keyboard.press('Backspace');
  assert(await f.locator('.draft-bend').count()===1,'Backspace removes only the last draft waypoint.');
  await page.keyboard.down('Shift');await clickWorld(420,120);await port(circuit.id,'in',0).click();await page.keyboard.up('Shift');
  let current=(await saved()).edges.find(e=>e.from==='a'&&e.to===circuit.id),id=current.id;
  assert(current.bends.length===2&&!current.bends[0].axis&&current.bends[1].axis&&current.axis,'Mixed free and Shift-constrained segments are saved.');
  await button('전체 검사').click();await passed();

  // Dragging a completed line adds a point, in one undo operation.
  let p=await pathPoint(id,.18);await page.mouse.move(p.x,p.y);await page.mouse.down();await page.mouse.move(p.x+20,p.y+45,{steps:8});await page.mouse.up();await settle();
  assert(await count(id)===3,'Dragging a line inserts a waypoint.');await passed();
  await undo();assert(await count(id)===2,'One undo restores the previous route.');
  await button('다시 실행').click();assert(await count(id)===3,'Redo restores the route.');await passed();
  await wireClick(id);
  let before=(await edge(id)).bends[0],point=await worldPoint(before.x,before.y);
  await page.mouse.move(point.x,point.y);await page.keyboard.down('Shift');await page.mouse.down();await page.mouse.move(point.x+60,point.y+15,{steps:8});await page.mouse.up();await page.keyboard.up('Shift');await settle();
  let after=(await edge(id)).bends[0];
  assert(after.x!==before.x&&after.y===before.y,'Shift drags the selected waypoint along one axis.');
  assert(await count(id)===3,'Dragging a visible handle does not create another point.');
  await page.keyboard.press('Delete');
  assert(await count(id)===2&&(await saved()).edges.length===4,'Delete on a waypoint removes only that point.');await passed();
  await settle();
  await wireClick(id,{clickCount:2,delay:100},.24);
  assert(await count(id)===3,'Double click inserts exactly one waypoint.');await passed();
  // Alt click on a handle is local deletion, not topology deletion.
  current=await edge(id);point=await worldPoint(current.bends[0].x,current.bends[0].y);
  await page.keyboard.down('Alt');await page.mouse.click(point.x,point.y);await page.keyboard.up('Alt');await settle();
  assert(await count(id)===2&&(await saved()).edges.length===4,'Alt click on a point preserves the connection.');
  await undo();

  const output=(await saved()).edges.find(e=>e.from===circuit.id&&e.to==='out-lo');
  await wireClick(output.id);await page.keyboard.press('Delete');
  await port(circuit.id,'out',0).click();await page.keyboard.down('Shift');await port('out-lo','in').click();await page.keyboard.up('Shift');
  const right=(await saved()).edges.find(e=>e.from===circuit.id&&e.to==='out-lo');
  assert(right.axis&&!await diagonal(right.id),'Shift routing has only horizontal and vertical straight segments.');
  await button('전체 검사').click();await passed();

  const snapshot=JSON.stringify((await saved()).edges);
  await port('a','out').click();await clickWorld(200,60);await page.keyboard.press('Escape');
  assert(JSON.stringify((await saved()).edges)===snapshot&&await f.locator('.draft-bend').count()===0,'Escape cancels an unfinished route.');
  await port('a','out').click();await clickWorld(200,60);p=await worldPoint(250,70);await page.mouse.click(p.x,p.y,{button:'right'});
  assert(JSON.stringify((await saved()).edges)===snapshot&&await f.locator('.draft-bend').count()===0,'Right click cancels an unfinished route.');
  const inputBox=await port(circuit.id,'in',0).boundingBox();p=await worldPoint(380,70);
  await page.mouse.move(inputBox.x+14,inputBox.y+14);await page.mouse.down();await page.mouse.move(p.x,p.y,{steps:8});await page.keyboard.press('Escape');await page.mouse.up();
  assert(JSON.stringify((await saved()).edges)===snapshot,'Cancelled replug preserves the original wire.');
  await page.reload();await passed();assert(JSON.stringify((await saved()).edges)===snapshot,'Reload preserves bends and routing modes.');
  await wireClick(id);
  await page.mouse.move(10,10);await f.locator('#nnc-workbench').screenshot({path:'output/playwright/wire-routing.png'});
  assert(await f.getByRole('toolbar',{name:'화면 도구'}).locator('button').count()===3,'Header contains only three global actions.');
  const aligned=await f.locator('.global-tools').evaluate(el=>{const a=el.getBoundingClientRect(),b=el.parentElement.getBoundingClientRect();return Math.abs(b.right-a.right-28)<1;});
  assert(aligned,'Toolbar aligns with the header right inset.');
  await page.setViewportSize({width:1100,height:720});await button('설정').click();await button('조작').click();
  assert(await f.getByRole('dialog').evaluate(el=>{const r=el.getBoundingClientRect(),p=document.getElementById('nnc-workbench').getBoundingClientRect();return r.top>=p.top&&r.bottom<=p.bottom;}),'Controls instructions fit the minimum desktop.');
  await f.locator('#nnc-workbench').screenshot({path:'output/playwright/wire-controls.png'});
  await button('뒤로').click();await button('게임으로 돌아가기').click();
  await page.setViewportSize({width:1440,height:900});
  return {freeAngle:true,shiftOrthogonal:true,clickWaypoints:true,dragWaypoints:true,doubleClick:true,deleteWireWithoutButton:true,deletePoint:true,cancel:true,undoRedo:true,persisted:true,verdictPreserved:true,wireCost:9,designVersion:null};
}
