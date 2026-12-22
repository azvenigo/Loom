// The Synapse map: a chart of space in 3D, drawn on a canvas. Embedded in the page script before Agents.h.
R"AGENTS(
// What a computer looks like in space, by its kind. A server is a world, a laptop travels.
const agentForms={server:'planet',nas:'ringed',desktop:'station',laptop:'cruiser',phone:'scout',router:'gate',gadget:'rock',node:'rock'};
const agentSizes={planet:32,ringed:27,station:33,cruiser:40,scout:22,gate:36,rock:13};
const agentPhoneKey='jot mobile',agentTurn=Math.PI*2;

// THE SCENE: every body, project and route with its place in space, and nothing about the screen.
// You are the sun, at the origin. x and z span the plane the orbits lie in, y is up.
function agentSky(model,now,{width,height=0,kinds=new Map(),order=new Map(),names=[],was=null,health=new Map(),show={}}){
  const day=86400000,phone=width<560,W=width,grow=phone?1.55:1;
  // It takes the height it is given. Without one, the height follows from the width.
  const H=height>=200?height:phone?Math.round(Math.max(W*1.5,560)):Math.round(Math.min(Math.max(W*.62,560),820));
  const bodies=new Map(),hits=[];
  const hit=(kind,item,label,cls='')=>{hits.push({kind,item,label,cls});return hits.length-1;};
  const body=(name,key=name.toLowerCase(),kind=kinds.get(key)||agentKind(name))=>{
    if(!bodies.has(key))bodies.set(key,{name,key,kind,form:agentForms[kind]||'station',agents:[],tasks:[],t:0});
    return bodies.get(key);
  };
  const mobile=body('Phone',agentPhoneKey,'phone');
  mobile.phone=true;
  for(const n of names)body(n);
  for(const f of model.fleet){
    if(f.device==='Jot mobile'||now-f.t>14*day)continue;
    const n=model.nodes.get(f.key),run=n?.active.at(-1),waits=n?.waiting||[],age=now-f.t;
    const s=body(f.device),live=!!run||age<180000&&!['finish','fail','seen'].includes(f.kind);
    const on=model.focus.get(f.key),task=live&&on&&now-on.t<1800000?model.look(on.tag):null;
    s.t=Math.max(s.t,f.t);
    s.agents.push({key:f.key,agent:f.agent,device:f.device,mark:agentMark(f.agent),t:f.t,run,waits,task,
      color:task?.color||agentQuiet,doing:run||f,live,warm:age<1800000});
  }
  const tasks=model.tasks.slice(0,phone?9:16);
  for(const p of tasks){
    for(const who of [p.place,p.from,p.to])if(who&&!['You','Jot mobile','Unknown device'].includes(who))body(who).t||=p.t;
    for(const th of p.threads)mobile.t=Math.max(mobile.t,th.t);
  }
  // A body keeps its orbit for as long as the page is open: a newcomer takes the next one. Each is a
  // golden angle on from the last, so any number of them spreads round the sun.
  const named=b=>names.includes(b.name),fresh=b=>now-b.t<day;
  // Network gear and unnamed addresses run no agents, so they are drawn only when one was there today,
  // or when you ask for them. Your own choice always wins.
  for(const b of bodies.values()){
    b.problems=health.get(b.key)?.problems||[];
    b.drawn=b===mobile||(show[b.key]??(!['gate','rock'].includes(b.form)||b.agents.some(g=>now-g.t<day)));
  }
  const list=[mobile,...[...bodies.values()].filter(b=>b!==mobile&&b.drawn).sort((a,b)=>fresh(b)-fresh(a)||named(b)-named(a)||b.t-a.t).slice(0,phone?8:11).sort((a,b)=>named(b)-named(a))];
  for(const b of list)if(b!==mobile&&!order.has(b.key))order.set(b.key,order.size);
  for(const b of list){
    const i=order.get(b.key)||0,far=b===mobile?112:b.form==='gate'?385:b.form==='rock'?350:[270,205,335][i%3];
    const a=b===mobile?-2.05:.62+i*2.39996;
    Object.assign(b,{i,far,a,r:agentSizes[b.form]*grow,x:Math.cos(a)*far,z:Math.sin(a)*far,y:b===mobile?20:[14,-16,26,-6,34][i%5]});
    b.agents.sort((p,q)=>q.live-p.live||q.waits.length-p.waits.length||q.t-p.t);
    b.shown=b.agents.slice(0,5);
    b.live=b.agents.some(g=>g.live);b.warm=b.agents.some(g=>g.warm);b.wait=b.agents.some(g=>g.waits.length);
    b.k=hit('station',b,b.name,'body-a');
    for(const g of b.shown)g.k=hit('agent',g,agentName(g.agent)+' on '+g.device,'agent-a');
  }
  mobile.waiting=model.inbox.filter(e=>!e.fyi&&['notify','stuck'].includes(e.kind)).length;mobile.wait=!!mobile.waiting;mobile.warm=now-mobile.t<1800000;
  const sun={you:true,name:'You',key:'',x:0,y:0,z:0,r:27*grow,tasks:[],waiting:model.inbox.filter(e=>!e.fyi).length};
  sun.k=hit('you',null,sun.waiting?sun.waiting+' waiting on you':'Nothing waiting on you','body-a');
  // A conversation reaches you on your phone. Anything else waits at the centre.
  const at=new Map(list.map(b=>[b.key,b]));
  const point=(who,p)=>!who?null:who==='You'?(p.threads.length?mobile:sun):at.get(who.toLowerCase());
  // ROUTES. One curve per hop a project made or is making, over the plane and clear of the sun.
  const legs=[],lanes=new Map(),tokens=[],places=new Map(),families=new Map();
  const curve=(a,b,lane)=>{
    const dx=b.x-a.x,dz=b.z-a.z,len=Math.hypot(dx,b.y-a.y,dz)||1,mx=(a.x+b.x)/2,mz=(a.z+b.z)/2;
    let nx=-dz/len,nz=dx/len;
    if(nx*mx+nz*mz<0){nx=-nx;nz=-nz;}
    const near=Math.min(a.far||0,b.far||0)<150,side=len*(near?.12:.3-.1*Math.min(1,Math.hypot(mx,mz)/200))+lane*20,lift=len*.2+lane*13;
    const qx=mx+nx*side,qy=(a.y+b.y)/2+lift,qz=mz+nz*side,pts=[];
    for(let i=0;i<=48;i++){
      const u=i/48,v=1-u,q=(p,c,r)=>v*v*p+2*u*v*c+u*u*r,x=q(a.x,qx,b.x),y=q(a.y,qy,b.y),z=q(a.z,qz,b.z);
      if(Math.hypot(x-a.x,y-a.y,z-a.z)>a.r+7&&Math.hypot(x-b.x,y-b.y,z-b.z)>b.r+9)pts.push([x,y,z]);
    }
    return pts;
  };
  for(const p of tasks){
    if(!families.has(p.family))families.set(p.family,[]);
    families.get(p.family).push(p);
  }
  for(const [family,parts] of families){
    const trail=[...(model.visits.get(parts[0].tag)||[]),...parts.flatMap(p=>p.threads.flatMap(th=>th.trail.filter(h=>h.who!=='Todo'&&now-h.t<3*day)))]
      .sort((a,b)=>a.t-b.t).filter((h,i,all)=>!i||all[i-1].who!==h.who).slice(-5),drawn=new Set();
    const leg=(from,to,p,past=false)=>{
      const a=point(from,p),b=point(to,p);
      if(!a||!b||a===b)return null;
      const pair=[a.key,b.key].sort().join('|');
      if(past&&drawn.has(pair))return null;
      drawn.add(pair);
      const lane=lanes.get(pair)||0,pts=curve(a,b,lane);
      if(pts.length<4)return null;
      lanes.set(pair,lane+1);
      const l={family,p,a,b,past,pts,color:p.look.color};
      legs.push(l);
      return l;
    };
    for(const p of parts){
      const waits=p.stage==='yours',stuck=!!agentStuck(p),running=p.stage==='running';
      const way=waits?leg(p.from,'You',p):p.stage==='queued'?leg('You',p.to,p):p.stage==='handoff'?leg(p.from,p.place,p):
        running?leg(trail.filter(h=>h.who!==p.place).at(-1)?.who||'You',p.place,p):null;
      const home=point(p.place,p),flying=!!way&&['queued','handoff'].includes(p.stage);
      if(!home)continue;
      const token={p,family,home,waits,stuck,running,flying,way,k:hit('task',p,p.name+': '+agentStages[p.stage]+(p.title&&p.title!==p.name?', '+p.title:''),
        'task-a'+(stuck?' stuck-a':waits?' wait-a':running?' live-a':p.stage==='done'?' rest-a':''))};
      if(way)way.k=token.k;
      tokens.push(token);
      if(!flying)home.tasks.push(token);
      if(!places.has(family))places.set(family,new Set());
      places.get(family).add(p.place);
      // One that changed hands since the last drawing travels there once.
      const left=!flying&&was?.get(family)&&!was.get(family).has(p.place)&&[...was.get(family)][0],from=left&&point(left,p);
      if(from&&from!==home)token.once=curve(from,home,0);
    }
    for(let i=1;i<trail.length;i++)leg(trail[i-1].who,trail[i].who,parts[0],true);
    for(const l of legs)if(l.family===family&&l.k==null)l.k=(tokens.find(t=>t.p===l.p)||tokens.find(t=>t.family===family))?.k;
  }
  for(const b of [sun,...list])for(const run of [true,false]){
    const ring=b.tasks.filter(t=>t.running===run);
    ring.forEach((t,n)=>Object.assign(t,{n,m:ring.length,ring:b.r+(run?17:30)*grow}));
  }
  const sig=JSON.stringify([W,H,list.map(s=>[s.key,s.kind,s.wait,s.problems,s.shown.map(g=>[g.key,g.live,g.warm,g.waits.length,g.doing.summary,g.color])]),
    tokens.map(({p,stuck})=>[p.key,p.stage,p.from,p.to,p.name,p.title,p.look.color,stuck]),legs.map(l=>[l.family,l.a.key,l.b.key,l.past]),model.inbox.map(e=>[e.id,e.fyi])]);
  return {W,H,phone,grow,sun,bodies:list,all:[...bodies.values()].filter(b=>b!==mobile),legs,tokens,hits,sig,places};
}
// Where a project's marker is at a moment: circling where it is worked on, parked where it is quiet or
// waits, or on its way.
function agentTokenAt(t,ms){
  if(t.flying){
    const u=(ms/7000)%1,e=u*u*(3-2*u)*(t.way.pts.length-1),i=Math.min(Math.floor(e),t.way.pts.length-2),f=e-i;
    return t.way.pts[i].map((v,j)=>v+(t.way.pts[i+1][j]-v)*f);
  }
  const a=(t.running?ms/15000*agentTurn:.5+t.home.x/200)+(t.n||0)*agentTurn/Math.max(t.m,t.running?1:5),h=t.home;
  return [h.x+Math.cos(a)*t.ring,h.y+Math.sin(a)*t.ring*.3,h.z+Math.sin(a)*t.ring];
}

// THE CAMERA circles a point. zoom is pixels per unit at that point; ox, oy is where it lands on screen.
const agentDepth=1500;
function agentProject(c,x,y,z){
  x-=c.x;y-=c.y;z-=c.z;
  const cy=Math.cos(c.yaw),sy=Math.sin(c.yaw),cp=Math.cos(c.pitch),sp=Math.sin(c.pitch);
  const X=x*cy-z*sy,Z=x*sy+z*cy,up=y*cp-Z*sp,near=Z*cp+y*sp,s=c.zoom*agentDepth/(agentDepth-near);
  return {x:c.ox+X*s,y:c.oy-up*s,s,near};
}
// The closest view, from a given side, that holds all these bodies and the names under them.
function agentFrame(bodies,yaw,pitch,W,H,{right=0,most=9}={}){
  const mid=k=>(Math.min(...bodies.map(b=>b[k]))+Math.max(...bodies.map(b=>b[k])))/2;
  const c={yaw,pitch,x:mid('x'),y:mid('y'),z:mid('z'),zoom:1,ox:0,oy:0};
  let l=1e9,r=-1e9,t=1e9,b=-1e9;
  for(const o of bodies){
    const p=agentProject(c,o.x,o.y,o.z),e=(o.r+22)*p.s;
    l=Math.min(l,p.x-e);r=Math.max(r,p.x+e);t=Math.min(t,p.y-e);b=Math.max(b,p.y+e);
  }
  const w=W-right,side=W<560?14:44,top=18,low=W<560?62:74;
  c.zoom=Math.min((w-2*side)/(r-l),(H-top-low)/(b-t),most);
  c.ox=w/2-c.zoom*(l+r)/2;c.oy=top+(H-top-low)/2-c.zoom*(t+b)/2;
  return c;
}
// The point in space seen at a place on the screen, at a given depth.
function agentPoint(c,x,y,near){
  const s=c.zoom*agentDepth/(agentDepth-near),X=(x-c.ox)/s,up=(c.oy-y)/s;
  const cy=Math.cos(c.yaw),sy=Math.sin(c.yaw),cp=Math.cos(c.pitch),sp=Math.sin(c.pitch),Z=near*cp-up*sp;
  return [c.x+X*cy+Z*sy,c.y+up*cp+near*sp,c.z+Z*cy-X*sy];
}
// ZOOMING IN. A lens enlarges the natural view k times and holds one point in space at one place on
// the screen, so the map also turns about that point. No lens is the natural view.
function agentHold(c,lens){
  if(!lens)return c;
  c.zoom*=lens.k;
  const p=agentProject(c,...lens.at);
  c.ox+=lens.x-p.x;c.oy+=lens.y-p.y;
  return c;
}
// The next lens when the view is scrolled by a factor at x, y. c is what is on the screen now, home the
// natural view. On the way out the map drifts back, so that it arrives there without a jump.
function agentZoom(lens,c,home,x,y,by,near){
  const from=lens?.k||1,k=Math.min(8,from*by);
  if(k<=1.03)return null;
  const at=agentPoint(c,x,y,near);
  if(k>=from)return {k,x,y,at};
  const p=agentProject(home,...at),part=(from-k)/(from-1);
  return {k,x:x+(p.x-x)*part,y:y+(p.y-y)*part,at};
}
// Turn the map so that what matters stands apart, in front, with nothing over it.
function agentAim(focus,all,from,W,H,o){
  let best=null,top=-1e9;
  for(let i=0;i<60;i++){
    const yaw=i*agentTurn/60,c=agentFrame(focus,yaw,from.pitch,W,H,o),spots=focus.map(b=>agentProject(c,b.x,b.y,b.z));
    let score=0;
    spots.forEach((p,j)=>{
      score+=p.near/900;
      for(let n=0;n<j;n++)score+=Math.min(Math.hypot(p.x-spots[n].x,p.y-spots[n].y)/W,.55)*4;
      for(const b of all)if(!focus.includes(b)){
        const q=agentProject(c,b.x,b.y,b.z);
        if(q.near>p.near&&Math.hypot(q.x-p.x,q.y-p.y)<(b.r+focus[j].r)*p.s)score-=1.5;
      }
    });
    score-=Math.abs(Math.atan2(Math.sin(yaw-from.yaw),Math.cos(yaw-from.yaw)))*.12;
    if(score>top){top=score;best=c;}
  }
  return best;
}
// What belongs to a topic: a project's stops, or a computer and everything that leads to it.
function agentRelated(scene,{family,body}){
  const out=new Set();
  if(body!=null)for(const b of [scene.sun,...scene.bodies])if(b.key===body)out.add(b);
  for(const l of scene.legs)if(family?l.family===family:l.a.key===body||l.b.key===body){out.add(l.a);out.add(l.b);}
  if(family)for(const t of scene.tokens)if(t.family===family)out.add(t.home);
  if(out.size===1)out.add(scene.sun);
  return [...out];
}

// SHAPES: corners and faces. u runs over a shape, and its two colors blend along it.
const agentShapes=(()=>{
  const make=build=>{
    const v=[],f=[];
    const loft=(n,rings,{at=[0,0,0],glow=0,axis='x',u=[0,1]}={})=>{
      const base=v.length,lo=rings[0][0],hi=rings.at(-1)[0];
      for(const [x,w,h=w,lift=0] of rings)for(let i=0;i<n;i++){
        const a=(i+.5)*agentTurn/n,p=[x,Math.sin(a)*h+lift,Math.cos(a)*w],q=axis==='y'?[p[1],p[0],p[2]]:p;
        v.push(q.map((c,j)=>c+at[j]));
      }
      const shade=j=>u[0]+(u[1]-u[0])*(rings[j][0]-lo)/((hi-lo)||1);
      for(let j=1;j<rings.length;j++)for(let i=0;i<n;i++){
        const a=base+(j-1)*n+i,b=base+(j-1)*n+(i+1)%n;
        f.push({c:[a,b,b+n,a+n],u:(shade(j-1)+shade(j))/2,glow});
      }
      f.push({c:Array.from({length:n},(_,i)=>base+i),u:u[0],glow},{c:Array.from({length:n},(_,i)=>base+(rings.length-1)*n+i),u:u[1],glow});
    };
    const plate=(points,u=0,glow=0)=>{const b=v.length;v.push(...points);f.push({c:points.map((_,i)=>b+i),u,glow});};
    const wheel=(R,r,n,m,upright)=>{
      const b=v.length;
      for(let i=0;i<n;i++)for(let j=0;j<m;j++){
        const a=i*agentTurn/n,e=(j+.5)*agentTurn/m,d=R+Math.cos(e)*r,h=Math.sin(e)*r;
        v.push(upright?[h,Math.sin(a)*d,Math.cos(a)*d]:[Math.cos(a)*d,h,Math.sin(a)*d]);
      }
      for(let i=0;i<n;i++)for(let j=0;j<m;j++){
        const p=(i+1)%n,q=(j+1)%m;
        f.push({c:[b+i*m+j,b+p*m+j,b+p*m+q,b+i*m+q],u:Math.abs(i/n*2-1),glow:i%4===0&&j===0?1:0});
      }
    };
    build({loft,plate,wheel,v,f});
    return {v,f};
  };
  return {
    cruiser:make(({loft,plate})=>{
      loft(8,[[-42,9,8],[-32,13,10],[-8,12,9],[16,9,7],[38,5.5,5],[54,1.5,1.8]]);
      loft(4,[[-36,6,3,11],[-26,7,6,12],[-6,6,5,11],[8,3,2,9]],{u:[.1,.6]});
      loft(4,[[-28,4.5,3,20],[-17,3.5,2.5,20]],{u:[.7,1]});loft(4,[[-17,3,1,20.5],[-16.2,3,1,20.5]],{glow:1});
      for(const s of [-1,1]){
        loft(6,[[-34,3,3],[-28,4.5,4.5],[2,4.5,4.5],[10,1.5,1.5]],{at:[0,-3,s*17],u:[.2,.9]});
        plate([[-26,-2,s*11],[-26,-2,s*15],[0,-2,s*15],[6,-2,s*8]],.3);
        plate([[-40,2,s*9],[-52,3,s*28],[-42,3,s*28],[-20,1,s*11]],.1);
      }
      for(const [y,z] of [[-3,-6],[-3,6],[5,0]]){loft(8,[[-49,5],[-42,3.6]],{at:[0,y,z],u:[0,.1]});loft(8,[[-49.6,3.8],[-49,3.8]],{at:[0,y,z],glow:2});}
    }),
    scout:make(({loft,plate})=>{
      loft(6,[[-16,5,4],[-6,7,5],[10,4.5,3.4],[25,.7,.7]]);
      loft(4,[[-2,2.6,1.6,5],[8,1.4,1,4]],{glow:1});
      for(const s of [-1,1])plate([[-14,0,s*5],[-20,1,s*19],[-12,1,s*19],[6,0,s*5]],.25);
      plate([[-16,4,0],[-21,13,0],[-15,13,0],[-4,4,0]],.4);
      loft(6,[[-19,3.6],[-16,3]],{u:[0,0]});loft(6,[[-19.5,2.8],[-19,2.8]],{glow:2});
    }),
    station:make(({loft,wheel})=>{
      wheel(27,4.2,24,6);
      loft(8,[[-17,3],[-12,7],[8,7],[13,4],[24,1]],{axis:'y'});loft(8,[[-3,8.4],[0,8.4]],{axis:'y',glow:1});
      loft(4,[[-24,1.6],[24,1.6]],{u:[.4,.4]});
      loft(4,[[-24,1.6],[24,1.6]],{axis:'y',u:[.4,.4],at:[0,0,0]});
    }),
    gate:make(({loft,wheel})=>{
      wheel(33,2.6,32,4,true);
      for(let i=0;i<8;i++){const a=i*agentTurn/8;loft(4,[[-5,3.4],[5,3.4]],{at:[0,Math.sin(a)*33,Math.cos(a)*33],u:[0,1]});}
    }),
    rock:make(({v,f})=>{
      const n=9,m=6;
      for(let j=0;j<=m;j++)for(let i=0;i<n;i++){
        const a=i*agentTurn/n,e=j*Math.PI/m,r=12*(1+.2*Math.sin(i*2.3+j*4.1)*Math.sin(e)+.12*Math.cos(i*5.1-j*1.7)*Math.sin(e));
        v.push([Math.sin(e)*Math.cos(a)*r*1.25,Math.cos(e)*r*.85,Math.sin(e)*Math.sin(a)*r]);
      }
      for(let j=0;j<m;j++)for(let i=0;i<n;i++)f.push({c:[j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i],u:j/m,glow:0});
    })
  };
})();
const agentHues={cruiser:['#6a3dff','#38d6ff'],scout:['#ff5fb0','#ffc575'],station:['#3f6bff','#7ff0ff'],gate:['#7d5cff','#2fe0d0'],rock:['#5866a0','#a9b8e8']};
const agentWorlds=[['#0a2478','#1277dc','#2fe0c8','#e6fbff'],['#2a0f6e','#7a2fe0','#ff6fcf','#ffe3fb'],['#043c58','#0fa58f','#a8f07a','#f4ffe0'],['#101c6b','#4a5cff','#9fb4ff','#ffffff']];
const agentRgb=h=>[1,3,5].map(i=>parseInt(h.slice(i,i+2),16));

// THE PAINTER draws a scene on the canvas and lays an unseen button over each thing that can be opened.
function agentPainter(canvas,layer){
  const ctx=canvas.getContext('2d'),globes=new Map(),pictures=new Map(),labels=new Map(),lags=new Map();
  let scene=null,buttons=[],family='',body=null,lit=null;
  const stars=Array.from({length:460},(_,i)=>{
    const y=1-2*(i+.5)/460,a=i*2.39996+Math.sin(i*12.9)*3,r=Math.sqrt(1-y*y),m=Math.abs(Math.sin(i*78.233)*43758.5)%1;
    return [Math.cos(a)*r,y,Math.sin(a)*r,m];
  });
  const picture=(path,color,wide)=>{
    const id=color+path;
    if(!pictures.has(id)){
      const im=new Image();
      im.src='data:image/svg+xml,'+encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="96" height="96" viewBox="0 0 24 24" fill="none" stroke="'+color+
        '" stroke-width="'+wide+'" stroke-linecap="round" stroke-linejoin="round">'+path+'</svg>');
      pictures.set(id,im);
    }
    return pictures.get(id);
  };
  const stamp=(path,color,x,y,size,wide=2.1)=>{const im=picture(path,color,wide);if(im.complete&&im.naturalWidth)ctx.drawImage(im,x-size/2,y-size/2,size,size);};
  const disc=(x,y,r,fill)=>{ctx.beginPath();ctx.arc(x,y,Math.max(0,r),0,agentTurn);ctx.fillStyle=fill;ctx.fill();};
  const ring=(x,y,r,color,wide,from=0,to=agentTurn)=>{ctx.beginPath();ctx.arc(x,y,Math.max(0,r),from,to);ctx.strokeStyle=color;ctx.lineWidth=wide;ctx.stroke();};
  const glow=(x,y,r,color,strength)=>{
    const g=ctx.createRadialGradient(x,y,0,x,y,r),[a,b,c]=agentRgb(color),on=s=>`rgba(${a},${b},${c},${s})`;
    g.addColorStop(0,on(strength));g.addColorStop(.4,on(strength*.32));g.addColorStop(1,on(0));disc(x,y,r,g);
  };
  const line=points=>{ctx.beginPath();points.forEach((p,i)=>i?ctx.lineTo(p.x,p.y):ctx.moveTo(p.x,p.y));};
  // A loop round a body, or the part of it in front of or behind the body.
  const loop=(c,o,r,tilt=0,half=0)=>{
    ctx.beginPath();
    let on=false;
    const mid=half&&agentProject(c,o.x,o.y,o.z).near;
    for(let i=0;i<=72;i++){
      const a=i*agentTurn/72,p=agentProject(c,o.x+Math.cos(a)*r,o.y+Math.sin(a)*r*tilt,o.z+Math.sin(a)*r);
      if(half&&(p.near-mid)*half<0){on=false;continue;}
      if(on)ctx.lineTo(p.x,p.y);else ctx.moveTo(p.x,p.y);
      on=true;
    }
    ctx.stroke();
  };
  function solid(c,b,shape,{turn=0,size=1,dim=1}){
    const {v,f}=agentShapes[shape],[h0,h1]=agentHues[shape].map(agentRgb),ct=Math.cos(turn),st=Math.sin(turn);
    const world=v.map(([x,y,z])=>[b.x+(x*ct-z*st)*size,b.y+y*size,b.z+(x*st+z*ct)*size]),seen=world.map(p=>agentProject(c,...p));
    const len=Math.hypot(b.x,b.y,b.z)||1,eye=[Math.sin(c.yaw)*Math.cos(c.pitch),Math.sin(c.pitch),Math.cos(c.yaw)*Math.cos(c.pitch)];
    const lamp=[-b.x/len,-b.y/len+.75,-b.z/len],ll=Math.hypot(...lamp);
    const faces=f.map(q=>({q,near:q.c.reduce((s,i)=>s+seen[i].near,0)/q.c.length})).sort((p,q)=>p.near-q.near);
    ctx.lineJoin='round';
    for(const {q} of faces){
      const [p0,p1,p2]=[world[q.c[0]],world[q.c[1]],world[q.c[2]]],e=[0,1,2].map(i=>p1[i]-p0[i]),g=[0,1,2].map(i=>p2[i]-p0[i]);
      let n=[e[1]*g[2]-e[2]*g[1],e[2]*g[0]-e[0]*g[2],e[0]*g[1]-e[1]*g[0]];
      const nl=Math.hypot(...n)||1,front=n[0]*eye[0]+n[1]*eye[1]+n[2]*eye[2]<0?-1/nl:1/nl;
      n=n.map(k=>k*front);
      const light=Math.max(0,(n[0]*lamp[0]+n[1]*lamp[1]+n[2]*lamp[2])/ll),shine=light**6*.35;
      const color=q.glow===2?[215,245,255]:q.glow?[255,232,170]:h0.map((k,i)=>Math.min(255,((k+(h1[i]-k)*q.u)*(.26+.92*light)+255*shine)*dim));
      ctx.fillStyle=ctx.strokeStyle='rgb('+color.map(Math.round)+')';ctx.lineWidth=.7;
      line(q.c.map(i=>seen[i]));ctx.closePath();ctx.fill();ctx.stroke();
      if(!q.glow){ctx.strokeStyle='rgba(190,225,255,.16)';ctx.lineWidth=.6;ctx.stroke();}
    }
  }
  // A world is lit point by point from its own surface, with its lamp at the centre of the map.
  function surface(b){
    const w=192,h=96,out=new Uint8Array(w*h*4),colors=(b.form==='ringed'?['#33207f','#5e6bff','#8fd8ff','#f3eaff']:agentWorlds[b.i%agentWorlds.length]).map(agentRgb),seed=b.i*17.3+3;
    const hash=(x,y,z)=>{const s=Math.sin(x*127.1+y*311.7+z*74.7+seed)*43758.5453;return s-Math.floor(s);},mix=(a,c,t)=>a+(c-a)*t;
    const noise=(x,y,z)=>{
      const i=Math.floor(x),j=Math.floor(y),k=Math.floor(z),s=t=>t*t*(3-2*t),u=s(x-i),v=s(y-j),q=s(z-k),l=n=>mix(mix(hash(i,j,k+n),hash(i+1,j,k+n),u),mix(hash(i,j+1,k+n),hash(i+1,j+1,k+n),u),v);
      return mix(l(0),l(1),q);
    };
    for(let y=0;y<h;y++)for(let x=0;x<w;x++){
      const a=x*agentTurn/w,e=(y+.5)*Math.PI/h,px=Math.sin(e)*Math.cos(a),py=Math.cos(e),pz=Math.sin(e)*Math.sin(a);
      let n=0;
      for(let o=0,s=2.2,g=.52;o<4;o++,s*=2.1,g*=.5)n+=noise(px*s+9,py*s+9,pz*s+9)*g;
      if(b.form==='ringed')n=.5+.36*Math.sin(py*13+n*3.2);else n=Math.max(0,Math.min(1,(n-.3)*2.3));
      if(b.form!=='ringed'&&Math.abs(py)>.86)n=Math.min(1,n+(Math.abs(py)-.86)*7);
      const t=n*2.999,i=Math.floor(t),at=(y*w+x)*4;
      for(let j=0;j<3;j++)out[at+j]=mix(colors[i][j],colors[i+1][j],t-i);
      out[at+3]=n>.42&&hash(x,y,5)>.955?255:0;     // towns, seen by night
    }
    return out;
  }
  function globe(c,b,p,ms,dim){
    let g=globes.get(b.key);
    if(!g){g={canvas:document.createElement('canvas'),map:surface(b)};globes.set(b.key,g);}
    const r=b.r*p.s,d=Math.max(12,Math.min(280,Math.round(r*2*Math.min(devicePixelRatio||1,1.5)))),k=g.canvas.getContext('2d');
    if(g.canvas.width!==d){g.canvas.width=g.canvas.height=d;g.image=k.createImageData(d,d);}
    const px=g.image.data,R=d/2,cy=Math.cos(c.yaw),sy=Math.sin(c.yaw),cp=Math.cos(c.pitch),sp=Math.sin(c.pitch);
    const len=Math.hypot(b.x,b.y,b.z)||1;
    let lx=-b.x/len+sy*cp*.62,ly=-b.y/len+sp*.62,lz=-b.z/len+cy*cp*.62;
    const ll=Math.hypot(lx,ly,lz)||1;lx/=ll;ly/=ll;lz/=ll;
    const spin=ms/90000*agentTurn;
    for(let y=0,at=0;y<d;y++)for(let x=0;x<d;x++,at+=4){
      const X=(x+.5)/R-1,up=1-(y+.5)/R,q=X*X+up*up;
      if(q>=1){px[at+3]=0;continue;}
      const near=Math.sqrt(1-q),wy=up*cp+near*sp,Z=near*cp-up*sp,wx=X*cy+Z*sy,wz=Z*cy-X*sy;
      const u=(Math.atan2(wz,wx)+spin)/agentTurn,m=((Math.min(95,Math.acos(Math.max(-1,Math.min(1,wy)))/Math.PI*96)|0)*192+(((u-Math.floor(u))*192)|0)%192)*4;
      const l=wx*lx+wy*ly+wz*lz,day=Math.max(0,Math.min(1,l*1.25+.12)),rim=(1-near)**3*(.35+day),town=b.live&&g.map[m+3]&&day<.35?170*(1-day/.35):0;
      const lum=(.13+1.02*day)*dim;
      px[at]=g.map[m]*lum+rim*70+town;px[at+1]=g.map[m+1]*lum+rim*150+town*.85;px[at+2]=g.map[m+2]*lum+rim*230+town*.45;
      px[at+3]=Math.min(1,(1-Math.sqrt(q))*R)*255;
    }
    k.putImageData(g.image,0,0);
    ctx.drawImage(g.canvas,p.x-r,p.y-r,r*2,r*2);
  }
  const important=o=>!lit||lit.has(o);
  function drawBody(c,b,p,ms){
    const r=b.r*p.s,on=important(b),dim=(b.live||b.warm||b.wait?1:.72)*(on?1:.45);
    ctx.globalAlpha=on?1:.55;
    const hue=b.form==='planet'?agentWorlds[b.i%agentWorlds.length][1]:b.form==='ringed'?'#7c86ff':agentHues[b.form][1];
    glow(p.x,p.y,r*2.3,hue,b.live?.5:.22);
    if(b.form==='planet')globe(c,b,p,ms,dim);
    else if(b.form==='ringed'){
      const bands=half=>[1.42,1.52,1.62,1.76,1.86].forEach((k,i)=>{ctx.strokeStyle=['#8f7bff','#b9a8ff','#7fd9ff','#d7c8ff','#6f8cff'][i]+(i===2?'66':'c8');ctx.lineWidth=Math.max(.8,b.r*.075*p.s);loop(c,b,b.r*k,.34,half);});
      bands(-1);globe(c,b,p,ms,dim);bands(1);
    }else if(b.form==='cruiser'||b.form==='scout'){
      const turn=b.a+Math.PI/2,size=b.r/(b.form==='cruiser'?44:21),back=(b.form==='cruiser'?50:19)*size,x=Math.cos(turn),z=Math.sin(turn);
      // Its drive burns while something is active there.
      if(b.live||b.wait){
        const long=back*(1.5+.12*Math.sin(ms/70)),a=agentProject(c,b.x-x*back,b.y,b.z-z*back),e=agentProject(c,b.x-x*(back+long),b.y,b.z-z*(back+long));
        const g=ctx.createLinearGradient(a.x,a.y,e.x,e.y),w=6*size*p.s,l=Math.hypot(e.x-a.x,e.y-a.y)||1,nx=-(e.y-a.y)/l*w,ny=(e.x-a.x)/l*w;
        g.addColorStop(0,'rgba(235,250,255,.95)');g.addColorStop(.25,'rgba(80,200,255,.65)');g.addColorStop(1,'rgba(120,80,255,0)');
        line([{x:a.x+nx,y:a.y+ny},e,{x:a.x-nx,y:a.y-ny}]);ctx.fillStyle=g;ctx.fill();
      }
      solid(c,b,b.form,{turn,size,dim});
    }else{
      const turn=b.form==='station'?ms/26000*agentTurn:b.form==='gate'?b.a:ms/60000*agentTurn;
      if(b.form==='gate')glow(p.x,p.y,r*.95,'#6f7dff',.35+.08*Math.sin(ms/900));
      solid(c,b,b.form,{turn,size:b.r/(b.form==='rock'?13:b.form==='gate'?36:31),dim});
    }
    const R=r+7;
    if(b.wait)ring(p.x,p.y,R+2*Math.sin(ms/330),'#ffc575',2);
    else if(b.live)for(let i=0;i<3;i++)ring(p.x,p.y,R,'#58f2c8',1.6,ms/2600+i*agentTurn/3,ms/2600+i*agentTurn/3+1.2);
    ctx.globalAlpha=1;
  }
  // You: the sun, wound round with threads.
  function drawSun(c,s,p,ms){
    const r=s.r*p.s;
    glow(p.x,p.y,r*5.2,'#7d5cff',.5);glow(p.x,p.y,r*2.7,'#2fb8ff',.55);
    const g=ctx.createRadialGradient(p.x-r*.3,p.y-r*.35,r*.1,p.x,p.y,r);
    g.addColorStop(0,'#ffffff');g.addColorStop(.32,'#a9e4ff');g.addColorStop(.68,'#4f7dff');g.addColorStop(1,'#7b3dff');disc(p.x,p.y,r*.86,g);
    ctx.lineWidth=1;
    for(let i=0;i<7;i++){
      const a=i*Math.PI/7+ms/42000*agentTurn;
      ctx.strokeStyle=i%2?'rgba(150,235,255,.55)':'rgba(214,170,255,.55)';ctx.beginPath();
      for(let j=0;j<=48;j++){
        const e=j*agentTurn/48,q=agentProject(c,Math.cos(e)*Math.cos(a)*s.r,Math.sin(e)*s.r*.96,Math.cos(e)*Math.sin(a)*s.r);
        if(j)ctx.lineTo(q.x,q.y);else ctx.moveTo(q.x,q.y);
      }
      ctx.stroke();
    }
    if(s.waiting)ring(p.x,p.y,r+8+2.5*Math.sin(ms/350),'#ffc575',2.6);
    ctx.textAlign='center';ctx.fillStyle='#0a1040';ctx.font='700 '+Math.max(11,Math.round(r*(s.waiting?.95:.5)))+'px Geist,system-ui,sans-serif';
    ctx.fillText(s.waiting||'You',p.x,p.y+r*(s.waiting?.34:.17));
  }
  // A project: its icon and color in a dark lens, and a rim that says how it is doing.
  function drawToken(t,p,ms){
    const r=t.size,c=t.p.look.color,s=t.stuck?'#ff6b81':agentStageColors[t.p.stage],rest=t.p.stage==='done';
    ctx.globalAlpha=family?(t.family===family?1:.13):important(t.home)?(rest?.82:1):.3;
    if(!rest||t.family===family)glow(p.x,p.y,r*2.3,c,.55);
    disc(p.x,p.y,r,'#080c28');ring(p.x,p.y,r-1,c,2);stamp(agentTaskIcons[t.p.look.icon],c,p.x,p.y,r*1.25);
    if(t.running)for(let i=0;i<2;i++)ring(p.x,p.y,r+3.2,s,1.8,ms/500+i*Math.PI,ms/500+i*Math.PI+1.9);
    else if(!rest)ring(p.x,p.y,r+3.2+(t.waits||t.stuck?Math.sin(ms/300):0),s,2);
    if(t.stuck||t.waits){
      disc(p.x+r*.85,p.y-r*.85,7.5,s);ctx.fillStyle='#0a0e2c';ctx.font='800 11px Geist,system-ui,sans-serif';ctx.textAlign='center';ctx.fillText(t.stuck?'!':'?',p.x+r*.85,p.y-r*.85+4);
    }
    ctx.globalAlpha=1;
  }
  function drawLeg(c,l,ms){
    const seen=l.pts.map(p=>agentProject(c,...p)),on=family?l.family===family:!lit||lit.has(l.a)&&lit.has(l.b)&&(l.a.key===body||l.b.key===body);
    l.seen=on?seen:null;
    const k=on?1:.1,[a,b]=[seen[0],seen.at(-1)],g=ctx.createLinearGradient(a.x,a.y,b.x,b.y);
    ctx.lineCap='round';line(seen);
    if(l.past){
      ctx.globalAlpha=k*(family&&on?.85:.42);ctx.strokeStyle=l.color;ctx.lineWidth=1.3;ctx.setLineDash([5,5]);ctx.stroke();
    }else{
      g.addColorStop(0,l.color+'40');g.addColorStop(1,l.color);
      ctx.strokeStyle=g;ctx.globalAlpha=k*.2;ctx.lineWidth=8;ctx.stroke();
      ctx.globalAlpha=k*.95;ctx.lineWidth=1.8;ctx.stroke();
      ctx.strokeStyle='#ffffff';ctx.globalAlpha=k*.85;ctx.lineWidth=2.8;ctx.setLineDash([.1,17]);ctx.lineDashOffset=-ms/42%17.1;ctx.stroke();
    }
    ctx.setLineDash([]);
    // Which way it went.
    const i=Math.floor(seen.length*.62),q=seen[i],n=seen[Math.min(i+1,seen.length-1)],h=Math.atan2(n.y-q.y,n.x-q.x),e=l.past?5:7;
    ctx.globalAlpha=k*(l.past?.7:1);ctx.fillStyle=l.color;
    line([{x:q.x+Math.cos(h)*e,y:q.y+Math.sin(h)*e},{x:q.x+Math.cos(h+2.5)*e,y:q.y+Math.sin(h+2.5)*e},{x:q.x+Math.cos(h-2.5)*e,y:q.y+Math.sin(h-2.5)*e}]);ctx.fill();
    ctx.globalAlpha=1;
  }
  // What a body's label says: its name, then the projects there and how each is doing.
  function words(b){
    const out=[[b.you?'You':b.name,'#f4f7ff','600 14.5px Geist,system-ui,sans-serif',18]],small='500 12px Geist,system-ui,sans-serif';
    if(b.problems?.length)out.push([b.problems.length+(b.problems.length===1?' problem':' problems'),'#ff8da0',small,15]);
    const show=b.tasks.filter(t=>t.p.stage!=='done'||t.family===family),quiet=b.tasks.filter(t=>!show.includes(t));
    const state=t=>t.stuck?'stuck, needs you':t.waits?'needs your answer':t.running?'running':agentStages[t.p.stage].toLowerCase();
    for(const t of show.slice(0,3))out.push([t.p.name+' · '+state(t),t.p.look.color,small,15]);
    if(show.length>3)out.push(['and '+(show.length-3)+' more','#aab8dc',small,15]);
    if(quiet.length&&!family)out.push(['Quiet: '+quiet.map(t=>t.p.name).join(', '),'#8f9dc4',small,15]);
    return out;
  }
  const fitted=(text,font,max)=>{
    ctx.font=font;
    if(ctx.measureText(text).width<=max)return text;
    while(text.length>4&&ctx.measureText(text+'…').width>max)text=text.slice(0,-1);
    return text.trimEnd()+'…';
  };
  function drawLabels(spots,dt){
    const taken=[...spots.values()].map(({p,b})=>{const r=b.r*p.s;return [p.x-r,p.y-r,r*2,r*2,b];}),max=scene.phone?126:210;
    const cover=(x,y,w,h,own)=>taken.reduce((s,[X,Y,WW,HH,b])=>b===own?s:s+Math.max(0,Math.min(x+w,X+WW)-Math.max(x,X))*Math.max(0,Math.min(y+h,Y+HH)-Math.max(y,Y)),0)+
      (Math.max(0,8-x)+Math.max(0,x+w+8-scene.W))*h*3+(Math.max(0,4-y)+Math.max(0,y+h+4-scene.H))*w*3;
    for(const {p,b} of [...spots.values()].sort((m,n)=>important(n.b)-important(m.b)||n.b.tasks.length-m.b.tasks.length)){
      if(b.you&&!b.tasks.length)continue;
      const text=words(b).map(([t,c,f,h])=>[fitted(t,f,max),c,f,h]);
      let w=0,h=0;
      for(const [t,,f,k] of text){ctx.font=f;w=Math.max(w,ctx.measureText(t).width);h+=k;}
      const r=b.r*p.s+(b.tasks.length?12:6),low=b.shown?.length?26:0,was=labels.get(b.key)||{side:0};
      const sides=[[-w/2,r+low],[r+8,-h/2],[-r-8-w,-h/2],[-w/2,-r-h-4]];
      let best=0,least=1e12;
      sides.forEach(([x,y],i)=>{const s=cover(p.x+x,p.y+y,w,h,b)+i*90-(i===was.side?700:0);if(s<least){least=s;best=i;}});
      // It slides to its new side instead of jumping there.
      const [x,y]=sides[best],ease=was.x==null?1:Math.min(1,dt/160),now={side:best,x:was.x==null?x:was.x+(x-was.x)*ease,y:was.y==null?y:was.y+(y-was.y)*ease};
      labels.set(b.key,now);
      taken.push([p.x+x,p.y+y,w,h,null]);
      ctx.globalAlpha=important(b)?1:.28;ctx.textAlign='left';
      let ty=p.y+now.y;
      for(const [t,c,f,k] of text){
        ctx.font=f;ty+=k;
        const tw=ctx.measureText(t).width,tx=p.x+now.x+(best===1?0:best===2?w-tw:(w-tw)/2);
        ctx.lineWidth=4;ctx.lineJoin='round';ctx.strokeStyle='rgba(6,8,28,.85)';ctx.strokeText(t,tx,ty-4);ctx.fillStyle=c;ctx.fillText(t,tx,ty-4);
      }
    }
    ctx.globalAlpha=1;
  }
  const place=(k,x,y,r,z,on=true)=>{
    const b=buttons[k];
    if(!b)return;
    b.style.transform=`translate(${(x-r).toFixed(1)}px,${(y-r).toFixed(1)}px)`;b.style.width=b.style.height=(r*2).toFixed(1)+'px';b.style.zIndex=z;
    b.style.pointerEvents=on?'auto':'none';
  };
  return {
    set(next){
      const held=layer.contains(document.activeElement)?document.activeElement.getAttribute('aria-label'):'';
      scene=next;labels.clear();
      const q=Math.min(devicePixelRatio||1,2);
      canvas.width=Math.round(scene.W*q);canvas.height=Math.round(scene.H*q);
      buttons=scene.hits.map((h,k)=>{
        const b=document.createElement('button');
        b.type='button';b.className='hit-a '+h.cls;b.dataset.k=k;b.setAttribute('aria-label',h.label);
        return b;
      });
      layer.replaceChildren(...buttons);
      if(held)buttons.find(b=>b.getAttribute('aria-label')===held)?.focus({preventScroll:true});
    },
    // The topic to pick out; everything else dims.
    focus(topic){family=topic?.family||'';body=topic?.body??null;lit=topic&&scene?new Set(agentRelated(scene,topic)):null;},
    // The project whose route passes under a point, if any.
    route(x,y){
      let best=null,least=9;
      for(const l of scene?.legs||[])for(const p of l.seen||[]){const d=Math.hypot(p.x-x,p.y-y);if(d<least){least=d;best=l;}}
      return best?best.k:null;
    },
    // k is what is pointed at. It and everything circling with it run at a quarter of the speed: each
    // place has a clock that falls behind, so nothing jumps when the pointer leaves.
    draw(c,ms,dt,k=-1){
      const placeOf=t=>t.flying?'fly '+t.p.key:t.home.key,own=key=>ms-(lags.get(key)||0);
      if(k>=0){
        const token=scene.tokens.find(t=>t.k===k),b=[scene.sun,...scene.bodies].find(b=>b.k===k||(b.shown||[]).some(g=>g.k===k)),key=token?placeOf(token):b?.key;
        if(key)lags.set(key,(lags.get(key)||0)+dt*.75);
      }
      const q=canvas.width/scene.W,{W,H,grow}=scene;
      ctx.setTransform(q,0,0,q,0,0);ctx.clearRect(0,0,W,H);
      const cy=Math.cos(c.yaw),sy=Math.sin(c.yaw),cp=Math.cos(c.pitch),sp=Math.sin(c.pitch);
      for(const [x,y,z,m] of stars){
        const X=x*cy-z*sy,Z=x*sy+z*cy,up=y*cp-Z*sp,near=Z*cp+y*sp;
        if(near>-.15)continue;
        ctx.globalAlpha=.25+m*.7;ctx.fillStyle=m>.8?'#a9d4ff':'#ffffff';
        const s=m>.93?1.9:m>.6?1.3:.9;ctx.fillRect(W/2-X/near*W*.62,H*.5+up/near*W*.62,s,s);
      }
      // The chart: bearings from the centre, the orbits, and how far each body is above or below the plane.
      ctx.lineWidth=1;ctx.globalAlpha=lit?.5:1;
      ctx.strokeStyle='rgba(110,150,255,.09)';ctx.beginPath();
      for(let i=0;i<24;i++){
        const a=i*agentTurn/24,p=agentProject(c,Math.cos(a)*(i%6?150:60),0,Math.sin(a)*(i%6?150:60)),e=agentProject(c,Math.cos(a)*400,0,Math.sin(a)*400);
        ctx.moveTo(p.x,p.y);ctx.lineTo(e.x,e.y);
      }
      ctx.stroke();
      for(const b of scene.bodies){
        const on=lit&&lit.has(b);
        ctx.strokeStyle=on?'rgba(150,200,255,.5)':'rgba(110,160,255,.2)';loop(c,scene.sun,b.far);
        const p=agentProject(c,b.x,b.y,b.z),e=agentProject(c,b.x,0,b.z);
        ctx.strokeStyle='rgba(150,200,255,.4)';ctx.setLineDash([2,3]);line([p,e]);ctx.stroke();ctx.setLineDash([]);
        ctx.beginPath();ctx.ellipse(e.x,e.y,5*e.s,5*e.s*Math.max(.15,sp),0,0,agentTurn);ctx.stroke();
      }
      ctx.globalAlpha=1;
      for(const l of scene.legs)if(l.past)drawLeg(c,l,ms);
      for(const l of scene.legs)if(!l.past)drawLeg(c,l,ms);
      const items=[],spots=new Map();
      for(const b of [scene.sun,...scene.bodies]){
        const p=agentProject(c,b.x,b.y,b.z);
        spots.set(b.key,{p,b});
        items.push({near:p.near,b,run:()=>b.you?drawSun(c,b,p,own(b.key)):drawBody(c,b,p,own(b.key))});
        place(b.k,p.x,p.y,Math.max(14,b.r*p.s),2+Math.round((p.near+600)/10));
      }
      for(const t of scene.tokens){
        const mine=own(placeOf(t));
        let at=agentTokenAt(t,mine);
        if(t.once){
          t.began??=ms;
          const u=(ms-t.began)/3200;
          if(u>=1)t.once=null;
          else{const e=u*u*(3-2*u),n=t.once.length;if(n)at=t.once[Math.min(n-1,Math.floor(e*n))];}
        }
        const p=agentProject(c,...at);
        t.size=Math.max(10,Math.min(16,(t.p.stage==='done'?10:12.5)*Math.sqrt(p.s*grow)));
        items.push({near:p.near,run:()=>drawToken(t,p,mine)});
        const h=spots.get(t.home.key),hid=!t.flying&&h&&p.near<h.p.near&&Math.hypot(p.x-h.p.x,p.y-h.p.y)<t.home.r*h.p.s*.8;
        place(t.k,p.x,p.y,t.size+4,200+Math.round((p.near+600)/10),!hid);
      }
      items.sort((m,n)=>m.near-n.near);
      for(const i of items)i.run();
      for(const {p,b} of spots.values())(b.shown||[]).forEach((g,j)=>{
        const x=p.x+(j-(b.shown.length-1)/2)*23,y=p.y+b.r*p.s+19;
        ctx.globalAlpha=(important(b)?1:.25)*(g.live||g.waits.length?1:g.warm?.8:.42);
        if(g.live)glow(x,y,18,g.color,.6);
        disc(x,y,9.5,'#0a0e2c');ring(x,y,9,g.waits.length?'#ffc575':g.color,g.waits.length?2:1.3);
        if(agentMarks[g.mark])stamp(agentMarks[g.mark],g.color,x,y,12,2.8);
        else{ctx.font='700 10.5px Geist,system-ui,sans-serif';ctx.textAlign='center';ctx.fillStyle=g.color;ctx.fillText(agentLetter(g.agent),x,y+3.8);}
        ctx.globalAlpha=1;
        place(g.k,x,y,11,400);
      });
      drawLabels(spots,dt);
    }
  };
}
)AGENTS"
