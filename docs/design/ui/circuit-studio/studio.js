  const pinColors=[['잉크','#54565c'],['청록','#537c82'],['황토','#a17d43'],['자주','#8a6e87'],['올리브','#78855e'],['청회','#627d99']];
  let multi=new Set(),studioDraft=null,studioBase='',studioSaving=false,studioDiscard=false,studioView='chip',searchQuery='',libraryStamp='',lastSavedId=null,settlingIds=new Set(),stockBefore=null,stockFlashUntil=0,editorHistory=null,contextTarget=null;
  const selectedIds=()=>multi.size?[...multi].filter(id=>isPart(node(id))):selected?.type==='node'&&isPart(node(selected.id))?[selected.id]:[];
  const definitionById=id=>state.library.find(d=>d.id===id);
  const shortLabel=(text,limit)=>{let used=0,result='';for(const ch of [...text.normalize('NFC')]){const weight=ch.codePointAt(0)>255?2:1;if(used+weight>limit)return result+'…';result+=ch;used+=weight;}return result;};
  function graphState(){return {nodes:clone(state.nodes),edges:clone(state.edges),nextId:state.nextId};}
  function boardGrid(){const {x,y,z}=state.camera;return `<defs><pattern id="nnc-world-grid" width="20" height="20" patternUnits="userSpaceOnUse" patternTransform="translate(${x} ${y}) scale(${z})"><circle cx="10" cy="10" r="1" fill="#cdd1c6"/></pattern></defs><rect class="board-grid" x="0" y="0" width="${width}" height="${height}" fill="url(#nnc-world-grid)"/>`;}
  function costFor(graph){return StudioCore.parts(graph);}
  function heldCost(){return armed?(typeof armed==='object'?costFor(state.library[armed.saved].graph):{[armed]:1}):null;}
  function shortages(graph){const need=costFor(graph);return Object.keys(kinds).filter(k=>need[k]>remaining(k)).map(k=>({kind:k,amount:need[k]-remaining(k)}));}
  function inventoryText(missing){return missing.map(x=>kinds[x.kind].name+' '+x.amount+'개 부족').join(' · ');}
  function markInventory(){stockBefore=Object.fromEntries(Object.keys(kinds).map(k=>[k,remaining(k)]));stockFlashUntil=performance.now()+220;}
  function studioInitial(){
    const y=height*.45,x=width;
    state.nodes.push({id:'n1',kind:'sub',x:x*.25,y},{id:'n2',kind:'relu',x:x*.44,y},{id:'n3',kind:'sub',x:x*.69,y:height*.24},{id:'n4',kind:'add',x:x*.69,y:height*.68});
    state.edges=[['a','n1',0],['b','n1',1],['n1','n2',0],['a','n3',0],['n2','n3',1],['n2','n4',0],['b','n4',1],['n3','out-lo',0],['n4','out-hi',0]].map(([from,to,input],i)=>({id:'e'+(i+5),from,to,input}));state.nextId=14;
    const positive=StudioCore.extract(state,['n2']);positive.nodes.filter(n=>n.kind==='input')[0].name='값';positive.nodes.filter(n=>n.kind==='output')[0].name='출력';
    const difference=StudioCore.extract(state,['n1','n2']);outputNodes(difference)[0].name='결과';
    state.library=[{id:'c1',revision:1,name:'ReLU',graph:positive,puzzle:'sort'},{id:'c2',revision:1,name:'ReLU(a − b)',graph:difference,puzzle:'sort'}];state.nextDefinition=3;state.check=judge();multi=new Set(['n1','n2']);state.dockOpen=true;render();
  }





  function recipeMarkup(graph){const counts=costFor(graph);return Object.entries(counts).filter(([,n])=>n).map(([kind,n])=>`<span data-recipe-kind="${kind}"><svg viewBox="-78 -50 156 130" aria-hidden="true">${glyph(kind,false,kind==='mulc'?1:0)}</svg><span>× ${n}</span></span>`).join('');}


  function studioValidation(){
    if(!studioDraft.name.trim())return '회로 이름을 입력하세요';
    if(state.library.some(d=>d.id!==studioDraft.id&&d.name===studioDraft.name.trim()))return '이미 쓰는 회로 이름이에요';
    for(const kind of ['input','output']){const names=studioDraft.graph.nodes.filter(n=>n.kind===kind).map(n=>n.name.trim());if(names.some(n=>!n))return '입출력 이름을 입력하세요';if(new Set(names).size!==names.length)return '같은 쪽 단자의 이름은 서로 다르게 해 주세요';}
    return StudioCore.valid(studioDraft.graph);
  }

  function enterDefinition(){
    const error=studioValidation();if(error){if(ui('studio-error'))ui('studio-error').textContent=error;else notice(error);return;}
    if(!state.editorSession){editorHistory={history:clone(history),future:clone(future)};state.editorSession={definition:clone(studioDraft),returnBoard:{...graphState(),check:clone(state.check),caseIndex:state.caseIndex,camera:clone(state.camera),puzzle:state.puzzle}};}
    else state.editorSession.definition=clone(studioDraft);
    Object.assign(state,clone(studioDraft.graph));state.check=null;state.caseIndex=0;state.camera={x:0,y:0,z:1};state.folded=false;multi.clear();selected=null;history=[];future=[];closeDialog();fit();persist();
  }
  function exitDefinition(force=false){
    if(!state.editorSession)return;
    if(!force&&JSON.stringify(graphState())!==JSON.stringify(state.editorSession.definition.graph)){openDialog('discard-editor');return;}
    const old=state.editorSession.returnBoard;state.editorSession=null;Object.assign(state,old);history=editorHistory?.history||[];future=editorHistory?.future||[];editorHistory=null;multi.clear();selected=null;closeDialog();render();persist();
  }
  function selectionTools(){
    const host=ui('block-actions'),picks=selectedIds(),actions=ui('selection-actions'),editing=state.editorSession;
    host.hidden=true;
    if(picks.length===1&&!gesture&&!state.folded){const n=node(picks[0]),box=bodyBox(n),p=screen({x:n.x+box.r,y:n.y+box.t});host.hidden=false;host.style.left=Math.max(2,Math.min(width-30,p.x-6))+'px';host.style.top=Math.max(2,Math.min(height-30,p.y-31))+'px';host.querySelector('button').dataset.tooltip=(kinds[n.kind]?.name||n.name)+' 삭제 · Delete';}
    actions.hidden=!picks.length||!!gesture||!!state.folded||!!editing;
    if(!actions.hidden){const n=picks.length===1?node(picks[0]):null,newer=n?.kind==='circuit'&&definitionById(n.definitionId)?.revision>n.revision;actions.innerHTML=`<span class="selection-count">${picks.length}</span><button data-action="capture-circuit">${iconHtml('component')}회로로 만들기</button>${newer?`<button data-update-node="${n.id}">${iconHtml('refresh-cw')}새 수정본 적용</button>`:''}`;icons();}
    ui('editor-ribbon').hidden=!editing;if(editing)ui('editor-ribbon').innerHTML=`<button data-action="exit-definition">${iconHtml('arrow-left')}작업대</button><span>／</span><span>${esc(editing.definition.name)}</span>`;
  }
  function renderDock(){
    const toggle=root.querySelector('[data-action=dock]');root.querySelector('.bench-dock').classList.toggle('expanded',!!state.dockOpen);toggle.setAttribute('aria-expanded',String(!!state.dockOpen));toggle.setAttribute('aria-label',state.dockOpen?'내 회로 접기':'내 회로 펼치기');toggle.innerHTML=iconHtml('layers')+'<span>내 회로</span>'+iconHtml(state.dockOpen?'chevron-down':'chevron-up');
    const host=ui('dock-library');host.hidden=false;host.classList.toggle('open',!!state.dockOpen);host.inert=!state.dockOpen;host.setAttribute('aria-hidden',String(!state.dockOpen));
    const stamp=JSON.stringify(state.library.map(d=>[d.id,d.revision,d.name]))+'|'+searchQuery;if(stamp===libraryStamp&&host.childElementCount)return;libraryStamp=stamp;
    const focused=document.activeElement?.matches('[data-library-search]'),cursor=document.activeElement?.selectionStart;
    const query=searchQuery.normalize('NFC').toLocaleLowerCase(),found=state.library.map((d,i)=>({d,i})).filter(({d})=>(d.name+' '+inputNodes(d.graph).concat(outputNodes(d.graph)).map(p=>p.name).join(' ')).normalize('NFC').toLocaleLowerCase().includes(query));
    host.innerHTML=`<div class="library-content"><div class="library-head"><h3>내가 만든 회로</h3><label class="library-search">${iconHtml('search')}<input data-library-search aria-label="내 회로 검색" placeholder="회로 검색" value="${esc(searchQuery)}" autocomplete="off"></label></div>`+(found.length?'<div class="dock-circuits">'+found.map(({d,i})=>`<div class="dock-chip ${d.id===lastSavedId?'just-saved':''}"><button class="dock-chip-pick cursor-interaction" data-circuit="${i}" aria-label="${esc(d.name)} 놓기" data-tooltip="${esc(d.name)} · 끌어 놓기"><svg viewBox="-112 -56 224 112" aria-hidden="true">${circuitGlyph('',d.graph)}</svg><span class="dock-name">${esc(d.name)}</span><span class="dock-pin-summary">${esc(inputNodes(d.graph).map(n=>n.name).join(' · '))} → ${esc(outputNodes(d.graph).map(n=>n.name).join(' · '))}</span></button><div class="dock-chip-tools"><button class="icon" data-rename="${i}" aria-label="${esc(d.name)} 수정">${iconHtml('pencil')}</button><button class="icon delete-tool" data-delete-saved="${i}" aria-label="${esc(d.name)} 내 회로에서 삭제">${iconHtml('x')}</button></div></div>`).join('')+'</div>':`<p class="dock-empty">${searchQuery?'검색 결과가 없습니다':'내가 만든 회로'}</p>` )+'</div>';
    icons();if(focused){const search=host.querySelector('input');search.focus();search.setSelectionRange(cursor,cursor);}
  }
  function renderInventoryFeedback(){
    const need=heldCost(),host=ui('cost-note');host.hidden=!need||!!state.editorSession;
    if(need){const p=pointer?screen(pointer):{x:width/2,y:height/2},dock=root.querySelector('.bench-dock'),top=dock.getBoundingClientRect().top-surface.getBoundingClientRect().top,nearDock=state.dockOpen&&p.y>top-55;host.style.left=Math.max(12,Math.min(width-270,nearDock?width/2-100:p.x+28))+'px';host.style.top=Math.max(12,Math.min(height-40,nearDock?top-42:p.y+58))+'px';}
    for(const part of root.querySelectorAll('[data-part]')){
      const kind=part.dataset.part,left=remaining(kind),amount=need?.[kind]||0;
      part.querySelectorAll('.stock span').forEach((tick,i)=>{tick.classList.toggle('reserved',i<left&&i>=Math.max(0,left-amount));tick.classList.toggle('shortage',amount>left&&i<amount-left);tick.classList.toggle('spent',!!stockBefore&&performance.now()<stockFlashUntil&&i<stockBefore[kind]&&i>=left);});
    }
    if(need&&!state.editorSession){const missing=Object.keys(need).filter(k=>need[k]>remaining(k)).map(k=>({kind:k,amount:need[k]-remaining(k)}));host.classList.toggle('bad',!!missing.length);host.innerHTML=iconHtml(missing.length?'circle-slash':'layers')+'<span>'+(missing.length?inventoryText(missing):Object.entries(need).filter(([,n])=>n).map(([k,n])=>kinds[k].name+' −'+n).join(' · '))+'</span>';icons();}
  }
  function placeCircuit(index,p){
    const saved=state.library[index],missing=shortages(saved.graph);
    if(missing.length){announce(inventoryText(missing));renderInventoryFeedback();sound('reject');return;}
    const n={id:'n'+state.nextId,kind:'circuit',name:saved.name,definitionId:saved.id,revision:saved.revision,circuit:clone(saved.graph),x:Math.round(p.x/10)*10,y:Math.round(p.y/10)*10};
    if(wireCount()+internalWires(n)>puzzle().maxEdges){notice('선을 모두 사용했어요');sound('reject');return;}
    const before=snapshot();markInventory();state.nextId++;state.nodes.push(n);selected={type:'node',id:n.id};multi=new Set([n.id]);armed=null;pickupDock=null;state.dockOpen=false;settle([n.id]);commit(before);sound('place');
  }
  function updateInstance(id){
    const n=node(id),def=definitionById(n?.definitionId);if(!def)return;
    try{const result=StudioCore.rebind(graphState(),id,def),cost=costFor(result),missing=Object.keys(kinds).filter(k=>cost[k]>(puzzle().limit[k]||0)).map(k=>({kind:k,amount:cost[k]-puzzle().limit[k]}));if(missing.length)throw Error(inventoryText(missing));if(StudioCore.wireCost(result)>puzzle().maxEdges)throw Error('새 수정본을 적용할 선이 부족해요');const error=StudioCore.valid(result,{allowOpen:true});if(error)throw Error(error);const before=snapshot();markInventory();Object.assign(state,result);commit(before);closeDialog();notice('선택한 회로를 갱신했어요');}catch(error){if(ui('update-error'))ui('update-error').textContent=error.message;else notice(error.message);}
  }
