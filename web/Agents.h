// Embedded in the dashboard script, alongside the other view functions.
R"AGENTS(
let stopAgents=null;
const agentPrefs={minutes:60,preview:false,sound:false};
const agentColors=['#59e6ff','#b497ff','#50e6b2','#ffad77','#ef8fcd','#7eabff'];
const agentVerbs={write:'Wrote jot',notify:'Queued for Jot mobile',reply:'Mobile reply',seen:'Dismissed on mobile',
  ask:'Needs input in Loom',answer:'Answered in Loom',homeReply:'Loom reply',handoff:'Handed off',claim:'Claimed reply',done:'Completed TODO',read:'Read',
  start:'Started',pulse:'Working',finish:'Finished',fail:'Failed',message:'Message',question:'Asked on device',
  deviceAnswer:'Reply saved',answered:'Answer acknowledged',triage:'Triage run',error:'Triage failed',working:'Processing jots'};
function agentColor(device){
  if(device.toLowerCase()==='jot mobile')return '#ffc575';
  let index=0;
  for(const ch of device.toLowerCase())index=(index*31+ch.codePointAt(0))>>>0;
  return agentColors[index%agentColors.length];
}
function agentDuration(ms){
  if(ms<1000)return Math.max(0,Math.round(ms))+'ms';
  const s=Math.floor(ms/1000),m=Math.floor(s/60),h=Math.floor(m/60);
  return h>=24?Math.floor(h/24)+'d '+h%24+'h':h?h+'h '+m%60+'m':m?m+'m '+s%60+'s':s+'s';
}
function agentAge(now,t){return now-t<1000?'now':agentDuration(now-t)+' ago';}
function agentTime(t){return new Date(t).toTimeString().slice(0,8);}
// A thread's latest "agent (host):" entry, which is what the phone shows of a message.
function agentMessage(text){
  const blocks=(text||'').split(/\n\s*\n/).map(b=>b.trim()).filter(Boolean);
  for(let i=blocks.length-1;i>=0;i--){
    const m=blocks[i].match(/^agent \([^)\n]{1,40}\):\s*/);
    if(m)return blocks[i].slice(m[0].length);
  }
  return '';
}
// Agents end a message that asks nothing of the user with "Nothing needed." (jotdispatch's prompt).
function agentFyi(message){return /nothing needed\.?\s*$/i.test(message||'');}
function agentKey(e){return JSON.stringify([e.agent.toLowerCase(),e.device.toLowerCase()]);}
// Resolve only labelled rows in the inventory. An abbreviated final octet needs a
// matching LAN prefix, never guess a hostname from the last octet alone.
function agentHosts(inventory,origin,host,entries=[]){
  const hosts=new Map();
  let ip='';
  try{ip=new URL(origin).hostname;}catch{}
  const prefix=ip.match(/^(?!127\.)(\d+\.\d+\.\d+\.)\d+$/)?.[1];
  for(const row of inventory.split('\n')){
    const m=row.match(/^\|\s*\**([\w.-]+)\**\s*\|\s*((?:\d+\.\d+\.\d+)?\.\d+)\s*\|/);
    if(!m)continue;
    if(!m[2].startsWith('.'))hosts.set(m[2],m[1]);
    else if(prefix)hosts.set(prefix+m[2].slice(1),m[1]);
  }
  for(const {rule,note} of entries)
    if(!hosts.has(rule)&&/^[\w.-]+$/.test(note||''))hosts.set(rule,note);
  const local=hosts.get(ip)||host?.toLowerCase()||'Loom host';
  if(ip)hosts.set(ip,local);
  for(const key of ['127.0.0.1','::1','Loom host'])hosts.set(key,local);
  return hosts;
}
function agentEvent(raw,hosts=new Map()){
  const e={...raw,t:raw.at/1000};
  const device=e.device||e.origin?.replace(/^::ffff:/,'')||(/^loom-/.test(e.agent)?'Loom host':'Unknown device');
  e.device=hosts.get(device)||device;
  if(e.to_device)e.to_device=hosts.get(e.to_device)||e.to_device;
  if(e.kind==='reply'||e.kind==='seen'){e.agent='You';e.device='Jot mobile';}
  else if(e.kind==='claim'){e.agent='Dispatcher';}
  else if(e.agent==='user'||e.kind==='homeReply'||e.kind==='answer')e.agent='You';
  e.key=agentKey(e);
  return e;
}

// Process the whole retained window before applying the display range. A task can start
// before the left edge, and a reply can land after a long wait.
function agentModel(raw,now,minutes,pending,hosts=new Map(),answers=[],threadJots=[],todos=[]){
  const replies=new Map(answers.map(j=>[j.name,j]));
  const answered=[];
  for(const q of raw){
    const j=q.kind==='question'&&q.reply_name&&replies.get(q.reply_name);
    if(j)answered.push({at:j.id,kind:'deviceAnswer',id:j.id,agent:'You',origin:j.origin||'',
      project:q.project,to:q.agent,to_device:q.device,response:Math.max(0,(j.id-q.at)/1000),
      summary:'Replied to '+q.agent+' · '+(q.summary||q.task)});
  }
  // Clocks can repeat a timestamp. Both server cursors count up, while polls arrive newest first.
  const events=raw.concat(answered).map(e=>agentEvent(e,hosts)).sort((a,b)=>a.t-b.t||
    (a.serial||0)-(b.serial||0)||(a.seq||0)-(b.seq||0));
  const nodes=new Map(),tasks=new Map(),questions=new Map(),writers=new Map(),captions=new Map(),sent=new Map();
  const since=now-minutes*60000,rows=[],bands=[],transfers=new Map(),released=new Set();
  const projects=new Map(),latest=new Map();
  const runKey=(key,task)=>JSON.stringify([key,task]);
  const node=e=>{
    if(!nodes.has(e.key))nodes.set(e.key,{key:e.key,agent:e.agent,device:e.device,rows:[],active:[],waiting:[],received:[],incoming:[]});
    return nodes.get(e.key);
  };
  const phone={agent:'You',device:'Jot mobile'};
  phone.key=agentKey(phone);
  for(const e of events){
    const k=e.kind;
    if(e.id&&e.project)projects.set(e.id,e.project);
    e.project=e.project||projects.get(e.id);
    if(k==='claim'&&captions.has(e.id))e.summary=captions.get(e.id);
    if(e.id&&e.seq&&e.summary)captions.set(e.id,e.summary);
    const task=runKey(e.key,e.task);
    if(e.task){
      const incoming=transfers.get(task);
      // Reports in flight from a former owner can't take the task back.
      if(released.has(task)&&!incoming&&['pulse','finish','fail','handoff'].includes(k))continue;
      if(k==='start'||k==='working'||k==='pulse'&&incoming){
        e.project=e.project||incoming?.project;
        e.summary=e.summary||incoming?.summary;
        e.id=e.id||incoming?.id;
        transfers.delete(task);
        released.delete(task);
        tasks.set(task,{start:e,last:e});
      }
      const run=tasks.get(task);
      e.project=e.project||run?.last.project||incoming?.project;
      if(k==='question')e.taskLabel=run?.last.summary;
      if(k==='handoff'||k==='pulse')e.id=e.id||run?.last.id;
      e.summary=e.summary||run?.last.summary||captions.get(e.id)||incoming?.summary||e.task;
      if(k==='pulse'){
        if(run)run.last=e;
        else tasks.set(task,{last:e});
        continue;
      }
      if(k==='question'){
        if(replies.has(e.reply_name))questions.delete(task);
        else questions.set(task,e);
      }
      if(k==='answered'&&questions.has(task))e.response=e.t-questions.get(task).t;
      if(k==='answered'||k==='finish'||k==='fail'||k==='handoff')questions.delete(task);
      if(k==='finish'||k==='fail'||k==='handoff'){
        if(run?.start){
          e.duration=e.t-run.start.t;
          bands.push({key:e.key,from:run.start.t,to:e.t});
        }
        tasks.delete(task);
        transfers.delete(task);
        released.add(task);
        if(k==='handoff'){
          const target={...e,agent:e.to,device:e.to_device,from:e.device,origin:null};
          e.targetKey=target.key=agentKey(target);
          const destination=runKey(target.key,target.task);
          if(!tasks.has(destination))transfers.set(destination,target);
        }
      }
    }
    if(e.id&&['notify','ask','reply','answer','seen','homeReply'].includes(k))latest.set(e.id,e);
    if(e.duration_us!=null)e.duration=e.duration_us/1000;
    if(k==='notify'||k==='ask')sent.set(e.id,e);
    if((k==='answer'&&sent.get(e.id)?.kind==='ask')||
       (['reply','homeReply','seen'].includes(k)&&sent.get(e.id)?.kind==='notify')){
      e.response=e.t-sent.get(e.id).t;
      sent.delete(e.id);
    }
    if(e.id&&e.seq&&['write','notify','ask','done'].includes(k)&&e.agent!=='You'){
      const prev=writers.get(e.id);
      if(prev&&prev.key!==e.key){e.shared=prev;e.interval=e.t-prev.t;}
      writers.set(e.id,e);
    }
    if(e.t<since)continue;
    const n=node(e);
    if(k==='notify'){
      e.targetKey=phone.key;
      node(phone).received.unshift(e);
    }
    n.rows.unshift(e);
    rows.push(e);
  }
  for(const {start,last} of tasks.values()){
    if(last.kind!=='working'&&now-last.t>90000)continue;
    const n=node(last);
    n.active.push({...last,started:start?.t});
    if(start)bands.push({key:last.key,from:start.t,to:now});
  }
  for(const transfer of transfers.values()){
    const n=node(transfer);
    n.incoming.unshift(transfer);
    if(transfer.t>=since)n.received.unshift(transfer);
  }
  const inbox=[];
  for(const j of pending){
    const k=j.tags.includes('notify')?'notify':'ask';
    const original=latest.get(j.id);
    const e=original?.kind===k?original:agentEvent({agent:j.editor||'user',origin:j.origin,id:j.id,at:j.updated||j.id,kind:k},hosts);
    const linked=[...questions.values()].find(q=>q.id===j.id);
    const said=k==='notify'?agentMessage(j.text):'';
    inbox.push({...e,...(linked||{}),kind:k,jot:j,revision:j.updated||j.id,fyi:agentFyi(said),
      project:linked?.project||e.project||j.tags.find(t=>t.startsWith('project:'))?.slice(8),
      summary:said||linked?.summary||e.summary||j.summary||j.name||j.snippet||'Open jot'});
  }
  for(const q of questions.values()){
    const last=latest.get(q.id);
    if(q.id&&(inbox.some(e=>e.id===q.id)||last&&last.t>=q.t&&['reply','homeReply','answer','seen'].includes(last.kind)))continue;
    inbox.push(q);
  }
  // FYI messages sit below what actually needs the user and don't make an agent read as waiting.
  inbox.sort((a,b)=>!!a.fyi-!!b.fyi||b.t-a.t);
  for(const e of inbox)if(!e.fyi)node(e).waiting.push(e);
  // A stuck task needs the user even when no agent asked anything: say so up top.
  const threads=agentThreads(events,threadJots,todos,now);
  inbox.unshift(...threads.filter(th=>th.stuck&&!inbox.some(e=>e.id===th.id)).map(th=>
    ({kind:'stuck',id:th.id,t:th.t,agent:'Loom',device:th.holder||'',thread:th,summary:th.stuck,taskLabel:th.title})));
  const list=[...nodes.values()];
  for(const n of list){
    n.latest=n.active.at(-1)||n.incoming[0]||n.waiting[0]||[n.rows[0],n.received[0]].filter(Boolean).sort((a,b)=>b.t-a.t)[0];
    n.rank=n.active.length?3:n.incoming.length?2:n.waiting.length?1:0;
  }
  list.sort((a,b)=>b.rank-a.rank||b.latest.t-a.latest.t);
  for(const e of rows){
    if(e.to&&!e.targetKey){
      const targets=list.filter(n=>n.agent.toLowerCase()===e.to.toLowerCase()&&
        (!e.to_device||e.to_device.toLowerCase()===n.device.toLowerCase()));
      if(targets.length===1)e.targetKey=targets[0].key;
    }
  }
  const devices=new Map();
  for(const n of list){
    const key=n.device.toLowerCase();
    if(!devices.has(key))devices.set(key,{device:n.device,members:[],color:agentColor(key)});
    const d=devices.get(key);
    d.members.push(n);
    n.color=d.color;
  }
  return {list,nodes,devices:[...devices.values()],rows:rows.reverse(),bands,inbox,since,threads};
}

// One entry per conversation jot: who holds it now, the hops it took, and whether it is stuck.
// The feed gives the history (replies, runs, messages); the jot's current tags win over it, and
// an open todo that links back to the jot is work passed on to some other agent.
const agentStages={running:'Running',queued:'Queued',handoff:'Handed off',yours:'Your turn',read:'Your turn',
  passed:'Passed on',saved:'Not sent',stalled:'Stalled',failed:'Failed',done:'Done'};
function agentThreads(events,jots=[],todos=[],now=Date.now()){
  const byId=new Map(),info=new Map(jots.map(j=>[j.id,j]));
  for(const e of events){
    if(!e.id||!['notify','reply','homeReply','claim','seen','start','pulse','finish','fail','handoff'].includes(e.kind))continue;
    if(!byId.has(e.id))byId.set(e.id,[]);
    byId.get(e.id).push(e);
  }
  for(const j of jots)if(!byId.has(j.id))byId.set(j.id,[]);
  const threads=[];
  for(const [id,list] of byId){
    const j=info.get(id),tags=j?.tags||[];
    // Lone runs and claims are someone else's bookkeeping; a task has a message or a reply.
    if(!j&&!list.some(e=>['notify','reply','homeReply'].includes(e.kind)))continue;
    list.sort((a,b)=>a.t-b.t);
    const trail=[];
    const hop=(who,t)=>{if(who&&trail.at(-1)?.who!==who)trail.push({who,t});};
    let stage='',holder='',asked='',said='',from='',t=j?.id/1000||0,pulse=0,title='',replyAt=0,ran=false;
    for(const e of list){
      t=Math.max(t,e.t);
      const k=e.kind;
      if(k==='reply'||k==='homeReply'){asked=e.summary||asked;stage=k==='reply'?'queued':'saved';holder='You';hop('You',e.t);replyAt=e.t;ran=false;}
      else if(k==='claim'){title=e.summary||title;if(stage==='saved'||stage==='queued')stage='queued';}
      else if(k==='start'||k==='pulse'){
        pulse=e.t;
        if(stage!=='running'||holder!==e.device){stage='running';holder=e.device;hop(e.device,e.t);}
        ran=true;
      }
      else if(k==='finish'||k==='fail'){stage=k==='fail'?'failed':'done';holder=e.device;ran=true;}
      else if(k==='handoff'){stage='handoff';holder=e.to_device||e.to||'';hop(holder,e.t);}
      else if(k==='notify'){
        // A restart forgets the run reports, so the message itself says who had the task.
        if(!ran&&e.device&&e.device!=='Unknown device')hop(e.device,e.t);
        said=e.summary||said;from=e.device;stage=agentFyi(said)?'done':'yours';holder='You';hop('You',e.t);ran=false;
      }
      else if(k==='seen'&&stage==='yours')stage='read';
    }
    const fyi=agentFyi(said);
    if(j){
      // Current tags are the truth; the feed only says how the task got there.
      if(tags.includes('agent:working'))stage=now-pulse<180000?'running':'stalled';
      else if(tags.includes('replied'))stage=tags.includes('reply:loom')?'saved':'queued';
      else if(tags.includes('notify'))stage=fyi?'done':'yours';
      else if(tags.includes('notify:seen'))stage=fyi?'done':'read';
    }
    if(stage==='running'&&now-pulse>180000)stage='stalled';
    const child=todos.filter(c=>(c.links||[]).includes(id)&&(c.tags||[]).includes('todo')&&!c.tags.includes('status:done')&&c.id/1000>=replyAt)
      .sort((a,b)=>b.id-a.id)[0];
    if(child&&['yours','read','done'].includes(stage)){stage='passed';holder='todo';hop('Todo',child.id/1000);t=Math.max(t,child.id/1000);}
    if(!stage)continue;
    const age=now-t;
    const stuck=stage==='saved'?'Your reply is saved in Loom only. Agents start from Jot replies, so send it from Jot.':
      stage==='queued'&&age>6*3600000?'Never picked up. The dispatcher skips replies older than 6 hours; reply again from Jot.':
      stage==='queued'&&age>600000?'Waiting '+agentDuration(age)+' for the dispatcher. It may be at its hourly cap or not running.':
      stage==='stalled'?'The run on '+holder+' stopped reporting.':
      stage==='failed'?'The run on '+holder+' failed.':
      stage==='passed'&&age>1800000?'Left as a todo ('+(child.summary||child.name)+'). Nothing picks those up; reply in Jot to hand it on.':'';
    threads.push({id,stage,holder,asked,said,from,t,trail,fyi,stuck,child:child||null,
      title:j?.summary||j?.name||title||asked||'Jot '+id,open:stage!=='done'});
  }
  const order=['saved','stalled','failed','queued','passed','running','handoff','yours','read','done'];
  return threads.sort((a,b)=>!!b.stuck-!!a.stuck||order.indexOf(a.stage)-order.indexOf(b.stage)||b.t-a.t);
}

// A local, explicitly selected scenario. Sample ids never reach openJot or the network.
function agentPreview(base,now,names=['studio','workstation','server']){
  const raw=[],pending=[];
  const agents=[['Codex',names[0]],['Claude',names[1]],['Scout',names[0]],['Claude',names[2]]];
  const add=(i,s,kind,summary,extra={})=>{
    const [agent,device]=agents[i];
    raw.push({at:(base+s*1000)*1000,agent,device,task:'job-'+i,kind,summary,...extra});
  };
  for(const [i,offset] of [[2,-3350],[3,-2900],[0,-2570],[1,-2330],[2,-1850],[3,-1480]]){
    add(i,offset,'start','Index project files');
    add(i,offset+120+i*85,'finish','Project files indexed');
  }
  add(0,-940,'start','Testing mobile replies',{project:'Loom'});
  add(1,-646,'start','Reviewing API changes',{project:'Atlas'});
  add(2,-528,'start','Checking the backup');
  add(3,-392,'start','Rendering the launch film',{project:'Atlas'});
  add(3,-245,'finish','Preview rendered');
  add(2,-179,'message','Shared test results',{to:'Codex',topic:'tests'});
  add(2,-153,'question','Keep the previous backup for another week?',{reply_name:'backup',task:'job-2'});
  add(1,-97,'notify','Use the staging database for this run?',{id:1,seq:1,project:'Atlas'});
  pending.push({id:1,tags:['notify'],summary:'Database migration'});
  add(3,-58,'ask','Which cut should I export, 30 or 60 seconds?',{id:2,seq:2,project:'Atlas'});
  pending.push({id:2,tags:['tbd'],summary:'Launch film'});
  add(2,-30,'notify','Backup verified',{id:4,seq:4});
  pending.push({id:4,tags:['notify'],summary:'Nightly backup',
    text:'Check the backup.\n\nagent (lab): Backup verified, 412 GB. Nothing needed.'});
  add(1,-11,'message','Schema ready for review',{to:'Codex',topic:'schema'});
  add(0,-3,'write','Updated the test plan',{id:3,seq:3,topic:'coverage'});
  const elapsed=(now-base)/1000;
  for(const i of [0,1,2])add(i,Math.floor(elapsed/20)*20-1,'pulse','');
  // One task travels between two machines. Each stop has its own measured interval.
  const cycle=Math.floor((elapsed+6)/18);
  for(let k=Math.max(0,cycle-50);k<=cycle;k++){
    const i=k%2?1:3,dest=k%2?3:1;
    const work={task:'assets',project:'Atlas'};
    add(i,k*18-6,'start','Packaging assets',work);
    if(elapsed>=k*18+10){
      add(i,k*18+10,'handoff','Packaging assets',{...work,to:agents[dest][0],to_device:agents[dest][1]});
    }
  }
  // A task that went from the phone to one machine, which filed a todo for another.
  add(3,-2420,'reply','Make the app icon the chosen one',{id:5,seq:5});
  add(3,-2410,'start','',{id:5,task:'icon'});
  add(3,-2385,'finish','',{id:5,task:'icon'});
  add(3,-2380,'notify','Icon cropped. The app builds on another machine, so I left a todo there.',{id:5,seq:6});
  const threadJots=[{id:5,tags:['notify:seen'],summary:'App icon'}];
  const todos=[{id:(base-2378000)*1000,tags:['todo','for:agent'],summary:'Install the new app icon',links:[5]}];
  return {raw,pending,threadJots,todos};
}

const agentIcons={
  device:'<rect x="2" y="4" width="20" height="13" rx="2"/><path d="M12 17v4m-5 0h10"/>',
  map:'<circle cx="12" cy="12" r="4"/><circle cx="12" cy="12" r="9"/><path d="M12 1v5m0 12v5M1 12h5m12 0h5"/>',
  bell:'<path d="M5 10a7 7 0 0114 0v4l2 4H3l2-4zM10 21h4"/>',
  feed:'<path d="M2 12h5l3-8 4 16 3-8h5"/>',
  time:'<path d="M3 4h18M3 9h7m4 0h4M6 14h10m-4 5h9"/>',
  pause:'<path d="M8 5v14M16 5v14" stroke-width="3"/>',play:'<path d="M6 4l13 8-13 8z"/>',
  mute:'<path d="M3 9h4l5-4v14l-5-4H3zM16 10l5 5m0-5-5 5"/>',
  sound:'<path d="M3 9h4l5-4v14l-5-4H3zM16 9q3 3 0 6m3-9q6 6 0 12"/>',
  phone:'<rect x="6" y="2" width="12" height="20" rx="3"/><path d="M11 18h2"/>',
  ai0:'<path d="M8 6l-6 6 6 6m8-12 6 6-6 6M14 3l-4 18"/>',
  ai1:'<path d="M12 2v20M2 12h20M7 3l10 18M3 7l18 10M3 17L21 7M7 21L17 3"/>',
  ai2:'<path d="M12 2l9 5v10l-9 5-9-5V7zM3 7l9 5 9-5m-9 5v10"/>',
  ai3:'<path d="M3 13l9-10 9 10-9 8zM8 13l4-5 4 5-4 4z"/>'
};
function agentIcon(name){
  return '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linejoin="round" stroke-linecap="round" aria-hidden="true">'+agentIcons[name]+'</svg>';
}

// Render only the visible endpoints. Measured ports let the links follow card widths,
// zoom and wrapping. Motion is decorative, every event is also available in the stream.
function agentMap(canvas,reduce){
  const ctx=canvas.getContext('2d'),tau=Math.PI*2;
  let w,h,ports=[],frame=0,last=0,phase=0,stopped=false,packets=[],frozen=false;
  function resize(){
    const scale=Math.min(2,window.devicePixelRatio||1);
    w=canvas.clientWidth;h=canvas.clientHeight;
    canvas.width=Math.round(w*scale);canvas.height=Math.round(h*scale);
    ctx.setTransform(scale,0,0,scale,0,0);
    const box=canvas.getBoundingClientRect();
    ports=Array.from(canvas.parentNode.querySelectorAll('.worker-a'),b=>{
      const r=b.getBoundingClientRect(),left=r.left<box.left+w/2;
      return {x:(left?r.right:r.left)-box.left,y:r.top+r.height/2-box.top,left,
        color:b.style.getPropertyValue('--c'),key:b.dataset.key,live:b.classList.contains('running-a')};
    });
    draw();
  }
  const observer=new ResizeObserver(resize);
  observer.observe(canvas);
  function line(color,width=1){ctx.lineWidth=width;ctx.strokeStyle=color;ctx.stroke();}
  function dot(x,y,r,color){
    ctx.beginPath();ctx.arc(x,y,r,0,tau);ctx.fillStyle=color;ctx.fill();
  }
  function draw(){
    if(!w||!h)return;
    const x=w/2,y=h/2,r=Math.min(w*(w<460 ? .102 : .115),h*.239,110);
    ctx.clearRect(0,0,w,h);
    const glow=ctx.createRadialGradient(x,y,r*.28,x,y,r*2.1);
    glow.addColorStop(0,'#0a1530');glow.addColorStop(.32,'#2055ab50');glow.addColorStop(1,'#0b193700');
    dot(x,y,r*2.1,glow);
    ctx.save();ctx.translate(x,y);
    for(const f of [1.17,1.37,1.68,2.05]){
      ctx.beginPath();ctx.arc(0,0,r*f,0,tau);line('#5175ad28');
    }
    for(let j=0;j<96;j++){
      const a=j*tau/96,major=j%8===0;
      ctx.beginPath();ctx.moveTo(Math.cos(a)*r*1.2,Math.sin(a)*r*1.2);
      const d=r*1.2+(major?6:2);
      ctx.lineTo(Math.cos(a)*d,Math.sin(a)*d);line(major?'#78c9fa95':'#70adff55');
    }
    ctx.restore();
    // Two mirrored cubic curves, joined at the memory hub for a directed handoff.
    for(const p of ports){
      const dx=x-p.x;
      ctx.beginPath();ctx.moveTo(p.x,p.y);
      ctx.bezierCurveTo(p.x+dx*.54,p.y,p.x+dx*.46,y,x,y);
      line(p.color+'16',6);line(p.color+(p.live?'a8':'5a'),1.3);
      dot(p.x,p.y,5,p.color+'48');dot(p.x,p.y,2.6,p.color);
      const bits=packets.filter(q=>q.key===p.key);
      if(p.live&&!reduce.matches)bits.push({u:(phase/4)%1});
      for(const q of bits){
        let u=q.u??((performance.now()-q.born)/1550);
        if(u<0||u>1)continue;
        if(q.reverse)u=1-u;
        const a=1-u,px=p.x+dx*(3*a*a*u*.54+3*a*u*u*.46+u*u*u),py=p.y+(y-p.y)*u*u*(3-2*u);
        ctx.shadowBlur=10;ctx.shadowColor=p.color;
        dot(px,py,3,p.color);dot(px,py,1.6,'#fff');
        if(q.text){
          ctx.font='500 11px "Geist Mono",monospace';ctx.textAlign='center';
          ctx.fillStyle=p.color;ctx.globalAlpha=Math.sin(u*Math.PI);
          ctx.fillText(q.text.slice(0,16),p.x+dx*.29,p.y-16,Math.abs(dx)*.52);
          ctx.globalAlpha=1;
        }
        ctx.shadowBlur=0;
      }
    }
    // The woven core is drawn from concentric, phase-shifted closed curves.
    ctx.save();ctx.translate(x,y);
    dot(0,0,r*.61,'#0a1530');
    ctx.globalCompositeOperation='lighter';
    for(let j=0;j<42;j++){
      const f=j/41;
      ctx.beginPath();
      for(let i=0;i<=120;i++){
        const a=tau*i/120;
        const d=r*(.72+.16*Math.sin(a*3+f*4+phase*.56)+.10*Math.cos(a*5-f*3-phase*.4)+.12*f);
        const t=a+f*.51+phase*.12;
        ctx.lineTo(Math.cos(t)*d,Math.sin(t)*d);
      }
      ctx.closePath();line('hsla('+(178+88*f)+',94%,61%,.28)',.85);
    }
    for(let i=0;i<340;i++){
      const a=i*2.4+phase*(i%3-1)*.07,d=r*(.51+(i*67%101)/161);
      dot(Math.cos(a)*d,Math.sin(a)*d,.4+i%4*.16,i%2?'#5ce4ff99':'#9e85ff99');
    }
    ctx.restore();
  }
  function tick(t){
    if(stopped)return;
    if(!document.hidden&&!frozen&&!reduce.matches&&t-last>40){
      phase+=Math.min(t-last,100)*.001;last=t;
      packets=packets.filter(q=>t-q.born<1600);
      draw();
    }
    if(!reduce.matches&&!frozen)frame=requestAnimationFrame(tick);
  }
  function motion(){cancelAnimationFrame(frame);tick(performance.now());}
  reduce.addEventListener('change',motion);motion();
  return {resize,freeze(value){frozen=value;packets=[];motion();},
    flash(e){
      if(reduce.matches||frozen)return;
      const born=performance.now();
      const text=e.topic||e.to||agentVerbs[e.kind];
      packets.push({key:e.key,born,text,reverse:e.kind==='read'});
      if(e.targetKey)packets.push({key:e.targetKey,born:born+1250,reverse:true,text:e.kind==='notify'?'queued':e.kind==='handoff'?'handoff':'message'});
      packets=packets.slice(-18);
    },
    close(){stopped=true;cancelAnimationFrame(frame);observer.disconnect();reduce.removeEventListener('change',motion);}
  };
}

// Saving an answer in Loom never forges a phone dispatch request. The authenticated
// Jot action queue remains the sole source of automatic runs.
async function saveAgentReply(e,text,request){
  const headers={'Content-Type':'application/json'};
  if(!e.jot){
    if(!e.reply_name)throw Error('This agent did not supply a reply address.');
    const body={name:e.reply_name,summary:'Reply to '+e.agent+' · '+(e.project||e.task),
      text:'you: '+text,tags:['agent:answer'],editor:'user'};
    if(e.id)body.links=[e.id];
    return request('/jots',{method:'POST',headers,body:JSON.stringify(body)});
  }
  const j=await request('/jots/'+e.id);
  if((j.updated||j.id)!==e.revision)throw Object.assign(Error('Question changed'),{status:409});
  const triage=e.kind==='ask';
  const remove=triage?['tbd','status:needs-input','status:unprocessed']:['notify','notify:seen','replied','reply:loom'];
  const tags=(j.tags||[]).filter(t=>!remove.includes(t));
  tags.push(...(triage?['status:unprocessed']:['notify:seen','replied','reply:loom']));
  const body={text:(j.text||'').trimEnd()+'\n\nyou: '+text,tags,editor:'user'};
  return request('/jots/'+e.id+'?expect_updated='+e.revision,{method:'PATCH',headers,body:JSON.stringify(body)});
}

// "Got it": notify becomes notify:seen, the same as dismissing on the phone. Nothing else changes.
async function dismissAgentMessage(e,request){
  const j=await request('/jots/'+e.id);
  if((j.updated||j.id)!==e.revision)throw Object.assign(Error('Message changed'),{status:409});
  const tags=(j.tags||[]).filter(t=>t!=='notify'&&t!=='notify:seen').concat('notify:seen');
  return request('/jots/'+e.id+'?expect_updated='+e.revision,{method:'PATCH',
    headers:{'Content-Type':'application/json'},body:JSON.stringify({tags,editor:'user'})});
}

function viewAgents(target,inboxOnly=false){
  const root=el('section','ag'),find=s=>root.querySelector(s);
  const pref=inboxOnly?{...agentPrefs,preview:false,sound:false}:agentPrefs;
  const icon=agentIcon,esc=escHtml,base=Date.now();
  target.append(root);
  if(inboxOnly)root.classList.add('inbox-only-a');
  root.innerHTML=`
    <div class="bar-a row-a">
      <h1>Project Space</h1><span class="mode-a" role="status">Connecting</span>
      <span class="grow-a"></span><span class="clock-a mono-a"></span>
      <button class="preview-a"></button><button class="audio-a"></button><button class="pause-a"></button>
    </div>
    <div class="error-a" role="alert" hidden></div>
    <div class="board-a">
      <div class="box-a map-a">
        <div class="row-a cap-a">${icon('map')}<h2 class="grow-a">Devices &amp; agents</h2><span class="metrics-a mono-a"></span></div>
        <div class="space-a">
          <canvas aria-hidden="true"></canvas><div class="hub-a">LOOM</div><div class="nodes-a"></div>
        </div>
        <div class="row-a foot-a">
          <select aria-label="Filter by agent and device"></select>
          <span class="grow-a"></span><span class="status-a mono-a"></span>
        </div>
      </div>
      <div class="box-a inbox-a">
        <div class="row-a cap-a">${icon('bell')}<h2 class="grow-a">Waiting on you</h2><span class="count-a"></span></div>
        <div class="reply-status-a" role="status"></div>
        <div class="scroll-a"></div>
      </div>
    </div>
    <div class="box-a tasks-a">
      <div class="row-a cap-a">${icon('ai2')}<h2 class="grow-a">Tasks</h2><span class="count-a"></span></div>
      <div class="list-a"></div>
    </div>
    <div class="detail-a box-a row-a" hidden></div>
    <div class="board-a history-a">
    <div class="time-a box-a">
      <div class="row-a cap-a">${icon('time')}<h2 class="grow-a">Activity timeline</h2>
        <div class="ranges-a"></div></div>
      <div class="lanes-a"></div>
    </div>
    <div class="box-a stream-a">
      <div class="row-a cap-a">${icon('feed')}<h2 class="grow-a">Event stream</h2><span class="count-a"></span></div>
      <div class="scroll-a"></div>
    </div>
    </div>
    <details class="hint-a"><summary>What Loom can see</summary>
      <p>Each device groups its agents. Select a row to filter the stream. Tasks move on a reported
      handoff. A message leaves the task with its owner. Device names come from reports, the server,
      or a matching address in the home inventory or access list.
      An MCP client is an unidentified reader. Several clients can share an address.
      Running means a live triage process or a task that reported within 90 seconds.
      A shared edit means two agents wrote the same jot. Only reported messages have a recipient.</p>
      <p>Tasks follow each conversation jot: who holds it, the machines it passed through, and why it
      is stuck. A stuck task also shows in Waiting on you. Agents pass a task to another machine by
      tagging it handoff:&lt;machine&gt;; the dispatcher starts an agent there.</p>
      <p>Waiting on you collects questions and Jot messages. A queued message may still be in transit.
      Loom replies are saved for agents to read. Only replies sent through Jot trigger the phone dispatcher.</p>
      <p>Time is local. Bars span reported runs, ticks mark events. Select a tick or row for details.
      This view polls every 3 seconds and uses recent history, up to 100 triage runs and the latest
      1,024 process signals including MCP reads. Restarting Loom clears those signals.
      Use loom_signal for work outside Loom. Preview runs locally with sample data.</p>
    </details>`;
  const map=inboxOnly?null:agentMap(find('canvas'),matchMedia('(prefers-reduced-motion: reduce)'));
  let disposed=false,paused=false,loading=false,live=false,now=base,offset=0,selected='',model,chosen=null;
  let epoch=0,after=0,serial=0,raw=[],pending=[],runs=[],triage=0,historyEnabled=true,ctx,tries=0;
  let hosts=new Map(),answers=[],threadJots=[],todos=[];
  const deviceSlots=Array(4).fill(null);
  const rowOrder=new Map();
  const abort=new AbortController(),menu=find('select'),audio=find('.audio-a'),pause=find('.pause-a');
  const preview=find('.preview-a'),mode=find('.mode-a'),error=find('.error-a');
  function chime(question=false){
    if(!ctx||!pref.sound||document.hidden)return;
    const t=ctx.currentTime;
    for(const [f,dt] of question?[[587,0],[880,.12]]:[[740,0]]){
      const osc=ctx.createOscillator(),g=ctx.createGain();
      osc.frequency.value=f;osc.connect(g);g.connect(ctx.destination);
      g.gain.setValueAtTime(0,t+dt);g.gain.linearRampToValueAtTime(.035,t+dt+.02);
      g.gain.exponentialRampToValueAtTime(.0001,t+dt+.37);
      osc.start(t+dt);osc.stop(t+dt+.38);
    }
  }
  function controls(){
    mode.textContent=pref.preview?(paused?'Sample paused':'Sample data'):paused?'Paused':error.hidden?(live?'Live':'Connecting'):'Offline';
    mode.classList.toggle('warn-a',paused||pref.preview||!error.hidden);
    preview.textContent=pref.preview?'Exit preview':'Preview';
    preview.title='Try sample data without writing to Loom';
    audio.innerHTML=icon(pref.sound?'sound':'mute')+(pref.sound?'Sound on':'Sound off');
    audio.setAttribute('aria-pressed',pref.sound);
    pause.innerHTML=icon(paused?'play':'pause')+(paused?'Resume':'Pause');
  }
  preview.onclick=()=>{pref.preview=!pref.preview;render();};
  audio.onclick=async()=>{
    if(pref.sound){pref.sound=false;controls();return;}
    try{ctx=ctx||new AudioContext();await ctx.resume();pref.sound=true;chime(true);}
    catch(e){toast('Audio unavailable in this browser','bad');}
    controls();
  };
  pause.onclick=()=>{
    paused=!paused;map.freeze(paused);controls();
    if(!paused)poll();
  };
  function filter(key){
    selected=key;chosen=null;
    find('.stream-a .scroll-a').scrollTop=0;
    paint();
  }
  menu.onchange=()=>filter(menu.value);
  for(const [n,s] of [[15,'15m'],[60,'1h'],[1440,'24h'],[10080,'7d']]){
    const b=el('button','',s);
    b.dataset.minutes=n;
    b.onclick=()=>{pref.minutes=n;chosen=null;paint();};
    find('.ranges-a').append(b);
  }
  function label(e){
    if(e.kind==='handoff')return 'Handoff → '+e.to+' · '+e.to_device;
    if(e.kind==='message')return 'Message → '+e.to;
    if(e.shared)return agentVerbs[e.kind]+' · shared with '+e.shared.agent;
    return agentVerbs[e.kind];
  }
  const duration=e=>e.duration==null?'':(e.duration<1?'<1ms':agentDuration(e.duration))+(e.kind==='triage'||e.kind==='error'?' API':'');
  function inspect(e,gap){
    chosen={e,gap};
    detail();
    find('.detail-a').scrollIntoView({block:'nearest'});
    map.flash(e);
  }
  function detail(){
    const d=find('.detail-a');
    d.hidden=!chosen;
    if(!chosen)return;
    const {e,gap}=chosen;
    d.style.setProperty('--c',model.nodes.get(e.key)?.color||'#88afff');
    const text=el('div','grow-a',e.agent+' · '+label(e)+' — '+(e.summary||'Jot '+e.id));
    const parts=[new Date(e.t).toLocaleString(),e.device];
    if(e.origin&&e.origin!==e.device)parts.push('via '+e.origin);
    if(e.duration!=null)parts.push('Duration '+duration(e));
    if(e.response!=null)parts.push('Response time '+agentDuration(e.response));
    if(gap!=null)parts.push(agentDuration(gap)+' after previous event');
    if(e.shared)parts.push(agentDuration(e.interval)+' after '+e.shared.agent+' on '+e.shared.device);
    if(e.task)parts.push('Task '+e.task);
    if(e.project)parts.push('Project '+e.project);
    text.append(el('div','mono-a',parts.join('  ·  ')));
    d.replaceChildren(text);
    if(e.id&&!pref.preview){
      const open=el('button','','Open jot ↗');
      open.onclick=async()=>{
        try{const j=await api('/jots/'+e.id);if(!disposed)openJot(j);}
        catch(err){toast(err.message,'bad');}
      };
      d.append(open);
    }
    const close=el('button','','Close');
    close.onclick=()=>{chosen=null;detail();};
    d.append(close);
  }
  function renderNodes(){
    const {list,nodes,rows,devices}=model;
    if(!nodes.has(selected))selected='';
    // Keep the devices in place as work moves. A row is the port for its agent's messages.
    const shown=devices.slice(0,4),picked=devices.find(d=>d.members.some(n=>n.key===selected));
    if(picked&&!shown.includes(picked))shown[shown.length-1]=picked;
    const displayed=new Map(shown.map(d=>[d.device.toLowerCase(),d]));
    for(let i=0;i<deviceSlots.length;i++)if(!displayed.has(deviceSlots[i]))deviceSlots[i]=null;
    for(const name of displayed.keys())if(!deviceSlots.includes(name))deviceSlots[deviceSlots.indexOf(null)]=name;
    const box=find('.nodes-a'),sides=[[],[]];
    const scrolls=new Map(Array.from(box.querySelectorAll('.node-a'),card=>[card.dataset.device,card.scrollTop]));
    box.replaceChildren();
    if(!shown.length)box.append(el('div','no-a',live?'No events in this window. Try a longer range or Preview.':'Listening for activity…'));
    for(const [slot,name] of deviceSlots.entries()){
      if(name===null)continue;
      const d=displayed.get(name);
      const card=el('section','node-a');
      card.dataset.device=name;
      card.style.setProperty('--c',d.color);
      const title=el('div','row-a machine-a');
      title.innerHTML=icon(d.device==='Jot mobile'?'phone':'device')+'<strong class="cut-a grow-a">'+esc(d.device)+'</strong>';
      card.append(title);
      const members=d.members.slice(0,3),pick=d.members.find(n=>n.key===selected);
      if(pick&&!members.includes(pick))members[members.length-1]=pick;
      for(const n of members)if(!rowOrder.has(n.key))rowOrder.set(n.key,rowOrder.size);
      members.sort((a,b)=>rowOrder.get(a.key)-rowOrder.get(b.key));
      if(members.length<d.members.length)title.append(el('span','mono-a','+'+(d.members.length-members.length)));
      for(const n of members){
        const liveRun=n.active.length>0,waiting=n.waiting.length>0;
        const b=el('button','worker-a'+(liveRun?' running-a':''));
        b.style.setProperty('--c',d.color);
        b.dataset.key=n.key;
        b.setAttribute('aria-pressed',selected===n.key);
        const e=n.latest;
        const state=liveRun?(waiting?'Running · '+n.waiting.length+' waiting':'Running'):
          n.incoming.length?'Assigned':waiting?'Waiting':
          n.received[0]===e?'Queued':e.kind==='handoff'?'Handed off':
          e.kind==='fail'||e.kind==='error'?'Failed':'Last seen';
        const age=e.started?agentDuration(now-e.started):agentAge(now,e.t);
        b.innerHTML=`<span class="row-a worker-title-a"><i class="dot-a"></i>
          <b class="grow-a cut-a">${esc(n.agent)}</b><span class="age-a" data-time="${e.started||e.t}" data-timer="${!!e.started}">${age}</span></span>`;
        const work=[...n.active,...n.incoming];
        if(!work.length)work.push(e);
        const description=a=>a.kind==='handoff'&&!a.from?'Handed off → '+a.to_device:a.summary||agentVerbs[a.kind];
        for(const a of work){
          const item=el('span','task-a cut-a');
          if(a.project)item.append(el('span','project-a',a.project+' / '));
          item.append(document.createTextNode(description(a)));
          b.append(item);
        }
        b.append(el('span','state-a',state));
        b.title=[n.device,n.agent,state,...work.map(description)].join(' · ');
        b.onclick=()=>filter(selected===n.key?'':n.key);
        card.append(b);
      }
      sides[slot%2].push(card);
    }
    for(const [i,cards] of sides.entries()){
      const side=el('div','stack-a '+(i?'right-a':'left-a'));
      side.append(...cards);box.append(side);
    }
    const options=[new Option('All agents ('+list.length+')',''),...devices.flatMap(d=>
      d.members.map(n=>new Option(d.device+' · '+n.agent,n.key)))];
    if(menu.options.length!==options.length||options.some((o,i)=>menu.options[i].value!==o.value))menu.replaceChildren(...options);
    menu.value=selected;
    find('.metrics-a').textContent=list.filter(n=>n.active.length).length+' running  ·  '+devices.length+' device'+(devices.length===1?'':'s');
    find('.status-a').textContent=devices.length>4?'Showing 4 of '+devices.length:rows.length+' events';
    for(const card of box.querySelectorAll('.node-a'))card.scrollTop=scrolls.get(card.dataset.device)||0;
    map.resize();
  }
  function stream(rows){
    const section=find('.stream-a'),box=section.querySelector('.scroll-a');
    section.querySelector('.count-a').textContent=rows.length;
    const content=document.createDocumentFragment();
    if(!rows.length)content.append(el('div','empty-a','No events in this window.'));
    rows.slice(0,150).forEach((e,i)=>{
      const b=el('button','event-a');
      const age=agentAge(now,e.t),gap=rows[i+1]?e.t-rows[i+1].t:null;
      b.style.setProperty('--c',model.nodes.get(e.key)?.color);
      b.title=[e.agent,e.device,new Date(e.t).toLocaleString(),e.summary].join(' · ');
      b.innerHTML=`<span class="row-a"><i class="dot-a"></i><strong class="cut-a">${esc(e.agent)}</strong>
        <span class="cut-a grow-a">${esc(label(e))}</span><span class="mono-a age-a" data-time="${e.t}">${age}</span></span>
        <span class="summary-a cut-a">${esc([e.project,e.summary||'Jot '+e.id].filter(Boolean).join(' / '))}</span>`;
      const meta=el('span','mono-a row-a');
      meta.append(el('span','grow-a cut-a',agentTime(e.t)+' · '+e.device),
        el('span','',duration(e)||(e.response!=null?'Wait '+agentDuration(e.response):gap!=null?'+'+agentDuration(gap):'')));
      b.append(meta);
      b.onclick=()=>inspect(e,gap);content.append(b);
    });
    if(rows.length>150)content.append(el('div','empty-a','Showing the newest 150 events.'));
    box.replaceChildren(content);
  }

  // Reconcile cards by thread and revision. Polls never replace a focused input or
  // silently apply a draft written for an older question to a newer one.
  function openButton(id,cls=''){
    const open=el('button',cls,'Open jot ↗');
    open.onclick=async ev=>{
      ev.stopPropagation();
      try{const j=await api('/jots/'+id);if(!disposed)openJot(j);}
      catch(err){find('.reply-status-a').textContent=err.message;}
    };
    return open;
  }
  // Where a task is: its stage and holder, what the user last asked, the latest agent message,
  // the hops so far, and why it is stuck.
  function taskBody(th,withReason=true){
    const body=document.createDocumentFragment(),top=el('div','row-a');
    const who=th.holder&&!['You','todo'].includes(th.holder)?' · '+th.holder:'';
    top.append(el('span','stage-a mono-a stage-'+th.stage+'-a',agentStages[th.stage]+who),
      el('b','grow-a cut-a',th.title),el('span','mono-a age-a',agentAge(now,th.t)));
    top.lastChild.dataset.time=th.t;
    body.append(top);
    if(withReason&&th.stuck)body.append(el('div','reason-a',th.stuck));
    else if(!withReason)body.append(el('div','question-a',th.stuck));
    if(th.asked)body.append(el('div','said-a cut-a','You: '+th.asked));
    if(th.said)body.append(el('div','said-a cut-a',(th.from||'Agent')+': '+th.said));
    if(th.child)body.append(el('div','said-a cut-a','Todo: '+(th.child.summary||th.child.name||th.child.id)));
    const hops=th.trail.map(h=>h.who),shown=hops.slice(-6);
    if(hops.length>1)body.append(el('div','trail-a mono-a',(hops.length>6?'… ':'')+shown.join(' → ')+
      (hops.length>2?'  ·  '+(hops.length-1)+' hops':'')));
    return body;
  }
  let taskSig='';
  function tasks(){
    const day=now-86400000,list=model.threads.filter(th=>th.open||th.t>day).slice(0,16);
    const sig=JSON.stringify(list.map(th=>[th.id,th.stage,th.t,th.said,th.asked,th.trail.length,th.stuck]));
    find('.tasks-a .count-a').textContent=list.filter(th=>th.open).length;
    if(sig===taskSig)return;
    taskSig=sig;
    const content=document.createDocumentFragment();
    if(!list.length)content.append(el('div','empty-a','No tasks yet. A reply from Jot starts one.'));
    for(const th of list){
      const card=el('article','task-a'+(th.stuck?' stuck-a':'')+(th.open?'':' closed-a'));
      card.append(taskBody(th));
      if(!pref.preview)card.append(openButton(th.id));
      content.append(card);
    }
    find('.tasks-a .list-a').replaceChildren(content);
  }
  const cards=new Map(),resolved=new Set();
  const cardKey=e=>e.kind==='stuck'?'s'+e.id+'-'+e.thread.stage:e.jot?'j'+e.id+'-'+e.revision:e.reply_name;
  function waiting(){
    const box=find('.inbox-a .scroll-a'),keep=new Set();
    const status=find('.reply-status-a');
    for(const e of model.inbox){
      const key=cardKey(e);
      if(resolved.has(key))continue;
      keep.add(key);
      if(cards.has(key))continue;
      const item=el('article','request-a');
      cards.set(key,item);
      if(e.kind==='stuck'){
        item.classList.add('stuck-a');
        item.append(taskBody(e.thread,false));
        const actions=el('div','row-a actions-a');
        actions.append(openButton(e.id,'answer-a'));
        item.append(actions);
        continue;
      }
      const channel=e.kind==='notify'?'Jot mobile':e.kind==='ask'?'Loom':'Device';
      const title=e.jot?.summary||e.jot?.name||e.taskLabel||e.task;
      const heading=[e.project,title!==e.summary?title:''].filter(Boolean).join(' / ');
      const top=el('div','row-a');
      top.append(el('b','grow-a cut-a',heading||channel),el('span','mono-a age-a',agentAge(now,e.t)));
      top.lastChild.dataset.time=e.t;
      item.append(top,el('div','question-a',e.summary),el('div','mono-a',e.agent+' · '+e.device+(heading?' · '+channel:'')));
      const actions=el('div','row-a actions-a'),start=el('button',e.fyi?'':'answer-a','Reply');
      if(e.fyi)item.classList.add('fyi-a');
      if(e.kind==='notify'&&e.id){
        const ok=el('button',e.fyi?'answer-a':'','Got it');
        ok.onclick=async()=>{
          ok.disabled=true;
          try{
            if(!pref.preview)await dismissAgentMessage(e,api);
            resolved.add(key);item.remove();cards.delete(key);
            status.textContent=pref.preview?'Sample dismissed locally.':'Dismissed.';
            waiting();tries=4;poll();
          }catch(err){
            status.textContent=err.status===409?'This message changed. Review the latest version.':err.message;
            ok.disabled=false;
          }
        };
        actions.append(ok);
      }
      actions.append(start);item.append(actions);
      if(e.id&&!pref.preview){
        const open=el('button','','Open jot ↗');
        open.onclick=async()=>{
          try{const j=await api('/jots/'+e.id);if(!disposed)openJot(j);}
          catch(err){status.textContent=err.message;}
        };
        actions.append(open);
      }
      const form=el('form','composer-a'),input=el('textarea'),feedback=el('div','mono-a');
      form.hidden=true;input.rows=3;input.maxLength=1000;input.required=true;
      input.placeholder='Your answer';input.setAttribute('aria-label','Reply to '+e.agent+' on '+e.device);
      const send=el('button','answer-a',pref.preview?'Try reply':e.kind==='ask'?'Send to triage':'Save reply');
      send.type='submit';
      const cancel=el('button','','Cancel');cancel.type='button';
      start.onclick=()=>{actions.hidden=true;form.hidden=false;input.focus();};
      cancel.onclick=()=>{form.hidden=true;actions.hidden=false;};
      feedback.textContent=pref.preview?'Sample only. No message will be sent.':e.kind==='notify'?
        'Saves to Loom. Reply in Jot to start an agent.':e.kind==='question'?'The agent can look up your answer in Loom.':'Returns this jot to triage.';
      const controls=el('div','row-a');controls.append(send,cancel);
      form.append(input,feedback,controls);item.append(form);
      form.onsubmit=async ev=>{
        ev.preventDefault();
        const text=input.value.trim();
        if(!text||send.disabled)return;
        send.disabled=cancel.disabled=true;input.readOnly=true;
        try{
          if(!pref.preview)await saveAgentReply(e,text,api);
          resolved.add(key);item.remove();cards.delete(key);
          status.textContent=pref.preview?'Sample reply saved locally.':'Reply saved in Loom.';
          waiting();tries=4;poll();
        }catch(err){
          feedback.textContent=err.status===409?'This question changed. Review the latest version before answering.':err.message;
          send.disabled=cancel.disabled=false;input.readOnly=false;
        }
      };
    }
    for(const [key,item] of cards){
      if(keep.has(key))continue;
      const draft=item.querySelector('form');
      if(draft&&!draft.hidden&&item.querySelector('textarea').value.trim()){
        item.querySelector('.composer-a .mono-a').textContent='Changed elsewhere. Copy your draft or discard it.';
        item.querySelector('.answer-a[type=submit]').disabled=true;
        const discard=item.querySelector('button[type=button]');
        discard.textContent='Discard';discard.onclick=()=>{item.remove();cards.delete(key);};
        continue;
      }
      item.remove();cards.delete(key);
    }
    // Lay out in model order: what needs the user, then the FYI group. Touch the DOM only when the
    // order changed, so an open draft keeps its focus.
    const want=[];
    let fyi=0,divider=box.querySelector('.fyi-head-a');
    for(const e of model.inbox){
      const item=cards.get(cardKey(e));
      if(!item)continue;
      if(e.fyi&&!fyi++){
        divider=divider||el('div','fyi-head-a mono-a','FYI · nothing needed');
        want.push(divider);
      }
      want.push(item);
    }
    for(const item of cards.values())if(!want.includes(item))want.push(item);
    const need=keep.size-fyi;
    if(!need)want.unshift(box.querySelector('.empty-a')||el('div','empty-a','Nothing waiting for you.'));
    const have=[...box.children];
    if(have.length!==want.length||have.some((c,i)=>c!==want[i]))box.replaceChildren(...want);
    find('.inbox-a .count-a').textContent=need+(fyi?' + '+fyi+' FYI':'');
  }

  function timeline(){
    const {list,since,bands}=model;
    const lanes=find('.lanes-a'),content=document.createDocumentFragment();
    const scale=t=>Math.max(0,Math.min(100,100*(t-since)/(now-since)));
    const top=el('div','lane-a mono-a'),ruler=el('div','ruler-a');
    top.append(el('span','','Local time'),ruler);content.append(top);
    for(let j=0;j<=6;j++){
      const t=since+j*(now-since)/6;
      const name=pref.minutes>1440?new Date(t).toLocaleDateString(undefined,{month:'short',day:'numeric'}):agentTime(t).slice(0,5);
      ruler.append(el('span','',j===6?'Now':name));
    }
    for(const n of list){
      const lane=el('div','lane-a'),plot=el('div','plot-a'),b=el('button');
      lane.style.setProperty('--c',n.color);
      b.title=n.agent+' · '+n.device;
      b.innerHTML=`<i class="dot-a" style="color:var(--c)"></i><span class="cut-a">${esc(n.agent)}<span class="device-a cut-a">${esc(n.device)}</span></span>`;
      b.onclick=()=>filter(n.key===selected?'':n.key);
      for(const band of bands){
        if(band.key!==n.key||band.to<since)continue;
        const bar=el('span','band-a');
        bar.style.left=scale(band.from)+'%';bar.style.width=(scale(band.to)-scale(band.from))+'%';
        bar.title=agentDuration(band.to-band.from);
        plot.append(bar);
      }
      const laneRows=n.rows.concat(n.received).sort((a,b)=>b.t-a.t);
      laneRows.forEach((e,i)=>{
        const tick=el('button','mark-a');
        if(['question','ask','notify'].includes(e.kind))tick.style.background='#ffc575';
        if(['error','fail'].includes(e.kind))tick.style.background='#ff8393';
        tick.style.left=scale(e.t)+'%';
        tick.title=[agentTime(e.t),label(e),e.summary,duration(e)].filter(Boolean).join(' · ');
        tick.setAttribute('aria-label',tick.title);
        tick.onclick=()=>inspect(e,laneRows[i+1]?e.t-laneRows[i+1].t:null);
        plot.append(tick);
      });
      lane.append(b,plot);content.append(lane);
    }
    lanes.replaceChildren(content);
    root.querySelectorAll('[data-minutes]').forEach(b=>b.setAttribute('aria-pressed',+b.dataset.minutes===pref.minutes));
  }
  function paint(){
    if(disposed)return;
    const focus=document.activeElement;
    const active=focus.closest('.nodes-a,.scroll-a,.lanes-a');
    const ref=active&&root.contains(active)?[active,focus.dataset.key,focus.title]:null;
    const all=raw.concat(runs);
    if(triage)all.push({at:triage,kind:'working',task:'triage',agent:'loom-triage',device:'Loom host',summary:'Processing jots'});
    model=agentModel(all,now,pref.minutes,pending,hosts,answers,threadJots,todos);
    waiting();
    tasks();
    if(inboxOnly)return;
    renderNodes();
    stream(model.rows.filter(e=>!selected||selected===e.key||selected===e.targetKey||selected===e.shared?.key));
    timeline();
    if(!chosen)detail();
    if(ref)Array.from(ref[0].querySelectorAll('button')).find(b=>ref[1]?b.dataset.key===ref[1]:b.title===ref[2])?.focus({preventScroll:true});
    find('.clock-a').textContent=agentTime(now);
  }
  // Only the feed is polled continuously. Refresh open jots on writes and periodically
  // reconcile even without a history log. Never let a delayed poll overwrite another.
  async function poll(){
    if(disposed||loading||paused||document.hidden)return;
    loading=true;
    try{
      const previous=now;
      let fresh=[];
      if(pref.preview){
        now=Date.now();
        ({raw,pending,threadJots,todos}=agentPreview(base,now,pref.sampleDevices));
        fresh=raw.filter(e=>e.at/1000>previous);
      }else{
        const opts={signal:abort.signal},get=path=>api(path,opts);
        const data=await get('/agents?epoch='+epoch+'&after='+after+'&since='+serial);
        if(disposed||paused)return;
        const reset=epoch!==data.epoch;
        if(reset){
          const origin=typeof stats==='undefined'?(await get('/stats')).server?.origin:stats.server?.origin;
          const inventory=await get('/jots/by-name/home-inventory').catch(()=>null);
          const entries=typeof aclNow==='undefined'?[]:aclNow.entries;
          hosts=agentHosts(inventory?.text||'',origin,data.host,entries);
          const names=[...new Set(hosts.values())];
          if(names.length>=3)pref.sampleDevices=[hosts.get('Loom host'),...names.filter(n=>n!==hosts.get('Loom host'))].slice(0,3);
        }
        const update=reset||++tries%5===0||data.events.some(e=>e.seq)||triage!==data.triage_start;
        if(update){
          // Tasks also need jots an agent holds or a reply waits on, and todos agents filed for others.
          const [tr,replied,held,working,filed,...sets]=await Promise.all([get('/triage/runs?limit=100'),get('/jots?brief=1&tag=agent:answer&limit=1024'),
            get('/jots?brief=1&limit=200&tag=replied'),get('/jots?brief=1&limit=200&tag=agent%3Aworking'),
            get('/jots?brief=1&limit=200&tag=for%3Aagent&not_tag=status%3Adone'),...['notify','tbd','status:needs-input']
            .map(tag=>get('/jots?'+(tag==='notify'?'':'brief=1&')+'limit=200&tag='+encodeURIComponent(tag)))]);
          if(disposed||paused)return;
          answers=replied.jots;
          pending=Array.from(new Map(sets.flatMap(s=>s.jots).map(j=>[j.id,j])).values());
          threadJots=Array.from(new Map(sets[0].jots.concat(held.jots,working.jots).map(j=>[j.id,j])).values());
          todos=filed.jots;
          runs=tr.runs.map(r=>({at:r.at,agent:'loom-triage',device:'Loom host',kind:r.success?'triage':'error',
            duration_us:r.duration_ms?r.duration_ms*1000:null,summary:r.trigger||'Triage'}));
        }
        if(reset){raw=[];after=0;chosen=null;}
        fresh=data.events;
        for(const e of fresh)if(e.seq)after=Math.max(after,e.seq);
        serial=data.serial;epoch=data.epoch;triage=data.triage_start;historyEnabled=data.history;
        raw=raw.concat(fresh).sort((a,b)=>b.at-a.at).slice(0,3200);
        now=data.now/1000;offset=now-Date.now();
      }
      error.hidden=true;
      const first=!live;live=true;controls();
      paint();
      const arrivals=fresh.filter(e=>e.kind!=='pulse'&&now-e.at/1000<10000);
      if(!first&&arrivals.length){
        for(const rawEvent of arrivals.slice(0,5)){
          const e=model.rows.find(r=>r.at===rawEvent.at&&r.kind===rawEvent.kind);
          if(e)map?.flash(e);
        }
        chime(arrivals.some(e=>['notify','ask','question'].includes(e.kind)));
      }
      find('.hint-a summary').textContent=(historyEnabled?'':'History disabled · ')+'What Loom can see';
    }catch(e){
      if(disposed)return;
      error.hidden=false;error.textContent='Updates interrupted · '+e.message+' · retrying';
      controls();
    }finally{loading=false;}
  }
  const timer=setInterval(poll,pref.preview?1000:3000);
  const clock=setInterval(()=>{
    if(disposed||paused||!live||document.hidden||!error.hidden)return;
    const t=Date.now()+offset;
    find('.clock-a').textContent=agentTime(t);
    root.querySelectorAll('.age-a').forEach(a=>{
      a.textContent=a.dataset.timer==='true'?agentDuration(t-a.dataset.time):agentAge(t,+a.dataset.time);
    });
  },1000);
  document.addEventListener('visibilitychange',poll);
  stopAgents=()=>{
    disposed=true;clearInterval(timer);clearInterval(clock);abort.abort();map?.close();
    document.removeEventListener('visibilitychange',poll);
    if(ctx)ctx.close();
  };
  pref.sound=false;
  controls();paint();poll();
}
)AGENTS"
