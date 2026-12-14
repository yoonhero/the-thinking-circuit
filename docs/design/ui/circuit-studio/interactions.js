  let captureOptions={scope:'all',grid:true,labels:true,values:true},consumeContextClick=false;
  function settle(ids){settlingIds=new Set(ids);setTimeout(()=>{settlingIds.clear();renderCanvas();},150);}
  function portMark(side,color,shape=side==='in'?'square':'circle'){if(shape==='diamond')return `<path d="M0 -7 L7 0 L0 7 L-7 0 Z" fill="#f7f7f3" stroke="${color}" stroke-width="2"/><circle r="1.7" fill="${color}"/>`;return shape==='square'?`<rect x="-5.5" y="-5.5" width="11" height="11" rx="1" fill="#f7f7f3" stroke="${color}" stroke-width="2"/><rect x="-1.6" y="-1.6" width="3.2" height="3.2" fill="${color}"/>`:`<circle r="5.5" fill="#f7f7f3" stroke="${color}" stroke-width="2"/><circle r="2" fill="${color}"/>`;}
  function circuitGlyph(name,graph){const label=[...name].length>12?[...name].slice(0,11).join('')+'…':name,ins=inputNodes(graph),outs=outputNodes(graph),h=Math.max(76,(Math.max(ins.length,outs.length)-1)*36+32);let html=`<path d="M-82 ${-h/2} H68 L82 ${-h/2+14} V${h/2} H-82Z" fill="#141519"/><path d="M-77 ${-h/2+5} H65 L77 ${-h/2+17} V${h/2-5} H-77Z" fill="none" stroke="#54565c" stroke-width="1"/>`;
    for(const [side,list] of [['in',ins],['out',outs]])list.forEach((n,i)=>{const y=(i-(list.length-1)/2)*36,x=side==='in'?-98:98;html+=`<path d="M${x} ${y} H${side==='in'?-82:82}" stroke="#141519" stroke-width="3"/><g transform="translate(${x} ${y})">${portMark(side,n.color,n.shape)}</g>`;});
    return html+`<text class="chip-name" x="0" y="5" fill="#f7f7f3" style="fill:#f7f7f3;font-size:13px" font-family="monospace" text-anchor="middle">${esc(label)}</text>`;
  }
  function pin(id,side,index,x,y,label){const n=node(id),p=n?.kind==='circuit'?(side==='in'?inputNodes(n.circuit):outputNodes(n.circuit))[index]:null;return `<g transform="translate(${x} ${y})">${p?portMark(side,p.color,p.shape):`<use href="#nn2-${side==='out'?'out':'in'}"/>`}<foreignObject x="-14" y="-14" width="28" height="28"><button xmlns="http://www.w3.org/1999/xhtml" type="button" class="hit port-hit" data-port-node="${id}" data-side="${side}" data-index="${index}" aria-label="${esc(p?label+' '+p.name:label)}" data-tooltip="${esc(p?p.name:side==='out'?'연결 · 빈 곳 클릭으로 꺾기 · Shift 직각':'입력 단자')}"></button></foreignObject></g>`;}
  async function persist(){
    const data={version:4,...state},serialized=JSON.stringify(data);
    if(new TextEncoder().encode(serialized).length>15500){notice('이 미리보기의 저장 공간이 부족해요');return false;}
    lastSentState=serialized;
    try{await globalThis.openai?.setWidgetState?.({modelContent:{view:state.editorSession?'회로 내부 편집':'작업대',parts:opNodes().length,wires:state.edges.length,circuits:state.library.map(d=>d.name),passed:validCheck()?.pass||false},privateContent:data});return true;}
    catch{notice('저장하지 못했어요. 작업은 화면에 남아 있어요');return false;}
  }
  function restore(data){
    if(data?.version!==4||!puzzles[data.puzzle]||!Array.isArray(data.nodes)||!Array.isArray(data.edges)||!Array.isArray(data.library))return false;
    try{if(StudioCore.valid(data,{allowOpen:true})||data.library.some(d=>!d.id||!d.revision||StudioCore.valid(d.graph)))return false;}catch{return false;}
    for(const key of Object.keys(state))if(Object.hasOwn(data,key))state[key]=clone(data[key]);
    state.caseIndex=Math.min(puzzle().cases.length-1,Math.max(0,state.caseIndex||0));return true;
  }
  function remove(){
    if(!selected)return;const before=snapshot();let label='선을 삭제했어요';markInventory();
    if(selected.type==='node'){const ids=new Set(selectedIds());if(!ids.size)return;state.nodes=state.nodes.filter(n=>!ids.has(n.id));state.edges=state.edges.filter(e=>!ids.has(e.from)&&!ids.has(e.to));label=ids.size===1?'조각을 삭제했어요':ids.size+'개 조각을 삭제했어요';}
    else if(Number.isInteger(selected.bend)){const edge=state.edges.find(e=>e.id===selected.id);edge.bends.splice(selected.bend,1);label='꺾는 점을 삭제했어요';}
    else state.edges=state.edges.filter(e=>e.id!==selected.id);
    multi.clear();selected=null;draft=null;commit(before);sound('remove');notice(label,true);
  }
  function renderDialog(){
    const host=ui('overlay');host.classList.remove('game-overlay','studio-overlay','composer-overlay');
    if(dialog==='studio'){renderStudio();return;}
    if(['settings','options'].includes(dialog)){host.classList.add('game-overlay');renderGameMenu();return;}
    let title='',body='',foot='';
    if(dialog==='puzzles'){
      title='문제 선택';body=Object.entries(puzzles).map(([id,p])=>`<button class="choice" data-puzzle="${id}"><span class="choice-code">${p.code}</span><span><strong>${p.title}</strong><small>${p.inputs.join(', ')} → ${p.outputs.join(', ')}</small></span>${iconHtml(id===state.puzzle?'check':'chevron-right')}</button>`).join('');foot=modalButton('restart','현재 문제 다시 시작')+modalButton('back','완료','primary');
    }else if(dialog==='delete-saved'){
      const d=state.library[dialogData.index];title='보관함에서 삭제';body=`<div class="save-preview">${miniCircuit(d.graph)}</div><h4>${esc(d.name)}</h4><p>작업대에 놓인 회로는 그대로 남아요.</p>`;foot=modalButton('back','취소')+modalButton('confirm-delete','삭제','danger');
    }else if(dialog==='replace'){
      title=dialogData.kind==='restart'?'다시 시작':'작업대 바꾸기';body='<p>현재 배치가 사라집니다. 계속할까요?</p>';foot=modalButton('back','취소')+modalButton('confirm-replace','계속','primary');
    }else if(dialog==='discard-editor'){
      title='편집 중인 회로';body='<p>저장하지 않은 내부 변경이 있어요.</p>';foot=modalButton('back','계속 편집')+modalButton('discard-editor','버리고 돌아가기');
    }else if(dialog==='update'){
      const n=node(dialogData.id),d=definitionById(n.definitionId),before=costFor(n.circuit),after=costFor(d.graph),delta=Object.keys(kinds).filter(k=>before[k]!==after[k]).map(k=>kinds[k].name+' '+(after[k]>before[k]?'−':'+')+Math.abs(after[k]-before[k])).join(' · ');
      title='새 수정본 적용';body=`<h4>${esc(d.name)}</h4><div class="revision-compare"><div><small>현재</small>${miniCircuit(n.circuit)}</div><span>→</span><div><small>수정본</small>${miniCircuit(d.graph)}</div></div><p>${delta||'사용하는 조각 수가 같아요'}</p><p>선택한 회로 하나에 적용합니다.</p><p class="error" data-ui="update-error" role="alert"></p>`;foot=modalButton('back','취소')+modalButton('confirm-update','적용','primary');
    }
    host.innerHTML=`<section class="panel compact" role="dialog" aria-modal="true" aria-labelledby="studio-dialog-title"><div class="panel-head">${iconHtml(dialog==='update'?'refresh-cw':'component')}<h3 id="studio-dialog-title">${title}</h3><button class="icon" data-action="back" aria-label="닫기">${iconHtml('x')}</button></div><div class="panel-body">${body}</div><div class="panel-foot"><div class="actions">${foot}</div></div></section>`;
    icons();queueMicrotask(()=>host.querySelector('.panel-foot button')?.focus());
  }







  root.addEventListener('input',e=>{
    if(e.target.matches('[data-studio-name]'))studioDraft.name=e.target.value;
    else if(e.target.dataset.inlinePin)studioDraft.graph.nodes.find(n=>n.id===e.target.dataset.inlinePin).name=e.target.value;
    else if(e.target.matches('[data-library-search]')&&!e.isComposing){dockFlight?.cancel();searchQuery=e.target.value;renderDock();}
  });
  root.addEventListener('compositionend',e=>{if(e.target.matches('[data-library-search]')){searchQuery=e.target.value;renderDock();}});
  root.addEventListener('change',e=>{
    if(e.target.matches('[data-fold-after]'))studioDraft.foldAfter=e.target.checked;
  });
  root.addEventListener('click',e=>{
    if(studioSaving)return;
    const el=e.target.closest('[data-studio-action],[data-studio-scope],[data-studio-view],[data-edit-port],[data-pin-shape],[data-pin-color],[data-update-node]');if(!el||el.disabled)return;
    if(el.dataset.studioAction){switch(el.dataset.studioAction){case 'close':closeStudio();break;case 'keep':studioDiscard=false;renderStudioFooter();break;case 'discard':closeStudio(true);break;case 'save':saveName();break;}return;}
    if(el.dataset.studioScope){const name=studioDraft.name;openStudio(null,el.dataset.studioScope);studioDraft.name=name;renderStudio();return;}
    if(el.dataset.studioView){closePortEditor();studioView=el.dataset.studioView;ui('overlay').querySelectorAll('[data-studio-view]').forEach(b=>b.setAttribute('aria-pressed',b.dataset.studioView===studioView));renderStudioPreview();return;}
    if(el.dataset.editPort){openPortEditor(el.dataset.editPort);return;}
    if(el.dataset.pinColor){changePortPresentation('color',el.dataset.pinColor);return;}
    if(el.dataset.pinShape){changePortPresentation('shape',el.dataset.pinShape);return;}
    if(el.dataset.updateNode){openDialog('update',{id:el.dataset.updateNode});return;}
  });
  root.addEventListener('pointerdown',e=>{if(activePort&&!e.target.closest('.port-editor,[data-edit-port]'))closePortEditor();if(!ui('context').hidden&&!e.target.closest('.paper-context')){ui('context').hidden=true;consumeContextClick=true;e.preventDefault();e.stopImmediatePropagation();}},true);
  root.addEventListener('click',e=>{if(consumeContextClick){consumeContextClick=false;e.preventDefault();e.stopImmediatePropagation();}},true);
  document.addEventListener('keydown',e=>{const menu=ui('context');if(menu.hidden||e.isComposing)return;const buttons=[...menu.querySelectorAll('button')],index=buttons.indexOf(document.activeElement);if(['ArrowDown','ArrowUp'].includes(e.key)){e.preventDefault();e.stopImmediatePropagation();buttons[(index+(e.key==='ArrowDown'?1:-1)+buttons.length)%buttons.length].focus();}else if(e.key==='Escape'){e.preventDefault();e.stopImmediatePropagation();menu.hidden=true;root.querySelector(`[data-${contextTarget.type}="${contextTarget.id}"]`)?.focus();}else if(e.key==='Tab')menu.hidden=true;},true);
  root.addEventListener('contextmenu',e=>{
    if(e.defaultPrevented||dialog||draft)return;const target=e.target.closest('[data-node],[data-wire]');if(!target)return;e.preventDefault();const id=target.dataset.node||target.dataset.wire;selected={type:target.dataset.node?'node':'wire',id};contextTarget={...selected};if(!target.dataset.node||!multi.has(id))multi=new Set(target.dataset.node&&isPart(node(id))?[id]:[]);render();
    const menu=ui('context'),r=surface.getBoundingClientRect();menu.hidden=false;menu.style.left=Math.min(width-208,Math.max(8,e.clientX-r.left))+'px';menu.style.top=Math.min(height-110,Math.max(8,e.clientY-r.top))+'px';menu.innerHTML=(multi.size?'<button data-action="capture-circuit">회로로 만들기</button><hr>':'')+'<button class="danger" data-action="remove">삭제 <span style="float:right;color:#777a74">⌫</span></button>';menu.querySelector('button').focus();
  });
  root.addEventListener('click',e=>{if(e.target.closest('.paper-context'))ui('context').hidden=true;});
