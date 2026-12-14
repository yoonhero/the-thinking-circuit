  let activePort=null,overlayEpoch=0,pickupDock=null,dockFlight=null;
  function defaultCircuitName(){let i=1;while(state.library.some(d=>d.name==='회로 '+i))i++;return '회로 '+i;}
  function openStudio(index=null,scope='selection'){
    const saved=index===null?null:state.library[index];
    try{
      const ids=scope==='all'?opNodes().map(n=>n.id):selectedIds(),graph=saved?clone(saved.graph):state.editorSession?graphState():StudioCore.extract(state,ids.length?ids:opNodes().map(n=>n.id));
      studioDraft={id:saved?.id||state.editorSession?.definition.id||null,revision:saved?.revision||state.editorSession?.definition.revision||0,name:saved?.name||state.editorSession?.definition.name||defaultCircuitName(),graph,puzzle:saved?.puzzle||state.puzzle,scope:saved||state.editorSession?'saved':scope,sourceIds:ids,foldAfter:false};
      studioBase=JSON.stringify(studioDraft);studioDiscard=false;activePort=null;studioView='chip';openDialog('studio');
    }catch(error){notice(error.message);}
  }
  function studioDirty(){return studioDraft&&JSON.stringify(studioDraft)!==studioBase;}
  function closeStudio(force=false){if(studioSaving)return;if(!force&&studioDirty()){studioDiscard=true;renderStudioFooter();return;}closePortEditor();studioDiscard=false;closeDialog();studioDraft=null;}
  function studioPreviewMarkup(graph,name){
    if(studioView==='circuit')return `<div class="composer-circuit"><input class="circuit-title-input" data-studio-name aria-label="회로 이름" maxlength="24" value="${esc(name)}" autocomplete="off">${miniCircuit(graph)}</div>`;
    const ins=inputNodes(graph),outs=outputNodes(graph),rows=Math.max(ins.length,outs.length,2),height=Math.max(200,(rows-1)*58+90);
    const pins=(list,side)=>list.map((p,i)=>`<div class="composer-port ${side}" style="--port-color:${p.color};top:calc(50% + ${(i-(list.length-1)/2)*58}px)"><button type="button" class="direct-pin" data-edit-port="${p.id}" aria-label="${side==='in'?'입력':'출력'} ${esc(p.name)} 모양과 색" aria-expanded="${activePort===p.id}"><span class="port-symbol ${p.shape}" aria-hidden="true"></span></button><input class="port-label-input" data-inline-pin="${p.id}" aria-label="${side==='in'?'입력':'출력'} ${i+1} 라벨" maxlength="16" value="${esc(p.name)}" autocomplete="off"></div>`).join('');
    return `<div class="composer-chip" data-ui="composer-chip" style="height:${height}px"><div class="composer-body" style="height:${Math.max(116,(rows-1)*58+40)}px"><div class="chip-inner"><input data-studio-name aria-label="회로 이름" maxlength="24" value="${esc(name)}" autocomplete="off"></div></div><div class="pin-side-label in">입력</div><div class="pin-side-label out">출력</div>${pins(ins,'in')}${pins(outs,'out')}</div>`;
  }
  function renderStudioPreview(){const host=ui('studio-preview');if(host&&studioDraft)host.innerHTML=studioPreviewMarkup(studioDraft.graph,studioDraft.name);}
  function renderStudio(){
    const host=ui('overlay'),editing=!!studioDraft.id||!!state.editorSession;host.classList.add('composer-overlay');
    host.innerHTML=`<section class="composer" role="dialog" aria-modal="true" aria-label="${editing?'회로 수정':'회로 저장'}"><header class="composer-head"><h3>${editing?'회로 수정':'회로 저장'}</h3><button class="icon" data-studio-action="close" aria-label="닫기">${iconHtml('x')}</button></header><div class="composer-stage"><div class="composer-view-switch"><button data-studio-view="chip" aria-pressed="${studioView==='chip'}">조각</button><button data-studio-view="circuit" aria-pressed="${studioView==='circuit'}">회로</button></div><div class="composer-preview" data-ui="studio-preview">${studioPreviewMarkup(studioDraft.graph,studioDraft.name)}</div>${!editing?`<div class="composer-scope"><button data-studio-scope="selection" aria-pressed="${studioDraft.scope==='selection'}" ${selectedIds().length?'':'disabled'}>선택</button><button data-studio-scope="all" aria-pressed="${studioDraft.scope==='all'}">전체</button></div>`:''}</div><footer class="composer-footer" data-ui="studio-footer"></footer><p class="composer-error" data-ui="studio-error" role="alert"></p></section>`;
    renderStudioFooter();icons();queueMicrotask(()=>{const input=host.querySelector('[data-studio-name]');input?.focus();input?.select();});
  }
  function renderStudioFooter(){const host=ui('studio-footer');if(!host)return;
    if(studioDiscard){host.innerHTML=`<span>변경 내용을 버릴까요?</span><div class="composer-actions"><button data-studio-action="keep">계속 편집</button><button class="primary" data-studio-action="discard">버리기</button></div>`;return;}
    host.innerHTML=`<div class="composer-recipe"><div class="recipe-cost">${recipeMarkup(studioDraft.graph)}</div>${!studioDraft.id&&!state.editorSession?'<label class="fold-option"><input type="checkbox" data-fold-after '+(studioDraft.foldAfter?'checked':'')+'>저장 후 접기</label>':''}</div><div class="composer-actions"><button class="quiet" data-studio-action="close">취소</button><button class="primary" data-studio-action="save">${iconHtml('bookmark')}${studioSaving?'저장 중':'저장'}</button></div>`;icons();
  }
  function closePortEditor(){activePort=null;ui('overlay').querySelector('.port-editor')?.remove();ui('overlay').querySelectorAll('[data-edit-port]').forEach(b=>{b.classList.remove('active');b.setAttribute('aria-expanded','false');});}
  function openPortEditor(id){
    closePortEditor();activePort=id;const p=studioDraft.graph.nodes.find(n=>n.id===id),host=ui('overlay');
    const popup=document.createElement('section');popup.className='port-editor';popup.setAttribute('role','group');popup.setAttribute('aria-label',(p.kind==='input'?'입력':'출력')+' 단자 편집');
    popup.innerHTML=`<div class="port-shapes" role="group" aria-label="단자 모양">${[['square','사각형'],['circle','원형'],['diamond','마름모']].map(([shape,label])=>`<button data-pin-shape="${shape}" aria-label="${label}" aria-pressed="${p.shape===shape}"><span class="port-symbol ${shape}" style="--port-color:${p.color}"></span></button>`).join('')}</div><div class="port-colors" role="group" aria-label="단자 색상">${pinColors.map(([name,color])=>`<button data-pin-color="${color}" aria-label="${name}" aria-pressed="${p.color===color}"><span style="background:${color}"></span></button>`).join('')}</div>`;
    host.append(popup);const anchor=host.querySelector(`[data-edit-port="${id}"]`),a=anchor.getBoundingClientRect(),r=host.getBoundingClientRect();anchor.classList.add('active');anchor.setAttribute('aria-expanded','true');
    popup.style.left=Math.max(16,Math.min(r.width-202,a.left-r.left-80))+'px';popup.style.top=Math.min(r.height-120,a.bottom-r.top+8)+'px';icons();queueMicrotask(()=>popup.querySelector('button')?.focus());
  }
  function changePortPresentation(key,value){const id=activePort,p=studioDraft.graph.nodes.find(n=>n.id===id);if(!p)return;p[key]=value;closePortEditor();renderStudioPreview();ui('overlay').querySelector(`[data-edit-port="${id}"]`)?.focus();}
  async function saveName(){
    if(studioSaving)return;const error=studioValidation();if(error){ui('studio-error').textContent=error;return;}
    const before=clone(state),beforeHistory={history:clone(history),future:clone(future)},origin=ui('composer-chip')?.getBoundingClientRect(),draftCopy=clone(studioDraft);
    const record={id:studioDraft.id||'c'+state.nextDefinition,revision:studioDraft.revision+1,name:studioDraft.name.trim(),puzzle:studioDraft.puzzle,graph:clone(studioDraft.graph)};record.graph.nodes.filter(n=>['input','output'].includes(n.kind)).forEach(n=>n.name=n.name.trim());
    let folded=null;try{if(studioDraft.foldAfter&&!state.editorSession)folded=StudioCore.fold(graphState(),studioDraft.sourceIds,record);}catch(error){ui('studio-error').textContent='이 범위는 접을 수 없습니다. 저장 후 접기를 해제해 주세요.';return;}
    const checked=validCheck(),index=state.library.findIndex(d=>d.id===record.id);if(index<0){state.library.push(record);state.nextDefinition++;}else state.library[index]=record;
    if(state.editorSession){const back=state.editorSession.returnBoard;state.editorSession=null;Object.assign(state,back);history=editorHistory?.history||[];future=editorHistory?.future||[];}else if(folded){history.push(snapshot());future=[];Object.assign(state,folded);if(checked)state.check={...checked,signature:signature()};}
    studioSaving=true;renderStudioFooter();ui('overlay').querySelectorAll('input,button').forEach(el=>el.disabled=true);
    const ok=await persist();studioSaving=false;
    if(!ok){Object.assign(state,before);history=beforeHistory.history;future=beforeHistory.future;studioDraft=draftCopy;renderStudio();ui('studio-error').textContent='저장하지 못했습니다. 다시 시도해 주세요.';return;}
    editorHistory=null;lastSavedId=record.id;searchQuery='';libraryStamp='';multi.clear();selected=null;studioDraft=null;closeDialog();state.dockOpen=true;render();await persist();flyToLibrary(record,origin);announce('회로 저장됨');
  }
  function flyToLibrary(record,origin){
    dockFlight?.cancel();if(!origin||state.settings.reducedMotion)return;
    const target=root.querySelector(`[data-circuit="${state.library.findIndex(d=>d.id===record.id)}"]`);if(!target)return;const r=root.getBoundingClientRect(),flight=document.createElement('div');flight.className='stored-flight';flight.innerHTML=`<svg viewBox="-112 -70 224 140">${circuitGlyph(record.name,record.graph)}</svg>`;root.append(flight);const start={x:origin.left+origin.width/2-r.left,y:origin.top+origin.height/2-r.top},began=performance.now();flight.style.left=(start.x-112)+'px';flight.style.top=(start.y-70)+'px';target.classList.add('receiving');
    let frameId,stopped=false;const finish=()=>{stopped=true;cancelAnimationFrame(frameId);flight.remove();target.classList.remove('receiving');};dockFlight={cancel:finish};
    const tick=now=>{if(stopped)return;if(!target.isConnected){finish();return;}const t=Math.min(1,(now-began)/360),eased=1-Math.pow(1-t,3),dest=target.getBoundingClientRect(),x=dest.left+dest.width/2-r.left,y=dest.top+30-r.top;flight.style.transform=`translate(${(x-start.x)*eased}px,${(y-start.y)*eased-24*Math.sin(Math.PI*t)}px) scale(${1.25-.67*eased})`;flight.style.opacity=String(t<.8?1:(1-t)/.2);if(t===1)finish();else frameId=requestAnimationFrame(tick);};frameId=requestAnimationFrame(tick);
  }
  function pickupStarted(){globalThis.focus();dockFlight?.cancel();pickupDock={open:state.dockOpen,collapsed:false};}
  function shrinkPickup(){if(!pickupDock||pickupDock.collapsed)return;pickupDock.collapsed=true;state.dockOpen=false;renderDock();}
  function cancelPickup(){if(pickupDock?.open){state.dockOpen=true;renderDock();}pickupDock=null;}
  function editDefinition(index){const saved=state.library[index];studioDraft={id:saved.id,revision:saved.revision,name:saved.name,graph:clone(saved.graph),puzzle:saved.puzzle,scope:'saved',sourceIds:[],foldAfter:false};enterDefinition();}
  const inputStart=new WeakMap();
  root.addEventListener('focusin',e=>{if(e.target.matches('[data-studio-name],[data-inline-pin]'))inputStart.set(e.target,e.target.value);});
  root.addEventListener('keydown',e=>{if(e.isComposing||!e.target.matches('[data-studio-name],[data-inline-pin]'))return;if(e.key==='Escape'){const value=inputStart.get(e.target)??e.target.value;e.target.value=value;if(e.target.dataset.inlinePin)studioDraft.graph.nodes.find(n=>n.id===e.target.dataset.inlinePin).name=value;else studioDraft.name=value;e.preventDefault();e.stopPropagation();e.target.blur();}else if(e.key==='Enter'&&!e.metaKey&&!e.ctrlKey){e.preventDefault();e.stopPropagation();e.target.blur();}});
