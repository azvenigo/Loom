// The computers on the Synapse map, as 3D wireframes. Embedded in the page script before SynapseMap.h.
R"AGENTS(
const agentTurn=Math.PI*2;
// How large each kind is drawn, how far it is turned from facing you, and its two colors, top to bottom.
const agentDevices={
  desktop:{size:40,turn:.62,hues:['#8ff0ff','#4a6bff']},
  server:{size:38,turn:.5,hues:['#62f2d2','#3f7bff']},
  nas:{size:34,turn:.52,hues:['#e0ceff','#7079ff']},
  laptop:{size:40,turn:.42,hues:['#6fe3ff','#9a66ff']},
  phone:{size:30,turn:.5,hues:['#ffcf85','#ff5fb0']},
  router:{size:30,turn:.4,hues:['#4df0dc','#8a68ff']},
  satellite:{size:26,turn:.45,hues:['#4df0dc','#8a68ff']},
  internet:{size:28,turn:0,hues:['#8ff0ff','#6a5cff']},
  gadget:{size:17,turn:.5,hues:['#d5deff','#7f8fd0']},
  node:{size:17,turn:.5,hues:['#d5deff','#7f8fd0']}
};
const agentRgb=h=>[1,3,5].map(i=>parseInt(h.slice(i,i+2),16));

// THE SHAPES. Each is a set of prisms that fits a ball of radius 30: x is right, y is up and z comes out
// of its front. A prism is an outline seen from the front, counter-clockwise, with a depth. Marks lie on
// a face, in that face's own right and up: lines, fills, fans, lamps and words.
const agentShapes=(()=>{
  const circle=(u,v,r,k=r,n=20)=>Array.from({length:n},(_,i)=>[u+Math.cos(i*agentTurn/n)*r,v+Math.sin(i*agentTurn/n)*k]);
  const rect=(u,v,w,h)=>[[u-w/2,v-h/2],[u+w/2,v-h/2],[u+w/2,v+h/2],[u-w/2,v+h/2]];
  const round=(u,v,w,h,r,n=4)=>[[1,-1,-1],[1,1,0],[-1,1,1],[-1,-1,2]].flatMap(([x,y,q])=>Array.from({length:n+1},(_,i)=>{
    const a=(q+i/n)*Math.PI/2;
    return [u+x*(w/2-r)+Math.cos(a)*r,v+y*(h/2-r)+Math.sin(a)*r];
  }));
  // A smooth closed curve through its points.
  const smooth=p=>p.flatMap((b,i)=>{
    const a=p.at(i-1),c=p[(i+1)%p.length],d=p[(i+2)%p.length];
    return [0,.25,.5,.75].map(t=>[0,1].map(k=>.5*(2*b[k]+(c[k]-a[k])*t+(2*a[k]-5*b[k]+4*c[k]-d[k])*t*t+(3*b[k]-a[k]-3*c[k]+d[k])*t*t*t)));
  });
  const both=p=>[...p,...p.slice().reverse().map(([u,v])=>[-u,v])];
  const line=(...p)=>({p,open:true}),shut=(p,o)=>({p,...o}),fill=(p,color,o)=>({p,fill:color,edge:false,...o});
  const rows=(n,from,step,make)=>Array.from({length:n},(_,i)=>({...make(from+i*step,i),fine:true}));
  const prism=(outline,[x,y,z],depth,{soft=false,under=false,place=p=>p,marks={}}={})=>{
    const n=outline.length,at=p=>place([p[0]+x,p[1]+y,p[2]+z]),each=outline.map((_,i)=>i),us=outline.map(p=>p[0]),vs=outline.map(p=>p[1]);
    const w=Math.max(...us)-Math.min(...us),h=Math.max(...vs)-Math.min(...vs);
    const frames={front:(u,v)=>[u,v,depth/2],left:(u,v)=>[-w/2,v,u],right:(u,v)=>[w/2,v,-u],top:(u,v)=>[u,h/2,-v]};
    return {
      v:[...outline.map(([a,b])=>at([a,b,depth/2])),...outline.map(([a,b])=>at([a,b,-depth/2]))],mid:at([0,0,0]),under,
      faces:[{c:each,name:'front'},{c:each.map(i=>2*n-1-i),name:'back'},
        ...each.map(i=>({c:[i,n+i,n+(i+1)%n,(i+1)%n],name:n===4?['bottom','right','top','left'][i]:'side'}))],
      // An edge, and the two faces that meet there.
      edges:each.flatMap(i=>[[i,(i+1)%n,0,2+i],[n+i,n+(i+1)%n,1,2+i],[i,n+i,2+i,2+(i+n-1)%n,soft]]),
      marks:Object.entries(marks).flatMap(([name,list])=>list.map(m=>({...m,name,at:(u,v)=>at(frames[name](u,v))})))
    };
  };
  const box=(w,h,d,at,o)=>prism(rect(0,0,w,h),at,d,o);
  const tux=[
    fill(smooth([[7.6,3.6],[11.4,-1.5],[13.6,-6.8],[12.2,-9.4],[9.6,-7.4],[8.4,-3]]),'#0a1030',{edge:'#e6f0ff'}),
    fill(smooth([[-7.6,3.6],[-8.4,-3],[-9.6,-7.4],[-12.2,-9.4],[-13.6,-6.8],[-11.4,-1.5]]),'#0a1030',{edge:'#e6f0ff'}),
    fill(smooth(both([[0,17.4],[4,16.3],[6.2,12.8],[6.1,8.6],[7.6,4],[10.2,-1.6],[10.9,-7.4],[9,-12.4],[4.8,-15.2]])),'#0a1030',{edge:'#e6f0ff'}),
    fill(smooth(both([[0,5.2],[4,3.4],[6.8,-2.2],[7.4,-7.6],[5.2,-12.6],[1.6,-14.4]])),'#f2f7ff'),
    ...[-1,1].flatMap(s=>[fill(smooth([[2,-14.6],[4.4,-11.4],[8,-11],[11.8,-13.4],[12,-16],[6.6,-17.6],[2.8,-16.8]].map(([u,v])=>[s*u,v])),'#ffb12e'),
      fill(circle(s*2.3,11.2,1.9,2.6),'#f2f7ff'),fill(circle(s*1.8,10.8,.9,1.3),'#0a1030')]),
    fill(smooth([[0,9.4],[3.6,7.4],[0,4.6],[-3.6,7.4]]),'#ffb12e')
  ];
  const panes=[[-1,1],[1,1],[-1,-1],[1,-1]].map(([x,y])=>fill(rect(x*7.6,y*7.6,14,14),'#39c5ff',{glow:true}));
  const small=(list,k)=>list.map(m=>({...m,p:m.p.map(q=>q.map(n=>n*k))})),logo={linux:small(tux,.4),windows:small(panes,.4)};
  const fan=(u,v,r,o)=>({fan:[u,v,r],...o}),lamp=(u,v,r,color,seed=0)=>({lamp:[u,v],r,color,seed}),word=(text,u,v,h,o)=>({text,at0:[u,v],h,...o});
  const make={
    // A full tower. Its left side is glass: board, cooler, memory and graphics card show behind it.
    desktop:()=>[
      box(16,2.4,8,[0,-20.4,-12],{under:true}),box(16,2.4,8,[0,-20.4,12],{under:true}),
      box(17.5,40.5,39,[0,1,0],{marks:{
        left:[shut(round(0,0,35.5,37,1.6),{fill:'#7fdcff',thin:.1}),line([-17.5,-10],[17.5,-10]),
          shut(rect(-4.5,4.6,20,25),{soft:.5}),fan(-4.6,9,5.4,{color:'#8ff0ff'}),shut(round(-4.6,9,12.6,12.6,1),{soft:.7}),
          ...[4.6,6.1,7.6].map(u=>({...line([u,3.4],[u,15]),color:'#ffa34a',fine:true})),
          shut(rect(-2.6,-3.6,25,5.6),{fill:'#4a6bff',thin:.35}),{...line([-13.4,-1.9],[8.2,-1.9]),color:'#ffa34a',glow:true},
          ...[11.8,.4].map(v=>({...shut(rect(15.2,v,2.6,10.4),{soft:.7}),fine:true})),
          lamp(13,-14.2,1,'#58f2c8')],
        front:[...[12.4,0,-12.4].map(v=>fan(0,v,5.7,{soft:.75})),...[-7,7].map(u=>({...line([u,-18],[u,18]),color:'#ff9a3d',glow:true}))],
        top:[...rows(6,-10,4,v=>line([-5.5,v],[5.5,v])),lamp(0,-16.6,1.1,'#8ff0ff')]
      }})],
    // A blade lying flat, as it does in a rack, with the mark of its system on the lid.
    server:({os})=>[
      box(46,8,34,[0,0,0],{marks:{
        top:[shut(round(0,0,42.5,30.5,2),{soft:.55}),...(logo[os]||rows(5,-6.8,3.4,v=>line([-9,v],[9,v])).map(m=>({...m,fine:false}))),
          ...rows(4,-9,6,v=>line([-19,v],[-14.5,v])),...rows(4,-9,6,v=>line([14.5,v],[19,v]))],
        front:[shut(rect(-20.4,0,3.2,5)),shut(rect(20.4,0,3.2,5)),shut(rect(-13.2,0,8.6,5.2)),shut(rect(-3.6,0,8.6,5.2)),
          lamp(-10.4,0,.8,'#58f2c8',1),lamp(-.8,0,.8,'#6adfff',2),lamp(3.8,0,.8,'#58f2c8',3),...rows(6,7,1.9,u=>line([u,-2.4],[u,2.4]))],
        right:rows(5,-12,6,u=>line([u,-2.4],[u,2.4]))
      }})],
    // Four drives behind four upright doors, and a strip of lamps beside them.
    nas:({maker,model})=>[
      box(36,30,39,[0,0,0],{marks:{
        front:[...[0,1,2,3].flatMap(i=>[shut(round(-13+i*6.7,.6,5.9,24.6,.7)),line([-14.4+i*6.7,-8.4],[-11.6+i*6.7,-8.4]),{...line([-13+i*6.7,-6.6],[-13+i*6.7,8]),soft:.4,fine:true},lamp(-13+i*6.7,10.4,.75,'#58f2c8',i+1)]),
          line([11.2,-15],[11.2,15]),lamp(14.6,6.4,.9,'#58f2c8',6),lamp(14.6,3.2,.9,'#6adfff',7),shut(circle(14.6,-3,1.9,1.9,14)),shut(rect(14.6,-10,1.7,4.6)),
          ...(model?[word(model,14.6,11.6,2.1,{fine:true})]:[])],
        left:maker?[word(maker,0,0,8.4)]:rows(6,-10,4,v=>line([-14,v],[14,v])),
        top:[]
      }})],
    // It lies on its back, its far end raised 15 degrees from flat.
    phone:()=>{
      const tilt=Math.PI/12,place=([x,y,z])=>[x,y*Math.sin(tilt)+z*Math.cos(tilt),z*Math.sin(tilt)-y*Math.cos(tilt)];
      return [box(.8,6,1.3,[-13.7,11,0],{place}),box(.8,6,1.3,[-13.7,3.6,0],{place}),box(.8,9,1.3,[13.7,7,0],{place}),
      prism(round(0,0,27,55,5.4),[0,0,0],3.4,{place,soft:true,marks:{front:[
        shut(round(0,0,24.2,52.2,4.2),{fill:'#ff5fb0',thin:.16}),fill(round(0,22,8,2.5,1.24),'#060818',{edge:'#ffcf85'}),
        ...[0,1,2,3].flatMap(j=>[0,1,2,3].map(i=>({...shut(round(-8.4+i*5.6,14.6-j*6.6,4,4,1.1,2),{fill:['#ffcf85','#ff8fcb','#8ff0ff','#b99bff'][(i+j*3)%4],thin:.5}),fine:true}))),
        shut(round(0,-19,21,6.6,2.4,3),{soft:.5}),line([-4.4,-24.4],[4.4,-24.4])]}})];
    },
    // The lid leans back from a hinge a little in front of the rear edge.
    laptop:({maker})=>{
      const lean=.24,hinge=-10.5,floor=-13,lid=([x,y,z])=>[x,floor+1.3+y*Math.cos(lean)+z*Math.sin(lean),hinge-y*Math.sin(lean)+z*Math.cos(lean)];
      return [
        prism(round(0,0,48,31,1.6,2),[0,15.7,0],1.5,{place:lid,soft:true,marks:{front:[
          shut(rect(0,.4,45,27),{fill:'#6fe3ff',thin:.12}),
          ...[14,22,9,18,25,12].map((w,i)=>({...line([-19.6+(i%3)*2.4,10-i*3.6],[-19.6+(i%3)*2.4+w,10-i*3.6]),color:['#8ff0ff','#c3a2ff','#62f2d2'][i%3],fine:true})),
          lamp(-19.4,-11.4,.8,'#62f2d2',1),...(maker?[word(maker,16.6,-14.35,1.5,{fine:true})]:[])]}}),
        box(48,2.6,34,[0,floor,1.5],{marks:{top:[
          shut(rect(0,3,43,13)),...rows(4,-.9,2.6,v=>line([-21.5,v],[21.5,v])),...rows(13,-18.2,3.05,u=>line([u,-3.5],[u,9.5])),shut(round(-2,-10.4,14,8,.8,2))]}})];
    },
    router:({maker})=>[
      ...[-16,-6,6,16].map(x=>box(1.5,25,1.5,[x,5.5,-10])),
      box(42,9,25,[0,-11.5,0],{marks:{front:[...[-14,-10,-6,-2].map((u,i)=>lamp(u,0,.95,i?'#6adfff':'#58f2c8',i+1)),line([4,0],[17,0])],
        top:[shut(round(0,0,32,16,3,3),{soft:.5}),...(maker?[word(maker,0,0,5)]:rows(3,-4,4,v=>line([-10,v],[10,v])))]}})],
    satellite:({maker})=>[
      prism(round(0,0,25,46,6,4),[0,0,0],17,{soft:true,marks:{front:[shut(round(0,1.5,17,35,4,3),{soft:.5}),lamp(0,-19.4,1.1,'#58f2c8',1),
        ...[3.4,6.4,9.4].map(r=>line(...Array.from({length:9},(_,i)=>{const a=Math.PI*(.25+i/16);return [Math.cos(a)*r,1+Math.sin(a)*r];}))),
        lamp(0,1,1,'#6adfff'),...(maker?[word(maker,0,-10.5,2.8,{fine:true})]:[])]}})],
    gadget:()=>[
      box(42,22,34,[0,0,0],{marks:{front:[shut(rect(6,0,20,9)),lamp(-13,0,2.2,'#58f2c8',1)],top:[line([-14,0],[14,0]),line([-14,6],[14,6]),line([-14,-6],[14,-6])]}})]
  };
  make.node=make.gadget;
  const kept=new Map();
  return (kind,{os='',maker='',model=''}={})=>{
    const id=[kind,os,maker,model].join('|');
    if(!kept.has(id))kept.set(id,(make[kind]||make.node)({os,maker,model}));
    return kept.get(id);
  };
})();

// DRAWING ONE. put places a corner on the canvas. px is pixels per unit of the shape, which decides how
// much detail is worth drawing. Fans turn and lamps blink only while an agent is at work there.
function agentWire(ctx,parts,put,{hues,px,live=false,life=0,top=0,low=1}){
  const seen=put,ink=ctx.createLinearGradient(0,top,0,low),fine=px>.85,wide=Math.max(1,Math.min(2.4,.75+px*.42));
  ink.addColorStop(0,hues[0]);ink.addColorStop(1,hues[1]);
  const tint=(color,a)=>{const [r,g,b]=agentRgb(color);return `rgba(${r},${g},${b},${a})`;},base=ctx.globalAlpha;
  const path=(points,open)=>{ctx.beginPath();points.forEach((p,i)=>i?ctx.lineTo(p.x,p.y):ctx.moveTo(p.x,p.y));if(!open)ctx.closePath();};
  // Seen from outside, a face runs counter-clockwise, which is a negative area with y down.
  const faces=q=>{let s=0;for(let i=0;i<q.length;i++){const a=q[i],b=q[(i+1)%q.length];s+=a.x*b.y-b.x*a.y;}return s<0;};
  const spot=(p,r,color)=>{
    if(live){const g=ctx.createRadialGradient(p.x,p.y,0,p.x,p.y,r*3.4);g.addColorStop(0,tint(color,.75));g.addColorStop(1,tint(color,0));ctx.fillStyle=g;ctx.beginPath();ctx.arc(p.x,p.y,r*3.4,0,agentTurn);ctx.fill();}
    ctx.fillStyle=color;ctx.beginPath();ctx.arc(p.x,p.y,r,0,agentTurn);ctx.fill();
  };
  const mark=m=>{
    if(m.fine&&!fine)return;
    const at=(u,v)=>seen(m.at(u,v)),k=m.soft||1;
    ctx.globalAlpha=base*k;ctx.strokeStyle=m.color||ink;ctx.lineWidth=wide*(m.fine?.6:.8);
    if(m.fan){
      const [u,v,r]=m.fan,turn=live?life/210:.4;
      path(Array.from({length:20},(_,i)=>at(u+Math.cos(i*agentTurn/20)*r,v+Math.sin(i*agentTurn/20)*r)));ctx.stroke();
      ctx.beginPath();
      for(let i=0;i<7;i++)for(let j=0;j<4;j++){
        const a=turn+i*agentTurn/7+j*.26,d=r*(.2+j*.23),p=at(u+Math.cos(a)*d,v+Math.sin(a)*d);
        if(j)ctx.lineTo(p.x,p.y);else ctx.moveTo(p.x,p.y);
      }
      ctx.globalAlpha=base*k*.8;ctx.lineWidth=wide*.6;ctx.stroke();
    }else if(m.lamp){
      const lit=!live||Math.sin(life/(90+m.seed*37)+m.seed*2)>-.45;
      ctx.globalAlpha=base*(lit?1:.25);spot(at(...m.lamp),Math.max(.9,m.r*px),m.color);
    }else if(m.text){
      if(m.h*px<4.5)return;
      // The words lie in the face: its right and up, as they are seen here.
      const o=at(...m.at0),r=at(m.at0[0]+1,m.at0[1]),u=at(m.at0[0],m.at0[1]+1),n=40;
      ctx.save();
      ctx.transform((r.x-o.x)*m.h/n,(r.y-o.y)*m.h/n,-(u.x-o.x)*m.h/n,-(u.y-o.y)*m.h/n,o.x,o.y);
      ctx.font='600 '+n+'px Geist,system-ui,sans-serif';ctx.textAlign='center';ctx.fillStyle=m.color||hues[0];ctx.fillText(m.text,0,n*.34);
      ctx.restore();
    }else{
      path(m.p.map(p=>at(...p)),m.open);
      if(m.fill){ctx.globalAlpha=base*(m.thin||1);ctx.fillStyle=m.fill;ctx.fill();ctx.globalAlpha=base*k;}
      if(m.glow&&live){ctx.strokeStyle=m.color||m.fill;ctx.globalAlpha=base*.3;ctx.lineWidth=wide*3.4;ctx.stroke();ctx.globalAlpha=base;ctx.lineWidth=wide*.9;}
      if(m.edge!==false){ctx.strokeStyle=m.edge||m.color||ink;ctx.stroke();}
    }
  };
  ctx.lineJoin=ctx.lineCap='round';
  for(const part of parts.map(q=>({q,near:q.under?-1e9:seen(q.mid).near})).sort((a,b)=>a.near-b.near).map(o=>o.q)){
    const v=part.v.map(seen),to=part.faces.map(f=>faces(f.c.map(i=>v[i])));
    part.faces.forEach((f,i)=>{
      if(!to[i])return;
      path(f.c.map(n=>v[n]));
      ctx.globalAlpha=base*.86;ctx.fillStyle='#0b1238';ctx.fill();
      ctx.globalAlpha=base*(f.name==='top'?.26:f.name==='front'?.15:.09);ctx.fillStyle=ink;ctx.fill();
    });
    // The far edges show through faintly, which is what makes it a wireframe.
    for(const on of [false,true]){
      ctx.beginPath();
      for(const [a,b,f,g,soft] of part.edges)if((to[f]||to[g])===on&&!(soft&&to[f]===to[g])){ctx.moveTo(v[a].x,v[a].y);ctx.lineTo(v[b].x,v[b].y);}
      ctx.globalAlpha=base*(on?1:.2);ctx.strokeStyle=ink;ctx.lineWidth=on?wide:wide*.6;ctx.stroke();
      if(!on)for(const m of part.marks)if(to[part.faces.findIndex(f=>f.name===m.name)])mark(m);
    }
  }
  ctx.globalAlpha=base;
}
)AGENTS"
