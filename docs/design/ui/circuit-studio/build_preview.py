"""Assemble the next UX study from the immutable, approved workbench."""
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent
s = (HERE.parent / 'ver0.1/preview.html').read_text().replace('nnc-workbench', 'nnc-studio')
s = s.replace('</style>', (HERE / 'motion-ui.css').read_text() + '\n</style>')
s = s.replace('<div class="fields"', '<div class="selection-actions" data-ui="selection-actions" hidden></div><div class="cost-note" data-ui="cost-note" hidden></div><div class="editor-ribbon" data-ui="editor-ribbon" hidden></div><div class="paper-context" data-ui="context" hidden></div><div class="fields"')
s = s.replace('aria-label="캡처" data-tooltip="캡처"', 'aria-label="이미지 캡처" data-tooltip="이미지 캡처"')
s = s.replace("settings:defaultSettings()};", "settings:defaultSettings(),nextDefinition:1,editorSession:null};")
s = s.replace('const puzzle=()=>puzzles[state.puzzle];', "const puzzle=()=>state.editorSession?{title:state.editorSession.definition.name,code:'내 회로',inputs:inputNodes(state).map(n=>n.id),outputs:outputNodes(state).map(n=>n.name),limit:Object.fromEntries(Object.keys(kinds).map(k=>[k,Infinity])),maxEdges:Infinity,cases:[inputNodes(state).map((n,i)=>i?1:3)],target:()=>[]}:puzzles[state.puzzle];")
s = re.sub(r'  const signature=.*?;\n', '  const signature=()=>StudioCore.semantic(state);\n', s)

def replace_function(name, replacement):
    global s
    start = re.search(r'  (?:async )?function '+name+r'\(', s).start()
    # All top-level function declarations end before the next two-space declaration.
    tail = re.search(r'\n  (?:async function |function |const |root\.addEventListener|surface\.addEventListener|document\.addEventListener|globalThis\.addEventListener)', s[start+3:])
    if not tail: raise ValueError(name)
    end = start + 3 + tail.start()
    s = s[:start] + replacement.rstrip() + s[end:]

studio = (HERE/'studio.js').read_text()
extras = (HERE/'interactions.js').read_text()
for name in ['saveName','selectionTools','renderDock','placeCircuit']:
    replace_function(name,'')
for name in ['persist','remove','renderDialog','renderGameMenu','capture','restore','circuitGlyph','pin','closeDialog','openDialog']:
    replace_function(name,'')
# Obsolete one-off folding UI is removed; real circuit instances now own folding.
replace_function('foldedDrawing','')
s = s.replace("if(state.folded)html+=foldedDrawing();else{", '{')
s = s.replace("if(validCheck()?.pass){openDialog('name');return;}", "if(state.editorSession||validCheck()?.pass){openStudio(null,'all');return;}")
s = s.replace("function check(){", "function check(){\n    if(state.editorSession){openStudio(null,'all');return;}")
s = s.replace("selected=null;draft=null;armed=null;state.folded=false;render();persist();}", "selected=null;multi.clear();draft=null;armed=null;state.folded=false;render();persist();}")
s = s.replace("const before=snapshot();const id='n'+state.nextId++;", "const before=snapshot();markInventory();const id='n'+state.nextId++;")
s = s.replace("selected={type:'node',id};armed=null;commit(before);", "selected={type:'node',id};multi=new Set([id]);armed=null;settle([id]);commit(before);")
s = s.replace("picked=selected?.type==='node'&&selected.id===n.id", "picked=multi.has(n.id)||(selected?.type==='node'&&selected.id===n.id)")
s = s.replace("bad=value!==null&&(!Number.isFinite(value)||Math.abs(value-expected)>.001)", "bad=!state.editorSession&&value!==null&&(!Number.isFinite(value)||Math.abs(value-expected)>.001)")
s = s.replace('${n.name}</text>', '${esc(n.name)}</text>')
s = s.replace("${value===null||bad?", "${!state.editorSession&&(value===null||bad)?")
s = s.replace("const bounds=bodyBox(n),box=", "html='<g class=\"body-surface\">'+html+'</g>';\n    const bounds=bodyBox(n),box=")
s = s.replace("if(n.kind==='circuit')return {l:-82,r:82,t:-38,b:38};", "if(n.kind==='circuit'){const h=Math.max(76,(Math.max(inputsOf(n),outputsOf(n))-1)*36+32);return {l:-82,r:82,t:-h/2,b:h/2};}")
s = s.replace('class="node" data-node-view=', 'class="node ${gesture?.type===\'node\'&&gesture.moved&&gesture.starts?.[n.id]?\'lifted\':settlingIds.has(n.id)?\'settling\':\'\'}" data-node-view=')
s = s.replace("board.innerHTML=html+'</g>';", "if(gesture?.type==='marquee'){const a=gesture.origin,b=pointer;html+=`<rect x=\"${Math.min(a.x,b.x)}\" y=\"${Math.min(a.y,b.y)}\" width=\"${Math.abs(a.x-b.x)}\" height=\"${Math.abs(a.y-b.y)}\" fill=\"#537c8210\" stroke=\"#537c82\" stroke-width=\"1\"/>`;}\n    board.innerHTML=html+'</g>';")
s = s.replace("{length:count}", "{length:Number.isFinite(count)?count:0}")
s = s.replace("{length:puzzle().maxEdges}", "{length:Number.isFinite(puzzle().maxEdges)?puzzle().maxEdges:0}")
s = s.replace("ui('samples').innerHTML=puzzle().cases.map", "ui('samples').innerHTML=state.editorSession?'':puzzle().cases.map")
s = s.replace("const spool=root.querySelector('[data-action=limits]');", "const spool=root.querySelector('[data-action=limits]');spool.hidden=!!state.editorSession;")
s = s.replace("ui('title').textContent=puzzle().title;", "root.querySelector('[data-action=puzzles]').disabled=!!state.editorSession;ui('title').textContent=puzzle().title;")
s = s.replace("label=state.folded?'회로 펼치기':verdict?.pass?'회로 저장':'전체 검사'", "label=state.editorSession?'변경 저장':verdict?.pass?'회로 저장':'전체 검사'")
s = s.replace("const icon=state.folded?'unfold-horizontal':verdict?.pass?'bookmark-plus':'play'", "const icon=state.editorSession||verdict?.pass?'bookmark-plus':'play'")
s = s.replace("function render(){applySettings();renderCanvas();chrome();}", "function render(){applySettings();renderCanvas();chrome();renderInventoryFeedback();}")
s = s.replace("if(gesture?.type!=='wire-shape')render();", "if(gesture?.type!=='wire-shape')render();")
s = s.replace("else if(body&&!state.folded){const n=node(body.dataset.node);selected={type:'node',id:n.id};gesture={type:'node',id:n.id,start:clone(n),origin:pointer,before:snapshot(),x:e.clientX,y:e.clientY,moved:false};}", "else if(body&&!state.folded){const n=node(body.dataset.node);if(!isPart(n))return;if(e.shiftKey){if(multi.has(n.id))multi.delete(n.id);else multi.add(n.id);selected=multi.size?{type:'node',id:[...multi].at(-1)}:null;render();e.preventDefault();return;}if(!multi.has(n.id))multi=new Set([n.id]);selected={type:'node',id:n.id};settlingIds.clear();gesture={type:'node',id:n.id,starts:Object.fromEntries(selectedIds().map(id=>[id,clone(node(id))])),origin:pointer,before:snapshot(),x:e.clientX,y:e.clientY,moved:false};}")
s = s.replace("const n=node(gesture.id),p=world(e);n.x=gesture.start.x+p.x-gesture.origin.x;n.y=gesture.start.y+p.y-gesture.origin.y;", "const p=world(e),dx=p.x-gesture.origin.x,dy=p.y-gesture.origin.y;for(const [id,start]of Object.entries(gesture.starts)){node(id).x=start.x+dx;node(id).y=start.y+dy;}for(const edge of state.edges){if(gesture.starts[edge.from]&&gesture.starts[edge.to]){const original=gesture.before.edges.find(v=>v.id===edge.id);if(original.bends)edge.bends=original.bends.map(b=>({...b,x:b.x+dx,y:b.y+dy}));}}")
s = s.replace("else if(!state.folded){selected=null;gesture={type:'pan'", "else if(!state.folded&&e.shiftKey){selected=null;multi.clear();gesture={type:'marquee',origin:pointer,x:e.clientX,y:e.clientY,moved:false};}\n    else if(!state.folded){selected=null;multi.clear();gesture={type:'pan'")
s = s.replace("else if(g.type==='node'&&g.moved)commit(g.before);", "else if(g.type==='node'&&g.moved){settle(Object.keys(g.starts));commit(g.before);}\n    else if(g.type==='marquee'){const a=g.origin,b=world(e);multi=new Set(opNodes().filter(n=>n.x>=Math.min(a.x,b.x)&&n.x<=Math.max(a.x,b.x)&&n.y>=Math.min(a.y,b.y)&&n.y<=Math.max(a.y,b.y)).map(n=>n.id));selected=multi.size?{type:'node',id:[...multi][0]}:null;}")
s = s.replace("selected={type:'wire',", "multi.clear();selected={type:'wire',")
# Undo accidental statement insertion after conditional expressions is avoided by explicit sites above.
s = s.replace("if(edge)multi.clear();selected={type:'wire',id:edge.id};", "if(edge){multi.clear();selected={type:'wire',id:edge.id};}")
s = s.replace("if(e.target===ui('overlay')&&!['name','rename','delete-saved','replace'].includes(dialog))", "if(e.target===ui('overlay')&&!['studio','delete-saved','replace','discard-editor','update'].includes(dialog))")
s = s.replace("openDialog('rename',{index:Number(el.dataset.rename)},true);", "editDefinition(Number(el.dataset.rename));")
s = s.replace("case 'capture':capture();break;", "case 'capture':capture();break;case 'capture-circuit':openStudio();break;case 'exit-definition':exitDefinition();break;case 'discard-editor':exitDefinition(true);break;case 'confirm-update':updateInstance(dialogData.id);break;")
s = s.replace("case 'confirm-delete':state.library.splice", "case 'confirm-delete':libraryStamp='';state.library.splice")
s = s.replace("case 'dock':state.dockOpen=", "case 'dock':libraryStamp='';state.dockOpen=")
s = s.replace("if(dialog){if(e.key==='Escape'){e.preventDefault();backDialog();}", "if(dialog){if(e.key==='Escape'){e.preventDefault();if(dialog==='studio'){if(activePort){closePortEditor();}else closeStudio();}else backDialog();}")
s = s.replace("if(e.key==='Enter'&&['name','rename'].includes(dialog)&&e.target.id==='nn2-name'){e.preventDefault();saveName();}", "if(e.key==='Enter'&&(e.metaKey||e.ctrlKey)&&dialog==='studio'){e.preventDefault();saveName();}")
s = s.replace("if(e.target.matches('input,textarea,select'))return;", "if(e.target.matches('input,textarea,select'))return;\n    if((e.metaKey||e.ctrlKey)&&e.key.toLowerCase()==='f'){e.preventDefault();state.dockOpen=true;libraryStamp='';render();ui('dock-library').querySelector('input')?.focus();return;}\n    if((e.metaKey||e.ctrlKey)&&e.key.toLowerCase()==='g'){e.preventDefault();openStudio();return;}")
s = s.replace("gesture=null;draft=null;armed=null;selected=null;render();", "gesture=null;draft=null;armed=null;selected=null;multi.clear();render();")
s = s.replace("globalThis.addEventListener('blur',()=>{shiftHeld=false;if(draft)scheduleRender();});", "globalThis.addEventListener('blur',()=>{shiftHeld=false;if(gesture?.before)Object.assign(state,gesture.before);gesture=null;draft=null;armed=null;render();});")
s = s.replace("if(!restored)newBoard('sort');else render();", "restored=restore(globalThis.openai?.widgetState?.privateContent);if(!restored){newBoard('sort');studioInitial();}else render();")
# Core definitions must initialize before startup. Event handlers are registered afterward.
anchor="  root.addEventListener('input'"
idx=s.index(anchor)
s=s[:idx]+'\n'+(HERE/'model.js').read_text()+'\n'+studio+'\n'+(HERE/'composer.js').read_text()+'\n'+extras+'\n'+(HERE/'surfaces.js').read_text()+'\n'+s[idx:]
s=s.replace('<div class="fields"', '<div class="capture-layer" data-ui="capture-layer" hidden></div><div class="capture-thumb" data-ui="capture-thumb" hidden></div><div class="fields"')
s=s.replace("if(part&&!part.disabled){armed=", "if(part&&!part.disabled){pickupStarted();pointer=world(e);armed=")
s=s.replace("gesture.over=inside(e);", "gesture.over=inside(e);if(gesture.type==='part'&&gesture.moved)shrinkPickup();")
s=s.replace("if(g.type==='part'&&g.moved){if(inside(e))placeArmed(world(e));else armed=null;}", "if(g.type==='part'&&g.moved){if(inside(e))placeArmed(world(e));else{armed=null;cancelPickup();}}else if(g.type==='part'){shrinkPickup();}")
s=s.replace("gesture=null;draft=null;armed=null;selected=null;multi.clear();render();", "gesture=null;draft=null;armed=null;cancelPickup();selected=null;multi.clear();render();")
s=s.replace("gesture=null;draft=null;armed=null;render();", "gesture=null;draft=null;armed=null;cancelPickup();render();")
s=s.replace("if(dialog||(!keyboardOwner&&!e.ctrlKey&&!e.metaKey))return;", "if(captureMode){e.preventDefault();return;}if(dialog||(!keyboardOwner&&!e.ctrlKey&&!e.metaKey))return;")
s=s.replace("if(palettePort){closePalette();}", "if(activePort){closePortEditor();}")
s=s.replace('회로로 만들기','회로 저장').replace('새 수정본 적용','변경 내용 적용').replace('보관함에서 삭제','내 회로에서 삭제')
s=s.replace('  function renderCanvas(){', "  function renderCanvas(){\n    board.style.setProperty('--shadow-unit',(1/state.camera.z)+'px');")
s=s.replace('    html+=`<g transform="translate(${state.camera.x}', '    html+=boardGrid();\n    html+=`<g transform="translate(${state.camera.x}',1)
s=s.replace('<g opacity=".38" transform="translate(${pointer.x}', '<g class="held-piece" opacity=".92" transform="translate(${pointer.x}')
(HERE/'preview.html').write_text(s)
print(f'{len(s.encode())} bytes: {HERE / "preview.html"}')
