// Interpret jazyka ORCA (operátory podle dokumentace Hundred Rabbits, vlastní kód).
const KEYS='0123456789abcdefghijklmnopqrstuvwxyz';
function makeOrca(W,H){
  const o={W,H,f:0,g:[],lock:[],ports:{},ev:[],vars:{},rnd:Math.random};
  const ins=(x,y)=>x>=0&&y>=0&&x<W&&y<H;
  const at=(x,y)=>ins(x,y)?o.g[y*W+x]:'.';
  const put=(x,y,c)=>{if(ins(x,y))o.g[y*W+x]=c};
  const lock=(x,y)=>{if(ins(x,y))o.lock[y*W+x]=1};
  const val=c=>{const v=KEYS.indexOf(c.toLowerCase());return v<0?0:v};
  const key=(v,up)=>{const c=KEYS[((v%36)+36)%36];return up?c.toUpperCase():c};
  const near=(x,y)=>at(x+1,y)==='*'||at(x-1,y)==='*'||at(x,y+1)==='*'||at(x,y-1)==='*';
  o.at=at;o.put=put;o.val=val;
  o.load=t=>{const r=String(t).replace(/\r/g,'').split('\n');o.g=[];for(let y=0;y<H;y++)for(let x=0;x<W;x++){const c=(r[y]||'')[x]||'.';o.g.push(/[0-9a-zA-Z.*#:%!?=$]/.test(c)?c:'.')}o.lock=new Array(W*H).fill(0);o.ports={};o.vars={}};
  o.text=()=>{const r=[];for(let y=0;y<H;y++)r.push(o.g.slice(y*W,y*W+W).join(''));return r.join('\n')};
  // pomocník: jeden běžící operátor
  function cell(x,y,c){
    const p=(dx,dy,name,out)=>{lock(x+dx,y+dy);if(ins(x+dx,y+dy))o.ports[(y+dy)*W+x+dx]=[c,name,out?1:0]};
    const raw=(dx,dy,name,def)=>{const g=at(x+dx,y+dy);if(name)p(dx,dy,name);return(g==='.'||g==='*')&&def?def:g};
    const num=(dx,dy,name,def,lo=0,hi=36)=>Math.max(lo,Math.min(hi,val(raw(dx,dy,name,def))));
    const upper=()=>{const r=at(x+1,y);return r.toLowerCase()!==r&&r.toUpperCase()===r};
    const out=(g,dx=0,dy=1,name='výstup')=>{p(dx,dy,name,1);put(x+dx,y+dy,g)};
    const bang=b=>out(b?'*':'.');
    const boom=()=>{put(x,y,'*');lock(x,y)};
    const move=(dx,dy)=>{const X=x+dx,Y=y+dy;if(!ins(X,Y))return boom();const t=at(X,Y);if(t!=='.'&&t!=='*')return boom();put(x,y,'.');put(X,Y,c);lock(X,Y)};
    return{x,y,c,p,raw,num,upper,out,bang,boom,move};
  }
  const OPS={
    a:t=>{const a=t.num(-1,0,'a'),b=t.num(1,0,'b');t.out(key(a+b,t.upper()))},
    b:t=>{const a=t.num(-1,0,'a'),b=t.num(1,0,'b');t.out(key(Math.abs(b-a),t.upper()))},
    c:t=>{const r=t.num(-1,0,'tempo','',1),m=t.num(1,0,'modulo','8',1);t.out(key(Math.floor(o.f/r)%m,t.upper()))},
    d:t=>{const r=t.num(-1,0,'tempo','',1),m=t.num(1,0,'modulo','8',1);t.bang(o.f%(m*r)===0)},
    e:t=>t.move(1,0),n:t=>t.move(0,-1),s:t=>t.move(0,1),w:t=>t.move(-1,0),
    f:t=>{const a=t.raw(-1,0,'a'),b=t.raw(1,0,'b');t.bang(a===b)},
    g:t=>{const X=t.num(-3,0,'x'),Y=t.num(-2,0,'y')+1,n=t.num(-1,0,'délka','',1);for(let i=0;i<n;i++)t.out(t.raw(i+1,0,'vstup'),X+i,Y)},
    h:t=>t.p(0,1,'drží',1),
    i:t=>{const s=t.num(-1,0,'krok','1'),m=t.num(1,0,'modulo'),v=val(at(t.x,t.y+1));t.out(key((v+s)%(m>0?m:36),t.upper()))},
    j:t=>{const v=t.raw(0,-1,'vstup');if(v===t.c)return;let i=1;while(t.y+i<H&&at(t.x,t.y+i)===t.c)i++;t.out(v,0,i)},
    k:t=>{const n=t.num(-1,0,'délka','',1);for(let i=1;i<=n;i++){const k=t.raw(i,0,'název');if(k!=='.')t.out(o.vars[k]||'.',i,1)}},
    l:t=>{const a=t.raw(-1,0,'a'),b=t.raw(1,0,'b');t.out(a!=='.'&&b!=='.'?key(Math.min(val(a),val(b)),t.upper()):'.')},
    m:t=>{const a=t.num(-1,0,'a'),b=t.num(1,0,'b');t.out(key(a*b,t.upper()))},
    o:t=>{const X=t.num(-2,0,'x'),Y=t.num(-1,0,'y');t.out(t.raw(X+1,Y,'čte'))},
    p:t=>{const k=t.num(-2,0,'pozice'),n=t.num(-1,0,'délka','',1),v=t.raw(1,0,'hodnota');for(let i=0;i<n;i++)t.p(i,1,'pole',1);t.out(v,k%n,1)},
    q:t=>{const X=t.num(-3,0,'x'),Y=t.num(-2,0,'y'),n=t.num(-1,0,'délka','',1);for(let i=0;i<n;i++)t.out(t.raw(X+i+1,Y,'čte'),i-n+1,1)},
    r:t=>{const a=t.num(-1,0,'od'),b=t.num(1,0,'do')||36,lo=Math.min(a,b),hi=Math.max(a,b);t.out(key(lo===hi?lo:lo+Math.floor(o.rnd()*(hi-lo)),t.upper()))},
    t:t=>{const k=t.num(-2,0,'pozice'),n=t.num(-1,0,'délka','',1);for(let i=0;i<n;i++)t.p(i+1,0,'pole');t.out(t.raw(k%n+1,0,'čte teď'))},
    u:t=>{const s=t.num(-1,0,'úderů','1'),m=t.num(1,0,'z kroků','8',1);t.bang((s*(o.f+m-1))%m+s>=m)},
    v:t=>{const w=t.raw(-1,0,'název'),r=t.raw(1,0,'hodnota');if(w!=='.')o.vars[w]=r;else if(r!=='.')t.out(o.vars[r]||'.')},
    x:t=>{const X=t.num(-2,0,'x'),Y=t.num(-1,0,'y');t.out(t.raw(1,0,'hodnota'),X,Y+1)},
    y:t=>{const v=t.raw(-1,0,'vstup');if(v===t.c)return;let i=1;while(t.x+i<W&&at(t.x+i,t.y)===t.c)i++;t.out(v,i,0)},
    z:t=>{const r=t.num(-1,0,'krok','1'),g=t.num(1,0,'cíl'),v=val(at(t.x,t.y+1)),d=v<=g-r?r:v>=g+r?-r:g-v;t.out(key(v+d,t.upper()))},
    '*':t=>put(t.x,t.y,'.'),
    '#':t=>{for(let i=t.x;i<W;i++){lock(i,t.y);if(i>t.x&&at(i,t.y)==='#')break}},
    ':':t=>note(t,0),'%':t=>note(t,1),'=':t=>note(t,2),
    '$':t=>{let n=0;while(t.x+n+1<W&&at(t.x+n+1,t.y)!=='.')t.p(++n,0,'příkaz');if(n&&near(t.x,t.y))o.ev.push({cmd:1,at:t.y*W+t.x+1,n})},
    '!':t=>{const ch=t.raw(1,0,'kanál'),k=t.raw(2,0,'knob'),v=t.num(3,0,'hodnota');if(near(t.x,t.y)&&ch!=='.'&&k!=='.')o.ev.push({cc:1,ch:Math.min(15,val(ch)),k:val(k),v:Math.ceil(127*v/35)})},
    '?':t=>{const ch=t.raw(1,0,'kanál'),a=t.num(2,0,'jemně'),b=t.num(3,0,'hrubě');if(near(t.x,t.y)&&ch!=='.')o.ev.push({pb:1,ch:Math.min(15,val(ch)),lsb:Math.ceil(127*a/35),msb:Math.ceil(127*b/35)})}
  };
  const SEMI={C:0,c:1,D:2,d:3,E:4,F:5,f:6,G:7,g:8,A:9,a:10,B:11};
  const TR=(()=>{const m={...SEMI,e:5,b:12};'HIJKLMN OPQRSTU VWXYZ'.replace(/ /g,'').split('').forEach((L,i)=>{const n='ABCDEFG'[i%7],k=Math.floor(i/7),b=SEMI[n]+12*(k+(n<'C'?0:1));m[L]=b;m[L.toLowerCase()]=b+1});return m})();
  function note(t,mono){
    const ch=t.raw(1,0,'kanál'),oc=t.raw(2,0,'oktáva'),n=t.raw(3,0,'nota'),v=t.num(4,0,'síla','f',0,16),l=t.num(5,0,'délka','1',0,32);
    if(!near(t.x,t.y)||ch==='.'||oc==='.'||!(n in TR))return;
    o.ev.push({n:Math.max(0,Math.min(127,Math.min(8,val(oc))*12+24+TR[n])),ch:Math.min(15,val(ch)),v:Math.round(v/16*127),l,mono,x:t.x,y:t.y});
  }
  o.step=()=>{
    o.lock.fill(0);o.ports={};o.ev=[];o.vars={};
    const run=[];
    for(let y=0;y<H;y++)for(let x=0;x<W;x++){const c=at(x,y);if(c!=='.'&&OPS[c.toLowerCase()])run.push([x,y,c])}
    for(const[x,y,c]of run){
      if(o.lock[y*W+x])continue;
      const low=c!==c.toUpperCase();
      if(low&&!near(x,y))continue;
      OPS[c.toLowerCase()](cell(x,y,c));
    }
    o.f++;return o.ev;
  };
  o.load('');return o;
}
