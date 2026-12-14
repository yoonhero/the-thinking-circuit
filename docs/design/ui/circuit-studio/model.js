// Pure graph operations used by the design prototype; no UI or storage calls.
const StudioCore = (() => {
  const copy = value => JSON.parse(JSON.stringify(value));
  const inputNodes = g => g.nodes.filter(n => n.kind === 'input');
  const outputNodes = g => g.nodes.filter(n => n.kind === 'output');
  const arity = n => n.kind === 'circuit' ? inputNodes(n.circuit).length : n.kind === 'input' ? 0 : ['sub','add'].includes(n.kind) ? 2 : 1;
  const outCount = n => n.kind === 'circuit' ? outputNodes(n.circuit).length : n.kind === 'output' ? 0 : 1;
  const parts = g => {
    const result = {sub:0,add:0,relu:0,mulc:0,addc:0};
    for (const n of g.nodes) {
      if (n.kind === 'circuit') { const nested=parts(n.circuit); for(const k in result)result[k]+=nested[k]; }
      else if (Object.hasOwn(result,n.kind)) result[n.kind]++;
    }
    return result;
  };
  function semantic(g) {
    const byId=new Map(g.nodes.map(n=>[n.id,n]));
    const portId=(n,side,index)=>n.kind==='circuit'?(side==='in'?inputNodes(n.circuit):outputNodes(n.circuit))[index]?.id:index;
    return JSON.stringify({
      nodes:g.nodes.map(n=>({id:n.id,kind:n.kind,...(n.value!==undefined?{value:n.value}:{}),...(n.kind==='circuit'?{circuit:semantic(n.circuit)}:{})})).sort((a,b)=>a.id.localeCompare(b.id)),
      edges:g.edges.map(e=>({from:e.from,output:portId(byId.get(e.from),'out',e.output||0),to:e.to,input:portId(byId.get(e.to),'in',e.input)})).sort((a,b)=>JSON.stringify(a).localeCompare(JSON.stringify(b)))
    });
  }
  function wireCost(g) {
    const byId=new Map(g.nodes.map(n=>[n.id,n]));
    const inputCost=(n,i)=>n.kind!=='circuit'?1:n.circuit.edges.filter(e=>e.from===inputNodes(n.circuit)[i].id).reduce((sum,e)=>sum+inputCost(n.circuit.nodes.find(v=>v.id===e.to),e.input),0);
    const internal=n=>n.kind!=='circuit'?0:n.circuit.nodes.reduce((sum,child)=>sum+internal(child),0)+n.circuit.edges.filter(e=>n.circuit.nodes.find(v=>v.id===e.from).kind!=='input'&&n.circuit.nodes.find(v=>v.id===e.to).kind!=='output').reduce((sum,e)=>sum+inputCost(n.circuit.nodes.find(v=>v.id===e.to),e.input),0);
    return g.nodes.reduce((sum,n)=>sum+internal(n),0)+g.edges.reduce((sum,e)=>sum+inputCost(byId.get(e.to),e.input),0);
  }
  function valid(g,{allowOpen=false}={}) {
    const ids=new Set(g.nodes.map(n=>n.id)),byId=new Map(g.nodes.map(n=>[n.id,n])),occupied=new Set();
    if(ids.size!==g.nodes.length)return '조각 ID가 겹쳐요';
    for(const e of g.edges){
      const a=byId.get(e.from),b=byId.get(e.to),key=e.to+':'+e.input;
      if(!a||!b||e.from===e.to)return '연결을 확인해 주세요';
      if(!Number.isInteger(e.input)||e.input<0||e.input>=arity(b)||!Number.isInteger(e.output??0)||(e.output??0)<0||(e.output??0)>=outCount(a))return '단자를 확인해 주세요';
      if(occupied.has(key))return '한 입력에 선이 겹쳐요';occupied.add(key);
    }
    const visiting=new Set(),done=new Set();
    function visit(id){if(visiting.has(id))return false;if(done.has(id))return true;visiting.add(id);for(const e of g.edges.filter(e=>e.from===id))if(!visit(e.to))return false;visiting.delete(id);done.add(id);return true;}
    if(g.nodes.some(n=>!visit(n.id)))return '되돌아오는 연결이에요';
    for(const n of g.nodes){for(let i=0;i<arity(n);i++)if(!allowOpen&&!occupied.has(n.id+':'+i))return '아직 연결하지 않은 입력이 있어요';if(n.kind==='circuit'){const error=valid(n.circuit);if(error)return error;}}
    if(!outputNodes(g).length)return '출력 단자를 하나 이상 남겨 주세요';
    return null;
  }
  function extract(graph,selectedIds) {
    const selected=new Set(selectedIds),ops=graph.nodes.filter(n=>selected.has(n.id)&&!['input','output'].includes(n.kind));
    if(!ops.length)throw Error('보관할 조각을 선택하세요');
    const ids=new Set(ops.map(n=>n.id)),byId=new Map(graph.nodes.map(n=>[n.id,n]));
    const nodes=copy(ops),edges=copy(graph.edges.filter(e=>ids.has(e.from)&&ids.has(e.to))),incoming=new Map(),outgoing=new Map();
    const minX=Math.min(...ops.map(n=>n.x)),maxX=Math.max(...ops.map(n=>n.x)),minY=Math.min(...ops.map(n=>n.y));
    let seq=1;
    const next=()=>{let id;do{id='capture-'+seq++;}while(byId.has(id)||nodes.some(n=>n.id===id));return id;};
    for(const n of ops)for(let i=0;i<arity(n);i++){
      const edge=graph.edges.find(e=>e.to===n.id&&e.input===i);
      if(edge&&ids.has(edge.from))continue;
      // One external source feeding several selected sockets is one public input.
      const key=edge?edge.from+':'+(edge.output||0):'empty:'+n.id+':'+i;
      let port=incoming.get(key);
      if(!port){port={id:next(),kind:'input',shape:'square',name:edge?(byId.get(edge.from)?.name||'입력 '+(incoming.size+1)):'입력 '+(incoming.size+1),color:'#537c82',binding:key,x:minX-180,y:minY+incoming.size*70};incoming.set(key,port);nodes.push(port);}
      edges.push({id:next(),from:port.id,to:n.id,input:i});
    }
    for(const n of ops)for(let i=0;i<outCount(n);i++){
      const all=graph.edges.filter(e=>e.from===n.id&&(e.output||0)===i),external=all.filter(e=>!ids.has(e.to));
      if(!external.length&&all.length)continue;
      const key=n.id+':'+i;
      if(outgoing.has(key))continue;
      const sink=external.map(e=>byId.get(e.to)).find(n=>n.kind==='output');
      const port={id:next(),kind:'output',shape:'circle',name:sink?.name||'출력 '+(outgoing.size+1),color:'#a17d43',binding:key,x:maxX+180,y:minY+outgoing.size*70};
      outgoing.set(key,port);nodes.push(port);edges.push({id:next(),from:n.id,to:port.id,input:0,...(i?{output:i}:{})});
    }
    const nextId=Math.max(seq,...nodes.concat(edges).map(n=>Number(/^[ne](\d+)$/.exec(n.id)?.[1]||0)+1));
    const g={nodes,edges,nextId};const error=valid(g);if(error)throw Error(error);return g;
  }
  function rebind(graph,nodeId,definition) {
    const result=copy(graph),n=result.nodes.find(n=>n.id===nodeId);
    if(!n||n.kind!=='circuit')throw Error('이 회로 조각을 찾지 못했어요');
    const oldIn=inputNodes(n.circuit),oldOut=outputNodes(n.circuit),newIn=inputNodes(definition.graph),newOut=outputNodes(definition.graph);
    for(const e of result.edges){
      if(e.to===nodeId){const id=oldIn[e.input]?.id,index=newIn.findIndex(p=>p.id===id);if(index<0)throw Error('연결된 입력이 삭제됐어요. 먼저 연결을 정리하세요');e.input=index;}
      if(e.from===nodeId){const id=oldOut[e.output||0]?.id,index=newOut.findIndex(p=>p.id===id);if(index<0)throw Error('연결된 출력이 삭제됐어요. 먼저 연결을 정리하세요');e.output=index;}
    }
    Object.assign(n,{name:definition.name,circuit:copy(definition.graph),definitionId:definition.id,revision:definition.revision});return result;
  }
  function fold(graph,selectedIds,definition) {
    const ids=new Set(selectedIds),ops=graph.nodes.filter(n=>ids.has(n.id)&&!['input','output'].includes(n.kind));
    if(!ops.length)throw Error('접을 조각을 선택하세요');
    const result=copy(graph),id='n'+result.nextId++,ins=inputNodes(definition.graph),outs=outputNodes(definition.graph),usedInputs=new Set();
    const n={id,kind:'circuit',name:definition.name,definitionId:definition.id,revision:definition.revision,circuit:copy(definition.graph),x:ops.reduce((s,n)=>s+n.x,0)/ops.length,y:ops.reduce((s,n)=>s+n.y,0)/ops.length};
    result.nodes=result.nodes.filter(n=>!ids.has(n.id));result.nodes.push(n);result.edges=[];
    for(const e of graph.edges){
      const from=ids.has(e.from),to=ids.has(e.to);if(from&&to)continue;
      if(to){const index=ins.findIndex(p=>p.binding===e.from+':'+(e.output||0));if(index<0)throw Error('경계 입력을 찾지 못했어요');if(usedInputs.has(index))continue;usedInputs.add(index);result.edges.push({...copy(e),to:id,input:index});}
      else if(from){const index=outs.findIndex(p=>p.binding===e.from+':'+(e.output||0));if(index<0)throw Error('경계 출력을 찾지 못했어요');result.edges.push({...copy(e),from:id,output:index});}
      else result.edges.push(copy(e));
    }
    const error=valid(result,{allowOpen:true});if(error)throw Error(error);return result;
  }
  return {copy,parts,wireCost,semantic,valid,extract,rebind,fold,inputNodes,outputNodes};
})();
