import {readFileSync,writeFileSync} from 'node:fs';
const data=JSON.parse(readFileSync(new URL('./verified-examples.json',import.meta.url),'utf8'));
const esc=s=>String(s).replaceAll('&','&amp;').replaceAll('<','&lt;');
const text=(x,y,s,cls='',anchor='start')=>`<text x="${x}" y="${y}" class="${cls}" text-anchor="${anchor}">${esc(s)}</text>`;
const line=(x1,y1,x2,y2,cls='',arrow=false)=>`<path d="M${x1} ${y1}L${x2} ${y2}" class="${cls}" ${arrow?'marker-end="url(#arrow)"':''}/>`;
const rect=(x,y,w,h,cls='',r=0)=>`<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${r}" class="${cls}"/>`;
const tile=(x,y,letters,size=40)=>letters.flatMap((row,i)=>row.map((v,j)=>rect(x+j*size,y+i*size,size,size)+text(x+(j+.5)*size,y+(i+.66)*size,v,'mono','middle'))).join('');
let svg=`<svg xmlns="http://www.w3.org/2000/svg" width="1440" height="1040" viewBox="0 0 1440 1040"><defs><marker id="arrow" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse"><path d="M0 0L10 5L0 10Z" fill="#385a91" stroke="none"/></marker></defs><style>svg{background:#f7f7f3}text{fill:#151619;stroke:none;font:21px 'Apple SD Gothic Neo','Noto Sans CJK KR',sans-serif}path,rect,circle{fill:none;stroke:#151619;stroke-width:2}.title{font-size:35px;font-weight:700}.head{font-size:25px;font-weight:650}.mono{font-family:Menlo,'DejaVu Sans Mono',monospace}.small{font-size:15px}.blue{stroke:#385a91;fill:none}.blueText{fill:#385a91}.muted{stroke:#c8ccc5}.active{fill:#f3ded1;stroke:#a9442d}.node{fill:#f7f7f3}.gate{fill:#151619}.light{fill:#f7f7f3}</style>`;
svg+=rect(0,0,1440,1040,'node')+text(40,57,'수학 기준도 · 이미지 시안의 연결과 값 대조','title')+text(40,88,'설계 예시의 목표 값 · 자동 계산한 데이터로 생성 · 게임 실행 화면 아님','small')+line(40,108,1400,108,'muted')+line(720,130,720,1005,'muted')+line(40,505,1400,505,'muted');
svg+=text(45,151,'01 · 같은 경계, 같은 함수','head');
svg+=text(72,302,'x = 3','mono');
svg+=line(152,295,185,295)+line(185,295,215,235)+line(185,295,215,365)+`<circle cx="185" cy="295" r="5" style="fill:#151619"/>`;
const affineRows=[{y:235,ops:['+1','×2'],mid:4},{y:365,ops:['×2','+2'],mid:6}];
for(const row of affineRows){
  svg+=line(215,row.y,250,row.y)+rect(250,row.y-28,85,56,'gate',6)+text(292,row.y+8,row.ops[0],'mono light','middle');
  svg+=line(335,row.y,430,row.y)+text(382,row.y-14,row.mid,'mono blueText','middle')+rect(430,row.y-28,85,56,'gate',6)+text(472,row.y+8,row.ops[1],'mono light','middle');
  svg+=line(515,row.y,595,row.y)+text(610,row.y+8,'8','mono');
}
svg+=text(365,448,'2(x + 1) = 2x + 2','mono blueText','middle');
svg+=text(760,151,'02 · 상태와 테이프를 함께 읽기','head');
const states=data.turing.snapshots.slice(5,9);
for(const [i,snapshot] of states.entries()){
 const y=200+i*67;
 svg+=text(770,y+26,`t=${snapshot.step}`,'mono');
 for(let j=0;j<4;j++)svg+=rect(850+j*57,y,57,42,snapshot.head===j?'active':'')+text(878+j*57,y+28,snapshot.tape[j],'mono','middle');
 svg+=text(1096,y+27,snapshot.state,'mono')+text(1230,y+27,snapshot.step>6?'다음 상태':snapshot.step===6?'현재':'이전','small');
}
svg+=text(760,486,'현재: carry · 위치 2 · 다음 명령: 1을 0으로 쓰고 왼쪽으로','small');
svg+=text(45,550,'03 · 정사각형 대칭군 D₄','head');
const points=[[135,640],[560,640],[560,920],[135,920],[245,720],[450,720],[450,840],[245,840]];
for(const e of data.group.edges){
 const i=data.group.names.indexOf(e.from),j=data.group.names.indexOf(e.to);
 if(e.generator==='s'&&i>=4)continue;
 const [x1,y1]=points[i],[x2,y2]=points[j];
 const d=Math.hypot(x2-x1,y2-y1),u=(x2-x1)/d,v=(y2-y1)/d;
 svg+=line(x1+27*u,y1+27*v,x2-27*u,y2-27*v,e.generator==='r'?'blue':'',e.generator==='r');
}
for(const [i,[x,y]] of points.entries())svg+=`<circle cx="${x}" cy="${y}" r="28" class="node"/>`+text(x,y+8,data.group.names[i],'mono','middle');
svg+=text(45,590,'파랑: 왼쪽에서 r 합성 · 검정: 왼쪽에서 s 합성(양방향)','small');
svg+=text(80,990,'r⁴=e     s²=e     srs=r⁻¹','mono blueText');
svg+=text(760,550,'04 · 순서가 바꾸는 결과','head')+text(760,590,'R: 시계 방향 90° · S: 좌우 반사 · 오른쪽 사상을 먼저 적용','small');
svg+=tile(1020,623,data.group.actionExample.input)+text(1060,728,'입력','small','middle');
svg+=tile(835,790,data.group.actionExample.rotationAfterReflection)+text(875,910,'R ∘ S','mono','middle')+text(875,939,'S 다음 R','small','middle');
svg+=tile(1200,790,data.group.actionExample.reflectionAfterRotation)+text(1240,910,'S ∘ R','mono','middle')+text(1240,939,'R 다음 S','small','middle');
svg+=text(1060,842,'≠','title blueText','middle');
svg+='</svg>';
writeFileSync(new URL('./verified-diagrams.svg',import.meta.url),svg+'\n');
console.log('Rendered four mathematical reference diagrams from verified data.');
