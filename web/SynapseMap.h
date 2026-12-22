// The Synapse map: your computers in 3D, circling you, drawn on a canvas. Embedded in the page script
// between SynapseDevices.h and Agents.h.
R"AGENTS(
const agentPhoneKey='jot mobile',agentNetKey='the internet',agentPhoneAt=-2.05;

// THE SCENE: every computer, project and route with its place in 3D, and nothing about the screen.
// You are at the origin. x and z span the plane the orbits lie in, y is up. With net (see agentNetwork) it
// is the network instead: the router takes the origin, and links take the place of projects and routes.
function agentSky(model,now,{width,height=0,kinds=new Map(),makes=new Map(),order=new Map(),names=[],was=null,health=new Map(),show={},net=null}){
  const day=86400000,phone=width<560,W=width,grow=phone?1.55:1;
  // It takes the height it is given. Without one, the height follows from the width.
  const H=height>=200?height:phone?Math.round(Math.max(W*1.5,560)):Math.round(Math.min(Math.max(W*.62,560),820));
  const bodies=new Map(),hits=[];
  const hit=(kind,item,label,cls='')=>{hits.push({kind,item,label,cls});return hits.length-1;};
  const body=(name,key=name.toLowerCase(),kind=kinds.get(key)||agentKind(name))=>{
    if(!bodies.has(key))bodies.set(key,{name,key,kind,make:makes.get(key)||{},agents:[],tasks:[],t:0});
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
  const hub=net&&([...bodies.values()].find(b=>b.kind==='router')||body('Router','router','router'));
  if(net)body('The internet',agentNetKey,'internet');
  const tasks=net?[]:model.tasks.slice(0,phone?9:16);
  for(const p of tasks){
    for(const who of [p.place,p.from,p.to])if(who&&!['You','Jot mobile','Unknown device'].includes(who))body(who).t||=p.t;
    for(const th of p.threads)mobile.t=Math.max(mobile.t,th.t);
  }
  // A computer keeps its orbit for as long as the page is open: a newcomer takes the next one. Each is a
  // golden angle on from the last, so any number of them spreads round you.
  const named=b=>names.includes(b.name),fresh=b=>now-b.t<day;
  // Network gear and unnamed addresses run no agents, so they are drawn only when one was there today,
  // or when you ask for them. Your own choice always wins.
  for(const b of bodies.values()){
    b.problems=health.get(b.key)?.problems||[];
    b.drawn=b===mobile||(show[b.key]??(!['router','satellite','gadget','node'].includes(b.kind)||b.agents.some(g=>now-g.t<day)));
  }
  // The network shows everything the inventory lists, whatever you hid from the other view.
  const drawn=b=>net?named(b):b.drawn,web=net&&bodies.get(agentNetKey);
  const list=[mobile,...(web?[web]:[]),...[...bodies.values()].filter(b=>b!==mobile&&b!==hub&&drawn(b)).sort((a,b)=>fresh(b)-fresh(a)||named(b)-named(a)||b.t-a.t).slice(0,(phone?8:11)+(net?4:0)).sort((a,b)=>named(b)-named(a))];
  for(const b of list)if(b!==mobile&&b!==web&&!order.has(b.key))order.set(b.key,order.size);
  // The internet goes where the devices leave the most room.
  const angle=b=>b===mobile?agentPhoneAt:.62+(order.get(b.key)||0)*2.39996,turns=list.filter(b=>b!==web).map(b=>(angle(b)%agentTurn+agentTurn)%agentTurn).sort((a,b)=>a-b);
  const [,open]=turns.map((a,i)=>{const gap=(turns[i+1]??turns[0]+agentTurn)-a;return [gap,a+gap/2];}).reduce((a,b)=>b[0]>a[0]?b:a);
  for(const b of hub?[hub,...list]:list){
    const i=order.get(b.key)||0,far=b===hub?0:b===mobile?(net?190:128):b.kind==='internet'?330:b.kind==='router'?385:['gadget','node'].includes(b.kind)?350:[270,205,335][i%3];
    const a=b===web?open:angle(b);
    Object.assign(b,{i,far,a,r:agentDevices[b.kind].size*grow,x:Math.cos(a)*far,z:Math.sin(a)*far,y:b===hub?0:b===mobile?20:b.kind==='internet'?84:[14,-16,26,-6,34][i%5]});
    b.agents.sort((p,q)=>q.live-p.live||q.waits.length-p.waits.length||q.t-p.t);
    b.shown=b.agents.slice(0,5);
    b.live=b.agents.some(g=>g.live);b.warm=b.agents.some(g=>g.warm);b.wait=b.agents.some(g=>g.waits.length);
    b.k=hit('station',b,b.name,'body-a');
    for(const g of b.shown)g.k=hit('agent',g,agentName(g.agent)+' on '+g.device,'agent-a');
  }
  mobile.waiting=model.inbox.filter(e=>!e.fyi&&['notify','stuck'].includes(e.kind)).length;mobile.wait=!!mobile.waiting;mobile.warm=now-mobile.t<1800000;
  const you={you:true,name:'You',key:'',x:0,y:0,z:0,r:27*grow,tasks:[],waiting:model.inbox.filter(e=>!e.fyi).length};
  if(!net)you.k=hit('you',null,you.waiting?you.waiting+' waiting on you':'Nothing waiting on you','body-a');
  // Your decisions circle you, one marker for each project, and leave the side where the phone is free.
  const piles=net?[]:model.piles.slice(0,phone?9:14).map((g,n,all)=>{
    const gap=1.05,a=agentPhoneAt+gap+(all.length>1?n/(all.length-1):.5)*(agentTurn-2*gap),far=you.r+(n%2?74:44)*Math.min(grow,1.2);
    return {...g,pile:true,home:you,at:[Math.cos(a)*far,n%2?-16:10,Math.sin(a)*far],k:hit('pile',g,g.look.name+': '+g.list.length+(g.list.length===1?' decision':' decisions'),'task-a')};
  });
  you.later=piles.reduce((n,g)=>n+g.list.length,0);
  const links=net?list.map(b=>b.link={a:hub,b,...net.of(b)}):[];
  // A conversation reaches you on your phone. Anything else waits at the centre.
  const at=new Map(list.map(b=>[b.key,b]));
  const point=(who,p)=>!who?null:who==='You'?(p.threads.length?mobile:you):at.get(who.toLowerCase());
  // ROUTES. One curve per hop a project made or is making, over the plane and clear of the centre.
  const legs=[],lanes=new Map(),tokens=[],places=new Map(),families=new Map();
  const curve=(a,b,lane)=>{
    const dx=b.x-a.x,dz=b.z-a.z,len=Math.hypot(dx,b.y-a.y,dz)||1,mx=(a.x+b.x)/2,mz=(a.z+b.z)/2;
    let nx=-dz/len,nz=dx/len;
    if(nx*mx+nz*mz<0){nx=-nx;nz=-nz;}
    const near=Math.min(a.far||0,b.far||0)<170,side=len*(near?.12:.3-.1*Math.min(1,Math.hypot(mx,mz)/200))+lane*20,lift=len*.2+lane*13;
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
      const token={p,family,home,waits,stuck,running,flying,way,seed:(tokens.length*.618+.21)%1,k:hit('task',p,p.name+': '+agentStages[p.stage]+(p.title&&p.title!==p.name?', '+p.title:''),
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
  for(const b of [you,...list])for(const run of [true,false]){
    const ring=b.tasks.filter(t=>t.running===run);
    ring.forEach((t,n)=>Object.assign(t,{n,m:ring.length,ring:b.r+(run?17:30)*grow}));
  }
  const sig=JSON.stringify([W,H,list.map(s=>[s.key,s.kind,s.make,s.wait,s.problems,s.shown.map(g=>[g.key,g.live,g.warm,g.waits.length,g.doing.summary,g.color])]),
    tokens.map(({p,stuck})=>[p.key,p.stage,p.from,p.to,p.name,p.title,p.look.color,stuck]),legs.map(l=>[l.family,l.a.key,l.b.key,l.past]),model.inbox.map(e=>[e.id,e.fyi]),
    piles.map(g=>[g.tag,g.look.color,g.look.icon,g.list.map(d=>d.id)]),links.map(l=>[l.b.key,l.wired,l.lines])]);
  return {W,H,phone,grow,you:hub||you,bodies:list,all:[...bodies.values()].filter(b=>b!==mobile&&b.key!==agentNetKey),legs,tokens,piles,links,hits,sig,places,net:!!net};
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
// ZOOMING. A lens enlarges the natural view k times and holds one point in space at one place on the
// screen, so the map also turns about that point. No lens is the natural view. Below 1 it shrinks it.
function agentHold(c,lens){
  if(!lens)return c;
  c.zoom*=lens.k;
  const p=agentProject(c,...lens.at);
  c.ox+=lens.x-p.x;c.oy+=lens.y-p.y;
  return c;
}
// The next lens when the view is scrolled by a factor at x, y. c is what is on the screen now, home the
// natural view. On the way back to it the map drifts, so that it arrives there without a jump. Past it,
// the whole map comes into view, up to far: {k,x,y}, where the origin is then on the screen.
function agentZoom(lens,c,home,x,y,by,near,far={k:1}){
  const from=lens?.k||1,k=Math.max(Math.min(1,far.k),Math.min(8,from*by));
  if(from>1&&by<1&&k<=1.03||from<1&&by>1&&k>=.97||k===1)return null;
  if(k<1){
    const p=agentProject(home,0,0,0),part=(1-k)/(1-far.k);
    return {k,x:p.x+(far.x-p.x)*part,y:p.y+(far.y-p.y)*part,at:[0,0,0]};
  }
  const at=agentPoint(c,x,y,near);
  if(k>=from)return {k,x,y,at};
  const p=agentProject(home,...at),part=(from-k)/(from-1);
  return {k,x:x+(p.x-x)*part,y:y+(p.y-y)*part,at};
}
// How far out that is: the whole map in half the room, or half the natural view if that is less.
function agentFar(scene,home,o){
  const all=agentFrame([scene.you,...scene.bodies],home.yaw,home.pitch,scene.W,scene.H,{...o,most:2.4}),k=Math.min(.5,all.zoom*.5/home.zoom);
  const w=scene.W-(o.right||0),p=agentProject(all,0,0,0);
  return {k,x:w/2+(p.x-w/2)*.5,y:scene.H/2+(p.y-scene.H/2)*.5};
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
  if(body!=null)for(const b of [scene.you,...scene.bodies])if(b.key===body)out.add(b);
  for(const l of [...scene.legs,...scene.links])if(family?l.family===family:l.a.key===body||l.b.key===body){out.add(l.a);out.add(l.b);}
  if(family)for(const t of scene.tokens)if(t.family===family)out.add(t.home);
  if(family&&scene.piles.some(g=>g.tag===family))out.add(scene.you);
  if(out.size===1)out.add(scene.you);
  // The other view has no such thing: all of it, then.
  if(!out.size)for(const b of [scene.you,...scene.bodies])out.add(b);
  return [...out];
}

// The light that flies round a project while an agent works on it. Its orbit keeps leaning another way, so
// it never repeats. x and y are in radii of that orbit; z above 0 is in front.
function agentFirefly(seed,ms){
  const t=ms/1000+seed*97,a=t*2.9+.9*Math.sin(t*.83+seed*5),r=1+.16*Math.sin(t*1.9+seed*3);
  const lean=.55+.5*Math.sin(t*.41+seed*7),way=seed*agentTurn+t*.27+.6*Math.sin(t*.19),x=Math.cos(a)*r,z=Math.sin(a)*r,y=z*Math.sin(lean);
  return [x*Math.cos(way)-y*Math.sin(way),x*Math.sin(way)+y*Math.cos(way),z*Math.cos(lean)];
}

const agentWide=mbps=>mbps>=10000?4.2:mbps>=2500?3.2:mbps>=1000?2.3:1.6;

// THE PAINTER draws a scene on the canvas and lays an unseen button over each thing that can be opened.
function agentPainter(canvas,layer){
  const ctx=canvas.getContext('2d'),pictures=new Map(),labels=new Map();
  let scene=null,buttons=[],family='',body=null,lit=null;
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
  const orbit=(c,r)=>{line(Array.from({length:73},(_,i)=>agentProject(c,Math.cos(i*agentTurn/72)*r,0,Math.sin(i*agentTurn/72)*r)));ctx.stroke();};
  const important=o=>!lit||lit.has(o);
  // A computer always shows its front, a little from the side, and sways enough to look solid.
  function drawBody(c,b,p,ms,life){
    if(b.kind==='internet'){drawGlobe(c,b,p,ms);return;}
    const {turn,hues}=agentDevices[b.kind],r=b.r*p.s,k=b.r/30,on=important(b)?1:.45;
    const a=c.yaw+turn+.2*Math.sin(ms/6400+b.i*1.7),ca=Math.cos(a)*k,sa=Math.sin(a)*k;
    ctx.globalAlpha=on;glow(p.x,p.y,r*1.9,hues[1],b.live?.55:.18);
    ctx.globalAlpha=on*(b.live||b.wait?1:b.warm?.85:.62);
    agentWire(ctx,agentShapes(b.kind,b.make),([x,y,z])=>agentProject(c,b.x+x*ca+z*sa,b.y+y*k,b.z+z*ca-x*sa),
      {hues,px:k*p.s,live:b.live,life,top:p.y-r,low:p.y+r});
    ctx.globalAlpha=on;
    if(b.wait)ring(p.x,p.y,r+7+2*Math.sin(life/330),'#ffc575',2);
    ctx.globalAlpha=1;
  }
  // The internet: a globe of meridians and parallels that turns slowly.
  function drawGlobe(c,b,p,ms){
    const r=b.r*p.s,on=important(b)?1:.45,spin=ms/52000*agentTurn,[top,low]=agentDevices.internet.hues;
    ctx.globalAlpha=on;glow(p.x,p.y,r*2,low,.45);disc(p.x,p.y,r*.97,'rgba(9,14,52,.84)');ctx.lineWidth=1.3;
    const curve=at=>{
      const q=Array.from({length:41},(_,j)=>{const [x,y,z]=at(j*agentTurn/40);return agentProject(c,b.x+x*b.r,b.y+y*b.r,b.z+z*b.r);});
      for(const front of [false,true]){
        ctx.globalAlpha=on*(front?.9:.2);ctx.beginPath();
        q.forEach((m,j)=>{const n=q[j+1];if(n&&(m.near>p.near)===front){ctx.moveTo(m.x,m.y);ctx.lineTo(n.x,n.y);}});
        ctx.stroke();
      }
    };
    for(let i=0;i<5;i++){const a=spin+i*Math.PI/5;ctx.strokeStyle=i%2?top:'#a78bff';curve(t=>[Math.cos(t)*Math.cos(a),Math.sin(t),Math.cos(t)*Math.sin(a)]);}
    for(const y of [-.6,0,.6]){const e=Math.sqrt(1-y*y);ctx.strokeStyle='#5fb8ff';curve(t=>[Math.cos(t)*e,y,Math.sin(t)*e]);}
    ctx.globalAlpha=1;
  }
  // You: a ball wound of threads, with the number of things that wait on you.
  function drawYou(c,s,p,ms,life){
    const r=s.r*p.s,g=ctx.createRadialGradient(p.x-r*.3,p.y-r*.35,r*.1,p.x,p.y,r);
    glow(p.x,p.y,r*2.6,'#7d5cff',.5);
    g.addColorStop(0,'#2b3aa0');g.addColorStop(1,'#0b1038');disc(p.x,p.y,r*.94,g);
    for(let i=0;i<11;i++){
      // Each thread is a loop round the ball. The half at the back shows through.
      const y=1-2*(i+.5)/11,e=Math.sqrt(1-y*y),a=i*2.39996+ms/38000*agentTurn,n=[Math.cos(a)*e,y,Math.sin(a)*e];
      const l=Math.hypot(n[0],n[2])||1,u=[-n[2]/l,0,n[0]/l],v=[n[1]*u[2],n[2]*u[0]-n[0]*u[2],-n[1]*u[0]],mid=agentProject(c,0,0,0).near;
      const thread=Array.from({length:49},(_,j)=>{const w=j*agentTurn/48;return agentProject(c,...[0,1,2].map(q=>(u[q]*Math.cos(w)+v[q]*Math.sin(w))*s.r));});
      ctx.strokeStyle=['#8ff0ff','#ff9be6','#b99bff'][i%3];ctx.lineWidth=1.2;
      for(const front of [false,true]){
        ctx.globalAlpha=front?.8:.22;ctx.beginPath();
        thread.forEach((q,j)=>{const w=thread[j+1];if(w&&(q.near>mid)===front){ctx.moveTo(q.x,q.y);ctx.lineTo(w.x,w.y);}});
        ctx.stroke();
      }
    }
    ctx.globalAlpha=1;
    if(s.waiting)ring(p.x,p.y,r+7+2*Math.sin(life/330),'#ffc575',2.4);
    disc(p.x,p.y,r*.58,'rgba(9,13,46,.86)');
    ctx.textAlign='center';ctx.fillStyle=s.waiting?'#ffd79a':'#f4f7ff';ctx.font='700 '+Math.max(11,Math.round(r*(s.waiting?.82:.42)))+'px Geist,system-ui,sans-serif';
    ctx.fillText(s.waiting||'You',p.x,p.y+r*(s.waiting?.29:.15));
  }
  // The part of a firefly and its tail that is behind what it circles, or in front of it.
  const fly=(x,y,r,seed,life,front)=>{
    for(let i=16;i>=0;i--){
      const [u,v,z]=agentFirefly(seed,life-i*24),k=1-i/17;
      if(z>0!==front)continue;
      if(i)disc(x+u*r,y+v*r,.5+1.4*k,`rgba(214,255,110,${(k*k*.7).toFixed(3)})`);
      else{glow(x+u*r,y+v*r,12,'#dcff7a',.95);disc(x+u*r,y+v*r,2.4,'#fbffe6');}
    }
  };
  // A project: its icon and color in a dark lens. A firefly means work, a rim says anything else.
  function drawToken(t,p,life){
    const r=t.size,c=t.p.look.color,s=t.stuck?'#ff6b81':agentStageColors[t.p.stage],rest=t.p.stage==='done';
    ctx.globalAlpha=family?(t.family===family?1:.13):important(t.home)?(rest?.82:1):.3;
    if(!rest||t.family===family)glow(p.x,p.y,r*2.3,c,.55);
    if(t.running)fly(p.x,p.y,r+7,t.seed,life,false);
    disc(p.x,p.y,r,'#080c28');ring(p.x,p.y,r-1,c,2);stamp(agentTaskIcons[t.p.look.icon],c,p.x,p.y,r*1.25);
    if(!rest&&!t.running)ring(p.x,p.y,r+3.2+(t.waits||t.stuck?Math.sin(life/300):0),s,2);
    if(t.running)fly(p.x,p.y,r+7,t.seed,life,true);
    if(t.stuck||t.waits){
      disc(p.x+r*.85,p.y-r*.85,7.5,s);ctx.fillStyle='#0a0e2c';ctx.font='800 11px Geist,system-ui,sans-serif';ctx.textAlign='center';ctx.fillText(t.stuck?'!':'?',p.x+r*.85,p.y-r*.85+4);
    }
    ctx.globalAlpha=1;
  }
  // What a project wants you to decide some time: its icon, quieter than a project at work, and how many.
  function drawPile(g,p){
    const r=g.size,c=g.look.color;
    ctx.globalAlpha=family?(g.tag===family?1:.13):important(g.home)?.95:.3;
    glow(p.x,p.y,r*1.9,c,.28);disc(p.x,p.y,r,'#080c28');ring(p.x,p.y,r-.8,c+'b0',1.5);stamp(agentTaskIcons[g.look.icon],c,p.x,p.y,r*1.2);
    ctx.textAlign='center';
    if(g.list.length>1){
      disc(p.x+r*.85,p.y-r*.85,7,'#c9b8ff');ctx.fillStyle='#0a0e2c';ctx.font='800 10.5px Geist,system-ui,sans-serif';ctx.fillText(String(g.list.length),p.x+r*.85,p.y-r*.85+3.8);
    }
    ctx.globalAlpha=1;
  }
  // Their names, those in front first. One that would cover another marker or name is left out.
  function namePiles(piles,s){
    if(body!==''&&s<1.5)return;
    const taken=piles.map(g=>[g,g.p.x-g.size,g.p.y-g.size,g.size*2,g.size*2]);
    ctx.font='500 12px Geist,system-ui,sans-serif';ctx.lineWidth=4;ctx.lineJoin='round';ctx.textAlign='center';ctx.strokeStyle='rgba(6,8,28,.85)';
    for(const g of [...piles].sort((a,b)=>b.p.near-a.p.near)){
      const w=ctx.measureText(g.look.name).width+6,x=g.p.x,y=g.p.y+g.size+14;
      if(family&&g.tag!==family||taken.some(([o,l,t,a,b])=>o!==g&&x-w/2<l+a&&x+w/2>l&&y-11<t+b&&y+3>t))continue;
      taken.push([null,x-w/2,y-11,w,14]);ctx.globalAlpha=important(g.home)||family?1:.3;
      ctx.strokeText(g.look.name,x,y);ctx.fillStyle=g.look.color;ctx.fillText(g.look.name,x,y);
    }
    ctx.globalAlpha=1;
  }
  // A connection: solid for a cable, the thicker the faster, and dashed for Wi-Fi.
  function drawLink(c,l){
    const a=agentProject(c,l.a.x,l.a.y,l.a.z),b=agentProject(c,l.b.x,l.b.y,l.b.z),g=ctx.createLinearGradient(a.x,a.y,b.x,b.y),d=Math.hypot(b.x-a.x,b.y-a.y)||1;
    const cut=(p,q,r)=>({x:p.x+(q.x-p.x)*Math.min(.45,r/d),y:p.y+(q.y-p.y)*Math.min(.45,r/d)}),ends=[cut(a,b,l.a.r*a.s+4),cut(b,a,l.b.r*b.s+4)];
    const k=!lit||lit.has(l.a)&&lit.has(l.b)?1:.15,wide=l.wired?agentWide(l.mbps):1.6;
    g.addColorStop(0,'#8a68ff');g.addColorStop(1,l.color);ctx.strokeStyle=g;ctx.lineCap='round';line(ends);
    if(l.wired){ctx.globalAlpha=k*.22;ctx.lineWidth=wide+7;ctx.stroke();}
    else ctx.setLineDash(l.wired===false?[7,7]:[1.5,6]);
    ctx.globalAlpha=k*(l.wired==null?.6:.95);ctx.lineWidth=wide;ctx.stroke();ctx.setLineDash([]);ctx.globalAlpha=1;
  }
  function drawLeg(c,l,life){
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
      ctx.strokeStyle='#ffffff';ctx.globalAlpha=k*.85;ctx.lineWidth=2.8;ctx.setLineDash([.1,17]);ctx.lineDashOffset=-life/42%17.1;ctx.stroke();
    }
    ctx.setLineDash([]);
    // Which way it went.
    const i=Math.floor(seen.length*.62),q=seen[i],n=seen[Math.min(i+1,seen.length-1)],h=Math.atan2(n.y-q.y,n.x-q.x),e=l.past?5:7;
    ctx.globalAlpha=k*(l.past?.7:1);ctx.fillStyle=l.color;
    line([{x:q.x+Math.cos(h)*e,y:q.y+Math.sin(h)*e},{x:q.x+Math.cos(h+2.5)*e,y:q.y+Math.sin(h+2.5)*e},{x:q.x+Math.cos(h-2.5)*e,y:q.y+Math.sin(h-2.5)*e}]);ctx.fill();
    ctx.globalAlpha=1;
  }
  // What a label says: the computer, then only what is happening there or needs you. A quiet project has
  // its icon, and its name when it is pointed at.
  function words(b){
    const out=[[b.you?'You':b.name,'#f4f7ff','600 14.5px Geist,system-ui,sans-serif',18]],small='500 12px Geist,system-ui,sans-serif';
    if(scene.net)return out.concat((b.link?.lines||[]).map(t=>[t,b.link.color,small,15]));
    if(b.problems?.length)out.push([b.problems.length+(b.problems.length===1?' problem':' problems'),'#ff8da0',small,15]);
    const show=b.tasks.filter(t=>t.p.stage!=='done'||t.family===family);
    for(const t of show.slice(0,3))out.push([t.p.name+(t.stuck||t.waits?' needs you':''),t.p.look.color,small,15]);
    if(show.length>3)out.push(['+'+(show.length-3),'#aab8dc',small,15]);
    if(b.later)out.push([b.later+(b.later===1?' decision':' decisions'),'#c9b8ff',small,15]);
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
      if(b.you&&!b.tasks.length&&!b.later)continue;
      const text=words(b).map(([t,c,f,h])=>[fitted(t,f,max),c,f,h]);
      let w=0,h=0;
      for(const [t,,f,k] of text){ctx.font=f;w=Math.max(w,ctx.measureText(t).width);h+=k;}
      const r=b.r*p.s+(b.later?62*p.s:b.tasks.length?12:6),low=b.shown?.length?26:0,was=labels.get(b.key)||{side:0};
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
    focus(topic){family=topic?.family||'';body=topic?.body??null;lit=topic&&topic.body!==''&&scene?new Set(agentRelated(scene,topic)):null;},
    // The project whose route passes under a point, if any.
    route(x,y){
      let best=null,least=9;
      for(const l of scene?.legs||[])for(const p of l.seen||[]){const d=Math.hypot(p.x-x,p.y-y);if(d<least){least=d;best=l;}}
      return best?best.k:null;
    },
    // Two clocks. ms moves things about and slows down when the pointer is near, so that they can be read
    // and caught. life runs on, for what shows that work is going on.
    draw(c,ms,dt,life=ms){
      const q=canvas.width/scene.W,{W,H,grow}=scene;
      ctx.setTransform(q,0,0,q,0,0);ctx.clearRect(0,0,W,H);
      // Bearings from the centre, the orbits, and how far each computer is above or below their plane.
      ctx.lineWidth=1;ctx.globalAlpha=lit?.5:1;
      ctx.strokeStyle='rgba(110,150,255,.09)';ctx.beginPath();
      for(let i=0;i<24;i++){
        const a=i*agentTurn/24,p=agentProject(c,Math.cos(a)*(i%6?150:60),0,Math.sin(a)*(i%6?150:60)),e=agentProject(c,Math.cos(a)*400,0,Math.sin(a)*400);
        ctx.moveTo(p.x,p.y);ctx.lineTo(e.x,e.y);
      }
      ctx.stroke();
      for(const b of scene.bodies){
        const on=lit&&lit.has(b);
        if(!scene.net){ctx.strokeStyle=on?'rgba(150,200,255,.5)':'rgba(110,160,255,.2)';orbit(c,b.far);}
        const p=agentProject(c,b.x,b.y,b.z),e=agentProject(c,b.x,0,b.z);
        ctx.strokeStyle='rgba(150,200,255,.4)';ctx.setLineDash([2,3]);line([p,e]);ctx.stroke();ctx.setLineDash([]);
        ctx.beginPath();ctx.ellipse(e.x,e.y,5*e.s,5*e.s*Math.max(.15,Math.sin(c.pitch)),0,0,agentTurn);ctx.stroke();
      }
      ctx.globalAlpha=1;
      for(const l of scene.legs)if(l.past)drawLeg(c,l,life);
      for(const l of scene.legs)if(!l.past)drawLeg(c,l,life);
      for(const l of scene.links)drawLink(c,l);
      const items=[],spots=new Map();
      for(const b of [scene.you,...scene.bodies]){
        const p=agentProject(c,b.x,b.y,b.z);
        spots.set(b.key,{p,b});
        items.push({near:p.near,b,run:()=>b.you?drawYou(c,b,p,ms,life):drawBody(c,b,p,ms,life)});
        place(b.k,p.x,p.y,Math.max(14,b.r*p.s),2+Math.round((p.near+600)/10));
      }
      for(const t of scene.tokens){
        let at=agentTokenAt(t,ms);
        if(t.once){
          t.began??=ms;
          const u=(ms-t.began)/3200;
          if(u>=1)t.once=null;
          else{const e=u*u*(3-2*u),n=t.once.length;if(n)at=t.once[Math.min(n-1,Math.floor(e*n))];}
        }
        const p=agentProject(c,...at);
        t.size=Math.max(10,Math.min(16,(t.p.stage==='done'?10:12.5)*Math.sqrt(p.s*grow)));
        items.push({near:p.near,run:()=>drawToken(t,p,life)});
        const h=spots.get(t.home.key),hid=!t.flying&&h&&p.near<h.p.near&&Math.hypot(p.x-h.p.x,p.y-h.p.y)<t.home.r*h.p.s*.8;
        place(t.k,p.x,p.y,t.size+4,200+Math.round((p.near+600)/10),!hid);
      }
      for(const g of scene.piles){
        const p=agentProject(c,...g.at),h=spots.get('').p,hid=p.near<h.near&&Math.hypot(p.x-h.x,p.y-h.y)<g.home.r*h.s*.8;
        g.p=p;g.size=Math.max(9,Math.min(15,10.5*Math.sqrt(p.s*grow)));
        items.push({near:p.near,run:()=>drawPile(g,p)});
        place(g.k,p.x,p.y,g.size+4,200+Math.round((p.near+600)/10),!hid);
      }
      items.sort((m,n)=>m.near-n.near);
      for(const i of items)i.run();
      if(scene.piles.length)namePiles(scene.piles,spots.get('').p.s);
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
