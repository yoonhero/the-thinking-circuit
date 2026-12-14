import { writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

// Design evidence only: these examples do not change the game evaluator.
const check = (value, message) => { if (!value) throw new Error(message); };
const samples = [-3, -1, 0, 0.5, 2, 3];
const affine = samples.map(x => ({ x, top: 2 * (x + 1), bottom: 2 * x + 2 }));
check(affine.every(row => row.top === row.bottom), 'Affine example differs');
const noncommutative = { x: 3, doubleAfterShift: 2 * (3 + 1), shiftAfterDouble: 2 * 3 + 1 };
const symmetry = samples.map(x => ({ x, square: x*x, reflectedSquare: (-x)*(-x), relu: Math.max(0,x), reflectedRelu: Math.max(0,-x) }));

// Permutations act on four square vertices: TL, TR, BR, BL.
// compose(g,f) means g after f. r is clockwise, s is a left/right reflection.
const compose = (g, f) => f.map(i => g[i]);
const identity = [0, 1, 2, 3], r = [1, 2, 3, 0], s = [1, 0, 3, 2];
const same = (a, b) => a.every((x, i) => x === b[i]);
const rotations = [identity];
for (let k=1; k<4; k++) rotations.push(compose(r, rotations[k-1]));
const names = ['e','r','r²','r³','s','sr','sr²','sr³'];
const elements = [...rotations, ...rotations.map(p => compose(s,p))];
const index = p => elements.findIndex(q => same(p,q));
const table = elements.map(g => elements.map(f => index(compose(g,f))));
check(new Set(elements.map(p => p.join(','))).size === 8, 'D4 elements are not unique');
check(table.flat().every(i => i >= 0), 'D4 closure failed');
check(same(compose(r,rotations[3]),identity), 'r^4 is not e');
check(same(compose(s,s),identity), 's^2 is not e');
check(same(compose(s,compose(r,s)),rotations[3]), 'srs is not inverse r');
check(!same(compose(r,s),compose(s,r)), 'r and s should not commute');
const group = {
  convention: 'table[row g][column f] = g after f; diagram edges are left multiplication',
  names, elements, table: table.map(row => row.map(i => names[i])),
  edges: elements.flatMap((p,i) => [{from:names[i],to:names[index(compose(r,p))],generator:'r'}, {from:names[i],to:names[index(compose(s,p))],generator:'s'}])
};
const sourceVertices=['a','b','d','c'];
const transformTile=permutation=>{
  const result=[];
  permutation.forEach((destination,source)=>{result[destination]=sourceVertices[source];});
  return [[result[0],result[1]],[result[3],result[2]]];
};
group.actionExample={input:[['a','b'],['c','d']],rotationAfterReflection:transformTile(compose(r,s)),reflectionAfterRotation:transformTile(compose(s,r))};
check(JSON.stringify(group.actionExample.rotationAfterReflection)==='[["d","b"],["c","a"]]', 'R after S tile differs');
check(JSON.stringify(group.actionExample.reflectionAfterRotation)==='[["a","c"],["b","d"]]', 'S after R tile differs');

const rules = {
  right: { '0':['0',1,'right'], '1':['1',1,'right'], '_':['_',-1,'carry'] },
  carry: { '1':['0',-1,'carry'], '0':['1',-1,'done'], '_':['1',-1,'done'] },
  done: {}
};
const tape = new Map([...'1011'].map((symbol,i) => [i,symbol]));
let state = 'right', head = 0;
const snapshots=[];
for (let step=0; step<=20; step++) {
  const read=tape.get(head) ?? '_';
  const transition=rules[state][read];
  snapshots.push({step,state,head,read,tape:[0,1,2,3].map(i=>tape.get(i)??'_').join(''),next:transition ?? null});
  if (!transition) break;
  const [write,move,next]=transition;
  tape.set(head,write); head+=move; state=next;
}
check(snapshots.length===9 && snapshots[8].tape==='1100' && snapshots[8].state==='done', 'TM final state differs');
check(snapshots[6].tape==='1010' && snapshots[6].head===2 && snapshots[6].state==='carry', 'TM illustrated state differs');
const floatingPointCounterexample = {left:(1e16 + -1e16)+1, right:1e16+(-1e16+1)};
const result = {affine,noncommutative,symmetry,group,turing:{rules,snapshots},floatingPointCounterexample};
const destination = fileURLToPath(new URL('./verified-examples.json',import.meta.url));
writeFileSync(destination, JSON.stringify(result,null,2)+'\n');
console.log('Verified: affine samples, D4 closure and relations, binary increment trace; recorded floating-point associativity counterexample.');
