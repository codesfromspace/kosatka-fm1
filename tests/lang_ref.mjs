// Writes random grids, runs the browser prototype's interpreter on them and the C one, and compares every frame.
import fs from 'fs';import{execFileSync}from'child_process';
const [,,engine,bin,N='3000']=process.argv;
const src=fs.readFileSync(engine,'utf8')+fs.readFileSync(engine.replace('engine.js','patches.js'),'utf8');
const[makeOrca,PATCHES]=new Function(src+';return[makeOrca,PATCHES]')();
let s=7;const r=n=>(s=(Math.imul(s,1103515245)+12345)>>>0,(s>>>16)%n);
const A='ABCDFGHIJKLMOPQRTUVXYZ',ALL='abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789*#:%!?=$',D='0123456789abcgz';
const grids=PATCHES.map(p=>p[2].replace(/^\n/,''));
for(let i=0;i<+N;i++){const dens=[8,20,45,70][r(4)];grids.push(Array.from({length:20},()=>Array.from({length:30},()=>r(100)<dens?(r(3)?(r(2)?A[r(A.length)]:D[r(D.length)]):ALL[r(ALL.length)]):'.').join('')).join('\n'))}
const out=[];
for(const g of grids){const o=makeOrca(30,20);o.load(g);let q=12345;o.rnd=()=>{q=(Math.imul(q,1664525)+1013904223)>>>0;return(q>>>16)/65536};
 for(let f=0;f<48;f++){const ev=o.step().slice(0,64);let h=2166136261;for(const c of o.g)h=Math.imul(h^c.charCodeAt(0),16777619)>>>0;
  out.push([h.toString(16).padStart(8,'0'),...ev.map(e=>e.cmd?`5,${e.at>>8},${e.at&255},${e.n},0`:e.cc?`2,${e.ch},${e.k},${e.v},0`:e.pb?`3,${e.ch},${e.lsb},${e.msb},0`:`${[0,1,4][e.mono|0]},${e.ch},${e.n},${e.v},${e.l}`)].join(' '))}}
const c=execFileSync(bin,{input:grids.map(g=>g.split('\n').concat(Array(20).fill('')).slice(0,20).join('\n')+'\n~\n').join(''),maxBuffer:1<<30}).toString().trim().split('\n');
let bad=0;for(let i=0;i<out.length;i++)if(out[i]!==c[i]){if(bad++<3)console.log('grid',Math.floor(i/48),'frame',i%48,'\n js',out[i].slice(0,200),'\n c ',c[i]?.slice(0,200))}
console.log(`${grids.length} grids x 48 frames, ${bad} different`);process.exit(bad?1:0);
