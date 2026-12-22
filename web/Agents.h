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
function agentEntry(text){
  const blocks=(text||'').split(/\n\s*\n/).map(b=>b.trim()).filter(Boolean);
  for(let i=blocks.length-1;i>=0;i--){
    const m=blocks[i].match(/^agent \(([^)\n]{1,40})\):\s*/);
    if(m)return {host:m[1],text:blocks[i].slice(m[0].length)};
  }
  return null;
}
function agentMessage(text){return agentEntry(text)?.text||'';}
// Agents end a message that asks nothing of the user with "Nothing needed." (jotdispatch's prompt).
function agentFyi(message){return /nothing needed\.?\s*$/i.test(message||'');}
// What an agent calls itself in a write or in its client's User-Agent, as one name per family.
function agentAlias(agent){
  return /^claude[-_ ]code/i.test(agent)?'claude':/^codex/i.test(agent)?'codex':/^mcp client$/i.test(agent)?'Unnamed agent':agent;
}
function agentName(agent){
  const a=/^loom-/.test(agent)?agent.replace(/-/g,' '):agent;
  return a.slice(0,1).toUpperCase()+a.slice(1);
}
function agentLetter(agent){return /^unnamed/i.test(agent)?'?':agent.slice(0,1).toUpperCase();}
// A read is reported by tool name. Say what the agent is doing instead.
const agentReads={loom_get:'Reading a jot',loom_search:'Searching Loom',loom_links:'Following links between jots',
  loom_history:'Looking at how a jot changed',loom_tags:'Checking the tags in use',loom_tag_drift:'Checking for near-duplicate tags',
  loom_stats:'Checking how Loom is running'};
// The whole of what is being asked, never an excerpt: the latest agent entry, triage's question,
// or else everything the jot says.
function agentQuestion(j,kind){
  const text=(j.text||'').trim();
  if(kind==='notify'||kind==='again')return agentMessage(text)||text;
  return text.match(/^triage: needs input → .*$/gm)?.at(-1).replace(/^triage: needs input → /,'')||text;
}
// Text cut at its web addresses, so they can be drawn as links.
function agentLinks(text){
  const parts=[];
  let from=0;
  for(const m of (text||'').matchAll(/https?:\/\/[^\s<>"'\])]+/g)){
    const url=m[0].replace(/[.,;:!?]+$/,'');
    if(!URL.canParse(url))continue;
    if(m.index>from)parts.push({text:text.slice(from,m.index)});
    parts.push({url});
    from=m.index+url.length;
  }
  if(from<(text||'').length)parts.push({text:text.slice(from)});
  return parts;
}
function agentKey(e){return JSON.stringify([e.agent.toLowerCase(),e.device.toLowerCase()]);}
// Resolve only labelled rows in the inventory. An abbreviated final octet needs a
// matching LAN prefix, never guess a hostname from the last octet alone.
function agentHosts(inventory,origin,host,entries=[]){
  const hosts=new Map();
  let ip='';
  try{ip=new URL(origin).hostname;}catch{}
  const prefix=ip.match(/^(?!127\.)(\d+\.\d+\.\d+\.)\d+$/)?.[1];
  for(const row of inventory.split('\n')){
    const m=row.match(/^\|\s*\**([\w.-]+(?: [\w.-]+)*)\**\s*\|\s*((?:\d+\.\d+\.\d+)?\.\d+\b[^|]*)\|/);
    // A computer can have several addresses, such as one more on a VPN.
    for(const a of m?.[2].match(/(?<![\d.])(?:\d+\.\d+\.\d+)?\.\d+\b/g)||[]){
      if(!a.startsWith('.'))hosts.set(a,m[1]);
      else if(prefix)hosts.set(prefix+a.slice(1),m[1]);
    }
  }
  for(const {rule,note} of entries)
    if(!hosts.has(rule)&&/^[\w.-]+$/.test(note||''))hosts.set(rule,note);
  const local=hosts.get(ip)||host?.toLowerCase()||'Loom host';
  if(ip)hosts.set(ip,local);
  for(const key of ['127.0.0.1','::1','Loom host'])hosts.set(key,local);
  return hosts;
}
function agentEvent(raw,hosts=new Map()){
  const e={...raw,agent:agentAlias(raw.agent),t:raw.at/1000};
  if(e.to)e.to=agentAlias(e.to);
  if(e.kind==='read')e.summary=agentReads[e.summary]||'Reading Loom';
  const device=e.device||e.origin?.replace(/^::ffff:/,'')||(/^loom-/.test(e.agent)?'Loom host':'Unknown device');
  e.device=hosts.get(device)||device;
  if(e.to_device)e.to_device=hosts.get(e.to_device)||e.to_device;
  if(e.kind==='reply'||e.kind==='seen'){e.agent='You';e.device='Jot mobile';}
  else if(e.kind==='claim'){e.agent='Dispatcher';}
  else if(e.agent==='user'||e.kind==='homeReply'||e.kind==='answer')e.agent='You';
  e.key=agentKey(e);
  return e;
}

// TASKS. Color on a marker always means the project: its marker, the agent on it and the routes it
// takes share it. Idle agents stay one pale blue.
const agentTaskColors=['#3fd0ff','#a78bff','#3ee6a4','#ff86d3','#5e8dff','#d2f05c','#ff9a5a','#d77bff','#2fe0d0','#f7e463',
  '#ff7fa0','#8fe36a','#9db6ff','#ffb0e8'];
const agentQuiet='#b9c6ff';
const agentTaskIcons={
  camera:'<path d="M4 7.5h3.2L9 4.8h6l1.8 2.7H20a1.5 1.5 0 011.5 1.5v9A1.5 1.5 0 0120 19.5H4A1.5 1.5 0 012.5 18V9A1.5 1.5 0 014 7.5z"/><circle cx="12" cy="13.2" r="3.7"/>',
  picture:'<rect x="3" y="4.5" width="18" height="15" rx="2"/><circle cx="8.5" cy="9.5" r="1.6"/><path d="M4 18l5.5-5.5 3.5 3.5 3-3 4.5 4.5"/>',
  cards:'<rect x="4" y="6" width="10" height="14" rx="1.8" transform="rotate(-10 9 13)"/><rect x="11" y="4" width="10" height="14" rx="1.8" transform="rotate(8 16 11)"/>',
  pad:'<path d="M7 7h10a5 5 0 015 5.500c0 5-3.5 6-5.5 3H7.500C5.5 18.5 2 17.5 2 12.500A5 5 0 017 7zM7 10v4M5 12h4M16 11h.01M18.5 13h.01"/>',
  books:'<path d="M4 4h4v16H4zM10 4h4v16h-4zM16.5 5l3.5-1 3 15-3.5 1z"/>',
  globe:'<circle cx="12" cy="12" r="9"/><path d="M3 12h18M12 3c5 5 5 13 0 18M12 3c-5 5-5 13 0 18"/>',
  shield:'<path d="M12 3l8 3v6c0 5-4 8-8 9-4-1-8-4-8-9V6z"/>',
  film:'<rect x="3" y="4" width="18" height="16" rx="2"/><path d="M8 4v16M16 4v16M3 9.500h5M3 14.500h5M16 9.500h5M16 14.500h5"/>',
  key:'<circle cx="8" cy="8" r="4.5"/><path d="M11.5 11.5 20 20M16 16l3-3"/>',
  net:'<circle cx="12" cy="5" r="2.5"/><circle cx="5" cy="18" r="2.5"/><circle cx="19" cy="18" r="2.5"/><path d="M11 7.3 6.3 15.800M13 7.300l4.7 8.500M7.5 18h9"/>',
  weave:'<path d="M3 12c3-6 6-6 9 0s6 6 9 0M3 12c3 6 6 6 9 0s6-6 9 0"/>',
  star:'<path d="M12 2.500c1 6 3.5 8.5 9.5 9.5-6 1-8.5 3.5-9.5 9.5-1-6-3.5-8.5-9.5-9.5 6-1 8.5-3.5 9.5-9.500z"/>',
  gem:'<path d="M7 4h10l4.5 6L12 21 2.5 10zM2.5 10h19M9 10l3 11 3-11"/>',
  planet:'<circle cx="12" cy="12" r="5.5"/><path d="M16.5 8.500c4-1 6-.5 5 1.5-1.5 3-14 8.5-18 8-2.5-.5-1-3 3.5-6"/>',
  bolt:'<path d="M13 2.5 5 14h6l-1 7.500L18.5 10H12z"/>',
  moon:'<path d="M20 14.500A8.5 8.5 0 119.5 4a7 7 0 0010.5 10.500z"/>'
};
const agentIconWords=[[/loom/,'weave'],[/post|photo/,'camera'],[/image|picture/,'picture'],[/deck|card/,'cards'],[/game|play/,'pad'],
  [/librar|book/,'books'],[/secur|guard/,'shield'],[/movie|video|film/,'film'],[/key/,'key'],[/web|site/,'globe'],[/infra|network|server/,'net']];
// Tags that say what sort of jot it is, not which project it belongs to.
const agentPlainTags=new Set(['todo','notify','replied','tbd','design','gotcha','journal','preferences','builds','permissions']);
const agentWords=s=>' '+(s||'').toLowerCase().replace(/[^a-z0-9]+/g,' ').trim()+' ';
// The project tags in the order they were first used. Every browser gets the same order, so a
// project has the same color on all of them.
function agentKnownTags(tags){
  return new Map(tags.filter(t=>!t.tag.includes(':')&&!agentPlainTags.has(t.tag))
    .sort((a,b)=>a.first-b.first||(a.tag<b.tag?-1:1)).map((t,i)=>[t.tag,i]));
}
// Which project a jot or an event belongs to. Of a jot's own tags, the one its title mentions, or
// else a known project the title names in mixed case (photoTool), which no plain word is. An event
// carries no tags, so a known project has to start its slug or its title, or be named that way.
function agentTopic({name='',summary='',tags=[],topic=''},known=new Map()){
  const own=[...new Set(tags.map(t=>t.replace(/^project:/,'')))].filter(t=>!t.includes(':')&&!agentPlainTags.has(t));
  const slug=agentWords(name),title=agentWords(summary);
  const named=()=>(summary.match(/[A-Za-z0-9]+/g)||[]).filter(w=>/[a-z]/.test(w)&&/.[A-Z]/.test(w)).map(w=>w.toLowerCase()).find(w=>known.has(w));
  if(own.length){
    const at=t=>{const i=(slug+title).indexOf(agentWords(t));return i<0?1e9:i;};
    own.sort((a,b)=>at(a)-at(b));
    return at(own[0])<1e9?own[0]:named()||own[0];
  }
  for(const text of [slug,title])for(const t of known.keys())if(text.startsWith(agentWords(t)))return t;
  return named()||(topic.includes(':')||agentPlainTags.has(topic)?'':topic);
}
function agentLook(tag,known=new Map()){
  let hash=0;
  for(const ch of tag)hash=(hash*31+ch.codePointAt(0))>>>0;
  const own=['star','gem','planet','bolt','moon'];
  return {color:agentTaskColors[(known.get(tag)??hash)%agentTaskColors.length],
    icon:agentIconWords.find(([re])=>re.test(tag))?.[1]||own[hash%own.length]};
}
// The project's name the way people write it, taken from a title that mentions it.
function agentTagName(tag,titles){
  for(const t of titles){
    const i=(t||'').toLowerCase().indexOf(tag);
    if(i>=0&&!/[a-z0-9]/i.test((t[i-1]||'')+(t[i+tag.length]||'')))return t.slice(i,i+tag.length);
  }
  return tag.slice(0,1).toUpperCase()+tag.slice(1);
}
// One marker per project and place: a project that waits on you while an agent works on it elsewhere
// has two. from and to are the ends of its route.
const agentStageOrder=['saved','stalled','failed','queued','running','handoff','yours','passed','done'];
function agentTasks(threads,inbox,work,moves,now){
  const groups=new Map(),day=86400000,rank=s=>agentStageOrder.indexOf(s);
  const add=(tag,id,place,stage,t,title,way={})=>{
    if(!place||place==='Unknown device')return null;
    const family=String(tag||id),key=JSON.stringify([family,place.toLowerCase()]);
    let g=groups.get(key);
    if(!g)groups.set(key,g={key,tag,family,place,stage:'',from:'',to:'',threads:[],asks:[],work:null,t:0,title:''});
    if(!g.stage||rank(stage)<rank(g.stage))Object.assign(g,{stage,title,from:way.from||'',to:way.to||''});
    g.t=Math.max(g.t,t);
    return g;
  };
  for(const th of threads){
    if(!th.open&&now-th.t>day)continue;
    const hops=th.trail.map(h=>h.who).filter(w=>!['You','Todo'].includes(w)),last=hops.at(-1)||'',s=th.stage;
    const g=s==='queued'?add(th.tag,th.id,'You',s,th.t,th.title,{to:last}):
      s==='handoff'?add(th.tag,th.id,th.holder,s,th.t,th.title,{from:hops.filter(h=>h!==th.holder).at(-1)||'You'}):
      ['running','stalled','failed'].includes(s)?add(th.tag,th.id,th.holder||last||'You',s,th.t,th.title):
      s==='done'?add(th.tag,th.id,last,s,th.t,th.title):
      s==='passed'?add(th.tag,th.id,!th.stuck&&last||'You',s,th.t,th.title):
      add(th.tag,th.id,'You',s,th.t,th.title,{from:last});
    g?.threads.push(th);
  }
  const seen=new Set(threads.map(th=>th.id));
  for(const e of inbox)if(!e.fyi&&['ask','question'].includes(e.kind)&&!seen.has(e.id))
    add(e.tag,e.id||e.key+(e.task||''),'You','yours',e.t,agentTitle(e),{from:e.device})?.asks.push(e);
  for(const m of moves)if(m.tag)add(m.tag,m.tag,m.device,'handoff',m.t,m.summary,{from:m.from});
  // Work seen without a conversation, such as a session you run yourself on another computer.
  const live=w=>!w.over&&now-w.t<300000;
  for(const w of work)if(live(w)){const g=add(w.tag,w.tag,w.device,'running',w.t,w.summary);if(g)g.work=w;}
  const shown=new Set([...groups.values()].map(g=>g.family));
  for(const w of [...work].sort((a,b)=>b.t-a.t))if(!shown.has(w.tag)&&now-w.t<day){
    const g=add(w.tag,w.tag,w.device,'done',w.t,w.summary);
    if(g){g.work=w;shown.add(w.tag);}
  }
  // A project rests in one place only, and not at all while it is busy elsewhere: its finished
  // conversations stay with the marker that is left.
  const out=[],first=new Map();
  for(const g of [...groups.values()].sort((a,b)=>rank(a.stage)-rank(b.stage)||b.t-a.t)){
    const main=first.get(g.family);
    if(main&&g.stage==='done'){main.threads.push(...g.threads);continue;}
    if(!main)first.set(g.family,g);
    out.push(g);
  }
  return out;
}

// Process the whole retained window before applying the display range. A task can start
// before the left edge, and a reply can land after a long wait.
function agentModel(raw,now,minutes,pending,hosts=new Map(),answers=[],threadJots=[],todos=[],known=new Map(),owed=[]){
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
  const projects=new Map(),latest=new Map(),fleet=new Map();
  const runKey=(key,task)=>JSON.stringify([key,task]);
  const node=e=>{
    if(!nodes.has(e.key))nodes.set(e.key,{key:e.key,agent:e.agent,device:e.device,rows:[],active:[],waiting:[],received:[],incoming:[]});
    return nodes.get(e.key);
  };
  const phone={agent:'You',device:'Jot mobile'};
  phone.key=agentKey(phone);
  // Which project each jot belongs to, and the latest work on each project from each computer.
  const topicOf=new Map(),work=new Map(),focus=new Map(),visits=new Map();
  for(const j of [...todos,...owed,...threadJots,...pending])topicOf.set(j.id,agentTopic(j,known));
  const tagOf=e=>{
    let tag=e.id&&topicOf.get(e.id);
    if(!tag)tag=agentTopic({name:e.project,summary:e.id&&e.seq?e.summary:'',topic:e.topic},known)||(e.task&&e.project||'').toLowerCase();
    if(e.id&&tag)topicOf.set(e.id,tag);
    return tag;
  };
  const track=e=>{
    const k=e.kind,on=focus.get(e.key);
    // A read names no project. It continues what the same agent last wrote about.
    if(k==='read'){if(on&&!on.over&&e.t-on.t<600000)on.t=e.t;return;}
    const tag=tagOf(e);
    if(!tag||now-e.t>3*86400000||k==='done'&&!on||['You','Dispatcher'].includes(e.agent)||/^loom-/.test(e.agent)||['seen','question','answered'].includes(k))return;
    // Where it was worked on, in order: the route the map draws.
    if(!visits.has(tag))visits.set(tag,[]);
    if(visits.get(tag).at(-1)?.who!==e.device)visits.get(tag).push({who:e.device,t:e.t});
    if(now-e.t>86400000)return;
    const key=runKey(e.device.toLowerCase(),tag);
    if(!work.has(key))work.set(key,{tag,device:e.device});
    const w=work.get(key);
    Object.assign(w,{agent:e.agent,t:e.t,id:e.id||w.id,summary:e.summary||w.summary||'',over:['done','notify','ask','finish','fail','handoff'].includes(k)});
    focus.set(e.key,w);
  };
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
        track(e);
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
    track(e);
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
    // Every agent ever seen, by its latest event: the sky shows quiet ones too, dimmed.
    // Ticking off a to-do is no sign of an agent on that computer: a page may tick one an agent wrote.
    if(e.agent!=='You'&&(k!=='done'||fleet.has(e.key)))fleet.set(e.key,e);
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
      question:said||linked?.summary||agentQuestion(j,k),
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
  for(const th of threads)th.tag=topicOf.get(th.id)||'';
  for(const e of inbox)e.tag=tagOf(e);
  inbox.unshift(...threads.filter(th=>th.stuck&&!inbox.some(e=>e.id===th.id)).map(th=>
    ({kind:'stuck',id:th.id,t:th.t,agent:'Loom',device:th.holder||'',thread:th,summary:th.stuck,taskLabel:th.title})));
  // To-dos left for you. Nothing is held up by them, so they are counted apart from what waits. One in
  // a conversation shows there instead.
  const busy=['notify','replied','agent:working','tbd','status:needs-input','status:done'],low=j=>j.tags.includes('priority:low');
  const decisions=owed.filter(j=>j.tags.includes('todo')&&!j.tags.some(t=>busy.includes(t))&&!inbox.some(e=>e.id===j.id))
    .sort((a,b)=>low(a)-low(b)||(b.updated||b.id)-(a.updated||a.id))
    .map(j=>({id:j.id,jot:j,revision:j.updated||j.id,tag:topicOf.get(j.id)||'',t:(j.updated||j.id)/1000}));
  const moves=[...transfers.values()].map(e=>({tag:tagOf(e),device:e.device,from:e.from,t:e.t,summary:e.summary}));
  const board=agentTasks(threads,inbox,[...work.values()],moves,now);
  const titles=[...pending,...threadJots,...todos,...work.values()].map(j=>j.summary).concat(board.map(p=>p.title)),looks=new Map();
  const look=tag=>{
    if(!looks.has(tag))looks.set(tag,{...agentLook(tag,known),name:agentTagName(tag,titles)});
    return looks.get(tag);
  };
  for(const p of board){p.look=look(p.family);p.name=p.tag?p.look.name:p.title||'Untitled task';}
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
  return {list,nodes,devices:[...devices.values()],rows:rows.reverse(),bands,inbox,decisions,since,threads,tasks:board,look,focus,visits,fleet:[...fleet.values()]};
}

// One entry per conversation jot: who holds it now, the hops it took, and whether it is stuck.
// The feed gives the history (replies, runs, messages); the jot's current tags win over it, and
// an open todo that links back to the jot is work passed on to some other agent.
const agentStages={running:'Running',queued:'Queued',handoff:'Handed off',yours:'Your turn',
  passed:'Passed on',saved:'Not sent',stalled:'Stalled',failed:'Failed',done:'Done'};
const agentStageHelp={running:'An agent is working on it now',queued:'Your reply is waiting for an agent to start',
  handoff:'Moving to an agent on another computer',yours:'An agent is waiting for your answer',
  passed:'Left as a todo for another agent',saved:'Your reply is in Loom, but no agent was started',
  stalled:'The agent stopped reporting',failed:'The agent reported an error',done:'Nothing left to do'};
const agentReplyExpires=6*3600000;   // the dispatcher ignores a reply older than this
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
      // "Got it" settles a message. You can still reply, but nothing waits for it.
      else if(k==='seen'&&stage==='yours')stage='done';
    }
    // The feed only has what went to the phone. The jot also has what agents wrote to each other since.
    const entry=agentEntry(j?.text);
    if(entry?.text){said=entry.text;from=entry.host;}
    const fyi=agentFyi(said);
    if(j){
      // Current tags are the truth; the feed only says how the task got there.
      if(tags.includes('agent:working'))stage=now-pulse<180000?'running':'stalled';
      else if(tags.includes('replied'))stage=tags.includes('reply:loom')?'saved':'queued';
      else if(tags.includes('notify'))stage=fyi?'done':'yours';
      else if(tags.includes('notify:seen')||tags.includes('status:done'))stage='done';
    }else{
      // Loom loads every jot a reply waits on or a message is out for. One it did not load has
      // neither any more: its reply was taken or dismissed, so an old reply event proves nothing.
      if(['queued','saved','yours'].includes(stage))stage='done';
    }
    if(stage==='running'&&now-pulse>180000)stage='stalled';
    const child=todos.filter(c=>(c.links||[]).includes(id)&&(c.tags||[]).includes('todo')&&!c.tags.includes('status:done')&&c.id/1000>=replyAt)
      .sort((a,b)=>b.id-a.id)[0];
    if(child&&!tags.includes('status:done')&&['yours','done'].includes(stage)){stage='passed';holder='todo';hop('Todo',child.id/1000);t=Math.max(t,child.id/1000);}
    if(!stage)continue;
    const age=now-t;
    // A todo someone has since edited is being worked on: passed on, not stuck.
    const worked=!!child&&(child.updated||child.id)-child.id>60e6;
    // Only a jot can be answered, so without one there is nothing to ask of you.
    const stuck=!j?'':stage==='saved'?'Your reply is saved, but it was not sent to an agent.':
      stage==='queued'&&age>agentReplyExpires?'Never picked up. The dispatcher skips replies older than 6 hours; send it again.':
      stage==='queued'&&age>600000?'Waiting '+agentDuration(age)+' for the dispatcher. It may be at its hourly cap or not running.':
      stage==='stalled'?'The run on '+holder+' stopped reporting.':
      stage==='failed'?'The run on '+holder+' failed.':
      stage==='passed'&&age>1800000&&!worked?'Left as a todo ('+(child.summary||child.name)+'). Nothing picks those up; reply to hand it on.':'';
    threads.push({id,jot:j||null,stage,holder,asked,said,from,t,trail,fyi,stuck,child:child||null,
      title:j?.summary||j?.name||title||asked||'Jot '+id,open:stage!=='done'});
  }
  const order=['saved','stalled','failed','queued','passed','running','handoff','yours','done'];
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
  const owed=[{id:(base-90000000)*1000,tags:['todo','for:human','atlas'],summary:'Choose a name for the film',
    text:'Three names are on the shortlist.\n\nNext: pick one, then an agent renders the titles.'}];
  return {raw,pending,threadJots,todos,owed};
}

const agentIcons={
  bell:'<path d="M5 10a7 7 0 0114 0v4l2 4H3l2-4zM10 21h4"/>',
  feed:'<path d="M2 12h5l3-8 4 16 3-8h5"/>',
  time:'<path d="M3 4h18M3 9h7m4 0h4M6 14h10m-4 5h9"/>',
  pause:'<path d="M8 5v14M16 5v14" stroke-width="3"/>',play:'<path d="M6 4l13 8-13 8z"/>',
  mute:'<path d="M3 9h4l5-4v14l-5-4H3zM16 10l5 5m0-5-5 5"/>',
  sound:'<path d="M3 9h4l5-4v14l-5-4H3zM16 9q3 3 0 6m3-9q6 6 0 12"/>',
  eye:'<path d="M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/>',
  send:'<path d="M12 20V5m-6 6 6-6 6 6"/>',
  check:'<path d="M4 12.5l5 5L20 6.5"/>',
  open:'<path d="M14 4h6v6m0-6-9 9M18 14v5a1 1 0 01-1 1H5a1 1 0 01-1-1V7a1 1 0 011-1h5"/>',
  close:'<path d="M6 6l12 12M18 6 6 18"/>',
  reset:'<path d="M4 4v6h6M4.6 10A8.5 8.5 0 113.5 13"/>',
  help:'<path d="M8.5 8.8a3.6 3.6 0 117 1.1c-.6 1.9-3.5 2.2-3.5 4.6M12 18.6h.01"/>'
};
function agentIcon(name){
  return '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linejoin="round" stroke-linecap="round" aria-hidden="true">'+agentIcons[name]+'</svg>';
}

// What each computer looks like, from its role in the home inventory or else its name.
const agentGlyphs={
  desktop:'<rect x="2.5" y="3.5" width="19" height="12.5" rx="1.8"/><path d="M9 20.5h6M12 16v4.5"/>',
  laptop:'<path d="M4.5 5.5h15v10h-15zM2 18.5h20l-1.5 1.8h-17z"/>',
  server:'<rect x="4" y="2.5" width="16" height="5.5" rx="1.2"/><rect x="4" y="9.25" width="16" height="5.5" rx="1.2"/>'+
    '<rect x="4" y="16" width="16" height="5.5" rx="1.2"/><path d="M7 5.25h.01M7 12h.01M7 18.75h.01M11 5.25h6M11 12h6M11 18.75h6"/>',
  nas:'<rect x="5" y="2.5" width="14" height="19" rx="2"/><path d="M8 6.5h8M8 10.5h8M12 17.5h.01"/>',
  phone:'<rect x="6.5" y="2" width="11" height="20" rx="2.6"/><path d="M11 18.5h2"/>',
  router:'<rect x="3" y="12" width="18" height="7" rx="1.6"/><path d="M7 12 5 4M17 12l2-8M7 15.5h.01M10.5 15.5h.01"/>',
  gadget:'<rect x="4" y="7" width="16" height="10" rx="2"/><path d="M8 17v3M16 17v3M8 12h.01M12 12h4"/>',
  node:'<path d="M12 2.5l8.2 4.75v9.5L12 21.5l-8.2-4.75v-9.5z"/><circle cx="12" cy="12" r="3"/>'
};
const agentKindNames={desktop:'Desktop computer',laptop:'Laptop',server:'Server',nas:'Network storage',phone:'Phone',
  router:'Network equipment',gadget:'Small device',node:'Device Loom has no name for'};
function agentKind(name,role=''){
  const first=role.split(/\.\s/)[0],test=s=>
    /phone|mobile|android/.test(s)?'phone':/laptop|notebook|macbook|surface/.test(s)?'laptop':
    /\bnas\b|synology|qnap/.test(s)?'nas':/router|switch|gateway|firewall/.test(s)?'router':
    /desktop|workstation|tower/.test(s)?'desktop':/server|linux|ubuntu|debian|apache|nginx|loom host/.test(s)?'server':'';
  return /\bkvm\b/i.test(name)?'gadget':test((first+' '+name).toLowerCase())||test(role.toLowerCase())||(/^[\d.:a-f]+$/i.test(name)?'node':'desktop');
}
function agentKinds(inventory){
  const kinds=new Map();
  for(const row of inventory.split('\n')){
    const m=row.match(/^\|\s*\**([\w.-]+(?: [\w.-]+)*)\**\s*\|[^|]*\|([^|]*)\|/);
    if(m)kinds.set(m[1].toLowerCase(),agentKind(m[1],m[2].trim()));
  }
  return kinds;
}
// Who an agent is: a mark per family, the same on every computer.
const agentMarks={
  spark:'<path d="M12 3v18M3 12h18M5.6 5.6l12.8 12.8M18.4 5.6 5.6 18.4"/>',
  code:'<path d="M8.5 7 3.5 12l5 5M15.5 7l5 5-5 5"/>',
  weave:agentTaskIcons.weave,
  route:'<path d="M4 12h7l4-6h5M11 12l4 6h5"/>'
};
function agentMark(agent){
  const a=agent.toLowerCase();
  return /claude/.test(a)?'spark':/codex|gpt|copilot/.test(a)?'code':/^loom|triage/.test(a)?'weave':/dispatch/.test(a)?'route':'';
}
const agentRoles={spark:'Claude, an AI agent',code:'Codex, GPT or Copilot, an AI coding agent',
  weave:'One of Loom’s own helpers, which sort and file jots',route:'Starts an agent when you reply through Jot',
  '':'Another agent, shown by its first letter'};
function agentRole(agent){
  return /^unnamed/i.test(agent)?'Something that reads Loom without saying who it is':agentRoles[agentMark(agent)];
}
const agentStageColors={running:'#58f2c8',queued:'#6adfff',handoff:'#b99bff',yours:'#ffc575',
  passed:'#b99bff',saved:'#ff6b81',stalled:'#ff6b81',failed:'#ff6b81',done:'#7d8aa6'};

function agentState(g,now){
  if(g.waits.length)return ['wait','Waiting on you'];
  if(g.run)return ['live','Working '+agentDuration(now-(g.run.started||g.run.t))];
  if(g.live)return ['live','Active '+agentAge(now,g.t)];
  return [g.warm?'warm':'dormant','Last seen '+agentAge(now,g.t)];
}
const agentTitle=e=>e.jot?.summary||e.jot?.name||e.taskLabel||e.summary||e.task||'';
const agentStuck=p=>p.threads.find(th=>th.stuck)?.stuck||'';
// Anything on the map in plain words: what it is, how it is doing, and whether it needs the user.
function agentDescribe(h,now,inbox=[],decisions=[]){
  const {kind,item}=h,idle='Nothing needed from you',count=(n,one,many)=>n+' '+(n===1?one:many);
  if(kind==='devices')return {name:'Devices',what:'Choose what the map draws, and see how each one is doing.',state:'',act:''};
  if(kind==='you'){
    const later=decisions.length?count(decisions.length,'decision','decisions')+' when you have time':'',need=inbox.filter(e=>!e.fyi).length,fyi=inbox.length-need;
    return {name:'You',what:'The sun of this map. What agents ask or tell you collects here.',
      state:[need?count(need,'thing is','things are')+' waiting on you':'',fyi?count(fyi,'message','messages')+' to read, no answer needed':'',later].filter(Boolean).join(' · ')||'Nothing new',
      act:need?'Needs you: open it to answer':idle,need:!!need};
  }
  if(kind==='station'&&item.phone){
    const n=item.waiting;
    return {name:'Your phone',what:'The small ship. Agents’ messages reach you here, and your replies leave from here.',
      state:n?count(n,'message waits','messages wait')+' for you':'Nothing waiting',act:n?'Needs you: open it to answer':idle,need:!!n};
  }
  if(kind==='station'){
    const bad=item.problems||[],live=item.agents.filter(g=>g.live).map(g=>agentName(g.agent)),waits=item.agents.filter(g=>g.waits.length).map(g=>agentName(g.agent));
    return {name:item.name,what:(agentKindNames[item.kind]||agentKindNames.desktop)+' · '+count(item.agents.length,'agent','agents'),
      state:live.length?live.join(', ')+(live.length>1?' are':' is')+' active here':item.t?'Quiet. Last activity '+agentAge(now,item.t):'Quiet',
      act:!waits.length&&bad.length?count(bad.length,'problem','problems')+': '+bad[0]:waits.length?'Needs you: '+waits.join(', ')+(waits.length>1?' are':' is')+' waiting for your answer':idle,need:!!waits.length};
  }
  if(kind==='agent'){
    const [,text]=agentState(item,now),doing=item.doing?.summary||agentVerbs[item.doing?.kind]||'';
    const base={name:agentName(item.agent)+' on '+item.device,what:agentRole(item.agent),need:!!item.waits.length,
      act:item.waits.length?'Needs you: open it to answer':idle};
    if(item.waits.length)return {...base,state:'Asked about: '+agentTitle(item.waits[0])+(item.waits.length>1?' and '+(item.waits.length-1)+' more':'')};
    return {...base,state:text+(doing?' · '+doing:'')};
  }
  const {stage,place,from,to,work,threads}=item,stuck=agentStuck(item),waits=stage==='yours';
  const where=stage==='queued'?(to?' for '+to:''):['handoff','passed'].includes(stage)?(place==='You'?'':' to '+place):waits?(from?' · asked from '+from:''):place==='You'?'':' on '+place;
  const talks=threads.length+item.asks.length,said=waits&&threads.find(th=>th.stage==='yours')?.said||item.title;
  return {name:item.name,what:(item.tag?'Project':'Task')+(talks?' · '+count(talks,'conversation','conversations'):' · seen from what agents write in Loom'),
    state:(stage==='running'&&!threads.length?agentName(work.agent)+' is working'+where:agentStages[stage]+where)+(said&&said!==item.name?' · '+said:'')+' · '+agentAge(now,item.t),
    act:stuck?'Needs you: '+stuck:waits?'Needs you: open it to answer':idle,need:!!stuck||waits};
}
// The map key. Every body, mark and stage drawn on the map has an entry here. Only the symbol
// shows until it is pointed at, so each text has to make sense alone.
const agentLegendStages=[[['running'],'Circling a computer: an agent there is working on the project'],[['queued'],'On its way to an agent, waiting for it to start'],
  [['handoff','passed'],'Passed to another agent'],[['yours'],'Beside your phone, or you: the project waits for your answer'],
  [['saved','stalled','failed'],'A stuck project: it needs you'],[['done'],'Parked: a quiet project, where it was last worked on']];
const agentFormKey={
  planet:['<circle cx="12" cy="12" r="8.5" fill="#1277dc" stroke="none"/><path d="M5 8c4-2 6 2 9 1s4-3 5-1M4 14c4 0 5 3 9 2s5-2 7-1" stroke="#2fe0c8"/>','A planet: a server. Its towns light up while an agent is active there'],
  ringed:['<circle cx="12" cy="12" r="6" fill="#7c86ff" stroke="none"/><ellipse cx="12" cy="12" rx="11" ry="3.5" stroke="#d7c8ff" transform="rotate(-18 12 12)"/>','A ringed planet: network storage'],
  station:['<ellipse cx="12" cy="12" rx="10" ry="4.5" stroke="#7ff0ff"/><path d="M12 4v16M2 12h20" stroke="#5f8bff"/>','A space station: a desktop computer'],
  cruiser:['<path d="M2 9l4-1 10 1 6 3-6 3-10 1-4-1zM6 8l1-3h5l1 3" fill="#6a3dff" stroke="#38d6ff" stroke-width="1.5"/>','A large ship: a laptop, which travels'],
  scout:['<path d="M4 7l5 3 10 2-10 2-5 3 2-5z" fill="#ff5fb0" stroke="#ffc575" stroke-width="1.5"/>','The small ship: your phone. Messages for you arrive here'],
  gate:['<ellipse cx="12" cy="12" rx="6" ry="10" stroke="#2fe0d0" stroke-width="2.6" stroke-dasharray="4 1.6"/>','The gate: your router, the way out to the internet'],
  rock:['<path d="M6 8l5-4 7 3 2 7-6 6-8-2-2-5z" fill="#5866a0" stroke="#a9b8e8" stroke-width="1.5"/>','An asteroid: a small device, or one Loom has no name for']
};
function agentLegend(){
  const svg=body=>'<svg viewBox="0 0 24 24" fill="none" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">'+body+'</svg>';
  const ring=(color,extra='')=>svg('<circle cx="12" cy="12" r="5" fill="'+color+'" fill-opacity=".4"/><circle cx="12" cy="12" r="10" stroke="'+color+'" '+extra+'/>');
  const marker=(color,name)=>svg('<circle cx="12" cy="12" r="10.5" fill="#080c28" stroke="'+color+'"/><g stroke="'+color+'" transform="translate(5.5 5.5) scale(.54)">'+agentTaskIcons[name]+'</g>');
  const marks=Object.entries(agentMarks).map(([k,path])=>[svg('<g stroke="'+agentQuiet+'">'+path+'</g>'),agentRoles[k]]);
  const letter=(ch,text)=>['<span class="key-letter-a">'+ch+'</span>',text];
  const flags={yours:'?',saved:'!'};
  return [
    ['Bodies: computers',[['<span class="key-letter-a key-you-a">2</span>','The sun: you, with the number of things waiting on you'],
      ...Object.values(agentFormKey).map(([body,text])=>[svg(body),text]),
      [ring('#58f2c8','stroke-dasharray="15 6"'),'Turning ring: something is active on this computer'],[ring('#ffc575'),'Amber ring: an agent here is waiting on you']]],
    ['Markers: projects',[[marker('#3fd0ff','camera'),'A project. Each one keeps its own color and icon. Point at it for its state and its jots'],
      ...agentLegendStages.map(([stages,text])=>{
        const c=agentStageColors[stages[0]],flag=flags[stages[0]];
        return [svg('<circle cx="12" cy="12" r="5.5" fill="#8fa9f0"'+(stages[0]==='done'?' fill-opacity=".35"':'')+'/><circle cx="12" cy="12" r="10" stroke="'+c+'"'+(stages[0]==='running'?' stroke-dasharray="5 4"':'')+'/>'+
          (flag?'<text x="12" y="16" text-anchor="middle" font-size="12" font-weight="700" fill="#0a0e2c">'+flag+'</text>':'')),text];
      })]],
    ['Routes',[[svg('<path d="M2 19Q9 5 22 6" stroke="#3fd0ff" stroke-width="1.6"/><path d="M2 19Q9 5 22 6" stroke="#fff" stroke-width="2.6" stroke-dasharray=".1 5.6"/>'),'Bright line: the route a project is on now. Its dots move the way it goes'],
      [svg('<path d="M2 19Q9 5 22 6" stroke="#3fd0ff" stroke-width="1.6" stroke-dasharray="3 3.5" stroke-opacity=".75"/>'),'Dashed line: where a project has been in the last three days']]],
    ['Small icons: agents',[...marks,letter('A',agentRoles['']),letter('?',agentRole('Unnamed agent'))]]
  ];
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
  // A plain jot marked for the user keeps its tags: one reply may not settle it.
  const plain=e.kind==='note';
  const remove=plain?[]:triage?['tbd','status:needs-input','status:unprocessed']:['notify','notify:seen','replied','reply:loom'];
  const tags=(j.tags||[]).filter(t=>!remove.includes(t));
  tags.push(...(plain?[]:triage?['status:unprocessed']:['notify:seen','replied','reply:loom']));
  const body={text:(j.text||'').trimEnd()+'\n\nyou: '+text,tags,editor:'user'};
  return request('/jots/'+e.id+'?expect_updated='+e.revision,{method:'PATCH',headers,body:JSON.stringify(body)});
}

// Jot's link to Loom carries Jot's address and key in the fragment, which never reaches a server.
// Kept in this browser, they let a reply go through Jot, exactly as if typed there, so the
// dispatcher can start an agent on it. Without them a reply can only be saved in Loom.
function agentJotKey(){
  try{
    if(typeof location!=='undefined'&&/[#&]k=/.test(location.hash)){
      const p=new URLSearchParams(location.hash.slice(1)),url=new URL(p.get('jot')||'');
      if(/^https?:$/.test(url.protocol)&&p.get('k'))localStorage.setItem('loom-jot',JSON.stringify({url:url.origin,k:p.get('k')}));
      p.delete('jot');p.delete('k');
      const rest=p.toString().replace(/=(&|$)/g,'$1');
      history.replaceState(null,'',location.pathname+location.search+(rest?'#'+rest:''));
    }
    return JSON.parse(localStorage.getItem('loom-jot')||'null');
  }catch{return null;}
}
agentJotKey();
async function sendAgentReply(e,text,request,jot=agentJotKey(),post=fetch){
  if(!agentStarts(e))return saveAgentReply(e,text,request).then(()=>'saved');
  const refused=text=>Object.assign(Error(text),{connect:true});
  if(!jot)throw refused('Not sent yet. Connect this browser to Jot first.');
  // "reply" answers a message still waiting. "send" goes on with a conversation that is past that:
  // a reply that was only saved, or a message already read. It needs no text if a reply is there.
  const body=e.kind==='notify'?{id:Number(e.id),action:'reply',text,revision:e.revision}:
    {id:Number(e.id),action:'send',...(text?{text}:{})};
  let r;
  // A simple POST, so no preflight: jot reads the key from ?k= on this route.
  try{r=await post(jot.url+'/jot/remind?k='+encodeURIComponent(jot.k),{method:'POST',cache:'no-store',
    headers:{'Content-Type':'text/plain'},body:JSON.stringify(body)});}
  catch{throw refused('Not sent. Could not reach Jot at '+jot.url+'.');}
  if(r.status===404)throw refused('Not sent. Jot did not accept this browser’s key. Connect it again.');
  if(!r.ok)throw Error('Not sent. Jot answered '+r.status+'.');
  return 'sent';
}
// Whether a reply to this is meant to start an agent.
function agentStarts(e){return !!e.jot&&['notify','unsent','again','note'].includes(e.kind);}
// Everything on a project that needs you. Its marker, its row and its details all go by this.
const agentAsks=(p,inbox)=>inbox.filter(e=>p.threads.some(th=>th.id===e.id)||p.asks.some(a=>a.id?a.id===e.id:a.key===e.key&&a.task===e.task));
// What a to-do wants next, from its own words: a "Next:" or "Open:" line, else how it begins.
function agentNextStep(text=''){
  const lines=text.trim().split('\n'),lead=/^[\s#>*-]*(?:next(?: steps?)?|open(?: questions?)?|to decide|decide|decision|question|waiting (?:on|for)[^:]{0,30}|needs? [^:]{0,30})\**\s*(?::\**\s*(.*)|$)/i;
  const cut=t=>t.length>420?t.slice(0,419).trimEnd()+'…':t;
  for(let i=0;i<lines.length;i++){
    const m=lines[i].match(lead);
    if(!m||!m[1]&&!/^\s*(#|\*\*)|:\**\s*$/.test(lines[i]))continue;
    const rest=[];
    if(m[1])rest.push(m[1]);
    else for(let k=i+1;k<lines.length&&!/^\s*#/.test(lines[k])&&(lines[k].trim()||!rest.length);k++)if(lines[k].trim())rest.push(lines[k]);
    if(rest.length)return cut(rest.join('\n'));
  }
  return cut(text.trim().split(/\n\s*\n/)[0]);
}

// The address Jot is opened with, or its link to Loom, holds the same key.
function agentJotLink(text){
  try{
    const u=new URL(text.trim()),p=new URLSearchParams(u.hash.slice(1)),k=p.get('jot')?p.get('k'):u.searchParams.get('k');
    const from=p.get('jot')?new URL(p.get('jot')):u;
    return k&&/^https?:$/.test(from.protocol)?{url:from.origin,k}:null;
  }catch{return null;}
}
// What sending will do, said before it is sent.
function agentReplyPlan(e,jot){
  if(e.kind==='note'&&jot)return {text:'Sending starts an agent that does what you write, usually within a minute.'};
  if(agentStarts(e))return !jot?{text:'To start an agent from this browser, connect it to Jot once.',connect:true}:
    {text:e.kind==='unsent'?'Your saved reply goes to an agent, usually within a minute.':'Sending starts an agent on this, usually within a minute.'};
  if(e.kind==='ask')return {text:'Your answer is saved on the jot. Loom’s triage reads it on its next run.'};
  return {text:'Your answer is saved in Loom, where '+agentName(e.agent)+' looks for it.'};
}
function agentSentNote(e,how){
  return how==='sent'?'Sent. An agent should start within a minute.':how==='sample'?'Sample only. Nothing was sent.':
    agentStarts(e)?'Saved in Loom. No agent was started.':e.kind==='ask'?'Saved. Triage reads it on its next run.':'Saved in Loom.';
}
// A jot that is waiting for the user, or a conversation with an agent, as something the reply box
// can answer. "unsent" is a reply no agent will pick up by itself; "again" goes on after a message
// that was read. A reply on its way, or one an agent is on, is neither.
function agentReplyTarget(j,now=Date.now()){
  const tags=j.tags||[],has=t=>tags.includes(t),busy=has('agent:working')||has('replied');
  const kind=has('notify')?'notify':
    has('replied')&&!has('agent:working')&&(has('reply:loom')||now-(j.updated||j.id)/1000>agentReplyExpires)?'unsent':
    has('tbd')||has('status:needs-input')?'ask':has('notify:seen')&&!busy?'again':
    has('for:human')&&!has('status:done')?'note':'';
  return kind&&{kind,id:j.id,jot:j,revision:j.updated||j.id,agent:agentAlias(j.editor||'user'),question:agentQuestion(j,kind)};
}
// The reply box, the same on the map and in both jot views. Classes come from the page it sits on.
function agentReplyForm(e,{request,field='',button='go-a',preview=false,ready=()=>true,onSent,onFail}){
  const unsent=e.kind==='unsent';
  const box=el('div','answer-a'),form=el('form','reply-a'),input=el('textarea',field),send=el('button',button,unsent?'Send to an agent':'Send');
  const plan=el('div','plan-a');
  input.rows=unsent?1:2;input.maxLength=1000;input.required=!unsent;
  input.placeholder=unsent?'Add to your reply (optional)':e.fyi||e.kind==='again'?'Reply (optional)':e.kind==='note'?'Decide, or say what an agent should do':'Your answer';
  input.setAttribute('aria-label','Reply');
  input.oninput=()=>{input.style.height='auto';input.style.height=Math.min(input.scrollHeight+2,220)+'px';};
  input.onkeydown=ev=>{if(ev.key==='Enter'&&(ev.metaKey||ev.ctrlKey)){ev.preventDefault();form.requestSubmit();}};
  send.type='submit';form.append(input,send);box.append(form,plan);
  const explain=()=>{
    const p=preview?{text:'Sample only. Nothing is sent.'}:agentReplyPlan(e,agentJotKey());
    plan.replaceChildren(el('span','',p.text));plan.classList.toggle('warn-a',!!p.connect);
    if(e.kind==='note'&&!preview){
      const keep=el('button','link-a','Only add it to the jot');keep.type='button';keep.onclick=()=>deliver(true);plan.append(' ',keep);
    }
    if(!p.connect)return;
    const b=el('button','link-a','Connect');b.type='button';b.onclick=()=>connect(false);plan.append(' ',b);
  };
  // With send, the reply typed above goes as soon as the key is in.
  function connect(sending){
    const row=el('div','connect-a'),link=el('input',field),save=el('button',button,sending?'Connect and send':'Connect'),cancel=el('button','link-a','Cancel');
    link.placeholder='Jot’s address, with its key';link.autocomplete='off';link.setAttribute('aria-label','Jot’s address');
    save.type=cancel.type='button';cancel.onclick=explain;
    save.onclick=()=>{
      const jot=agentJotLink(link.value);
      if(!jot){onFail(Error('That address has no Jot key in it. Copy it from the browser where Jot works.'));return;}
      try{localStorage.setItem('loom-jot',JSON.stringify(jot));}catch{onFail(Error('This browser will not store the key.'));return;}
      explain();
      if(sending)form.requestSubmit();
    };
    link.onkeydown=ev=>{if(ev.key==='Enter'){ev.preventDefault();save.onclick();}};
    row.append(link,save,cancel);
    // A saved reply is already in Loom, so only a new one can be kept without sending it.
    if(sending&&!unsent){
      const keep=el('button','link-a','Save without sending');keep.type='button';keep.onclick=()=>deliver(true);row.append(keep);
    }
    plan.classList.toggle('warn-a',sending);
    plan.replaceChildren(el('span','',(sending?'Not sent yet: this browser needs Jot’s key. ':'')+
      'Paste the full address you open Jot with. Or open Jot in this browser and use its Loom link. You only do this once.'),row);
    link.focus();
  }
  explain();
  form.onsubmit=ev=>{ev.preventDefault();deliver(false);};
  async function deliver(saveOnly){
    const text=input.value.trim();
    if(!text&&!unsent||send.disabled||!ready())return;
    if(!preview&&!saveOnly&&agentStarts(e)&&!agentJotKey()){connect(true);return;}
    send.disabled=true;input.readOnly=true;
    try{
      const how=preview?'sample':saveOnly?(await saveAgentReply(e,text,request),'saved'):await sendAgentReply(e,text,request);
      onSent(agentSentNote(e,how),how);
    }catch(err){
      send.disabled=false;input.readOnly=false;
      if(err.connect)connect(true);
      onFail(err.status===409?Error('This changed while you were writing. Copy your answer, then open it again.'):err);
    }
  }
  return box;
}

// "Got it": notify becomes notify:seen, the same as dismissing on the phone. Nothing else changes.
async function dismissAgentMessage(e,request){
  const j=await request('/jots/'+e.id);
  if((j.updated||j.id)!==e.revision)throw Object.assign(Error('Message changed'),{status:409});
  const tags=(j.tags||[]).filter(t=>t!=='notify'&&t!=='notify:seen').concat('notify:seen');
  return request('/jots/'+e.id+'?expect_updated='+e.revision,{method:'PATCH',
    headers:{'Content-Type':'application/json'},body:JSON.stringify({tags,editor:'user'})});
}

// Done with it: whatever was still open on the jot ends here.
async function closeAgentItem(e,request){
  const over=['notify','notify:seen','replied','reply:loom','agent:working','tbd','status:needs-input','status:unprocessed','status:done'],tags=(e.jot.tags||[]);
  const next=tags.filter(t=>!over.includes(t)&&!t.startsWith('handoff:')).concat(tags.some(t=>over.includes(t))?['notify:seen']:[],'status:done');
  return request('/jots/'+e.id+'?expect_updated='+(e.jot.updated||e.jot.id),{method:'PATCH',
    headers:{'Content-Type':'application/json'},body:JSON.stringify({tags:next,editor:'user'})});
}

// HEALTH, from the status feed of a home dashboard: what is wrong with each computer, and how it is doing.
// Found by the computer's name, a part of it, or its kind, since a dashboard may just call it "nas".
function agentHealth(feed,names,kinds,now){
  const out=new Map(),list=x=>Array.isArray(x)?x:[],secs=now/1000;
  const size=n=>n>=1e12?(n/1e12).toFixed(1)+' TB':Math.round(n/1e9)+' GB';
  const of=host=>{
    const id=String(host||'').toLowerCase(),all=names.map(n=>n.toLowerCase()),alike=all.filter(n=>kinds.get(n)===id);
    const key=all.includes(id)?id:all.find(n=>id.length>2&&n.includes(id))||(alike.length===1?alike[0]:id);
    if(!out.has(key))out.set(key,{problems:[],facts:[],links:[],up:0});
    return out.get(key);
  };
  if(!feed||typeof feed!=='object')return out;
  const late=(at,every)=>at&&secs-at>every*4;
  if(late(feed.generated,feed.interval_s||600)){out.stale=(secs-feed.generated)*1000;return out;}
  for(const c of list(feed.checks)){
    const h=of(c.host);
    if(c.ok)h.up++;else h.problems.push(c.name+' is down'+(c.detail?' ('+c.detail+')':''));
    if(c.link)h.links.push({name:c.name,url:c.link,ok:!!c.ok});
  }
  const volume=(h,v)=>{
    if(!v.size||h.facts.some(f=>f.name===(v.mount||v.label)))return;
    const part=v.used/v.size;
    h.facts.push({name:v.mount||v.label,value:size(v.size-v.used)+' free',part});
    if(part>.92)h.problems.push((v.mount||v.label)+' is '+Math.round(part*100)+'% full');
    if(v.health&&v.health!=='Healthy')h.problems.push((v.mount||v.label)+' reports '+v.health);
  };
  for(const v of list(feed.storage))volume(of(v.host),v);
  for(const [name,x] of Object.entries(feed.hosts||{})){
    const h=of(name);
    if(late(x.at,900)){h.problems.push('No status report for '+agentDuration((secs-x.at)*1000));continue;}
    if(x.cpu_temp)h.facts.push({name:'Processor',value:Math.round(x.cpu_temp)+' °C'});
    if(x.mem?.total)h.facts.push({name:'Memory',value:size(x.mem.available)+' free',part:1-x.mem.available/x.mem.total});
    if(x.uptime_s)h.facts.push({name:'Running for',value:agentDuration(x.uptime_s*1000)});
    for(const v of list(x.volumes))volume(h,v);
    for(const d of list(x.smart))if(d.passed===false||d.media_errors>0)h.problems.push('Drive '+(d.model||d.dev)+(d.passed===false?' is failing':' has '+d.media_errors+' media errors'));
    for(const u of list(x.units))if(u.active!=='active')h.problems.push(u.name+' is '+u.active);
  }
  for(const b of list(feed.backups)){
    const h=of(b.host);
    if(!b.ok)h.problems.push(b.name+' failed'+(b.detail?' ('+b.detail+')':''));
    else if(b.last&&b.every_h&&secs-b.last>b.every_h*5400)h.problems.push(b.name+' is overdue');
  }
  return out;
}
// Where that feed is, named in the inventory jot: a page that passes it on with postMessage.
const agentFeedUrl=inventory=>inventory.match(/^\W*status feed:?\W*(https?:\/\/[^\s)>*]+)/im)?.[1]||'';

// The projects on the map as a list: one row each, whatever number of markers it has.
function agentFleet(tasks,decisions=[]){
  const rows=new Map();
  for(const p of tasks){
    const stuck=!!agentStuck(p),waits=p.stage==='yours',s=p.stage;
    const [rank,text]=stuck?[0,'Stuck, needs you']:waits?[0,'Needs your answer']:s==='running'?[1,'Running on '+p.place]:
      s==='queued'?[2,'Waiting for an agent'+(p.to?' on '+p.to:'')]:s==='handoff'?[2,'On its way to '+p.place]:
      s==='passed'?[2,'Left for another agent']:[3,'Quiet'+(p.place==='You'?'':' on '+p.place)];
    let r=rows.get(p.family);
    if(!r)rows.set(p.family,r={family:p.family,name:p.name,look:p.look,rank,item:p,lines:[]});
    if(rank<r.rank)Object.assign(r,{rank,item:p});
    const color=stuck?agentStageColors.stalled:agentStageColors[s];
    if(!r.lines.some(l=>l.text===text))r.lines.push({rank,text,color});
  }
  for(const [family,r] of rows){
    const n=decisions.filter(d=>d.tag===family).length;
    if(n)r.lines.push({rank:4,text:n+(n===1?' decision':' decisions')+' for you',color:'#c9b8ff'});
  }
  for(const r of rows.values())r.lines.sort((a,b)=>a.rank-b.rank);
  return [...rows.values()].sort((a,b)=>a.rank-b.rank||b.item.t-a.item.t);
}
function viewAgents(target,inboxOnly=false){
  const root=el('section','ag'),find=s=>root.querySelector(s);
  const pref=inboxOnly?{...agentPrefs,preview:false,sound:false,history:false}:agentPrefs;
  const icon=agentIcon,esc=escHtml,base=Date.now();
  target.append(root);
  if(inboxOnly)root.classList.add('inbox-only-a');
  root.innerHTML=`
    <div class="bar-a row-a">
      <button class="ask-a" data-help="Everything that needs you, in one list. Answer or close each one there."></button>
      <button class="gear-a" title="Devices" data-help="Choose which devices the map draws, and see how they are doing."></button>
      <span class="mode-a" role="status">Connecting</span><span class="grow-a"></span>
      <button class="icon-a preview-a"></button><button class="icon-a audio-a"></button>
      <button class="icon-a pause-a"></button><button class="icon-a past-a" title="History" aria-label="History" data-help="A timeline and a list of everything the agents did.">${icon('time')}</button>
      <button class="icon-a key-a" title="Map key" aria-label="Map key" data-help="Shows or hides the card that says what the symbols mean.">${icon('help')}</button>
    </div>
    <div class="info-a"><b class="cut-a"></b><span class="act-a"></span><span class="what-a"></span><span class="state-a"></span></div>
    <div class="error-a" role="alert" hidden></div>
    <div class="view-a">
    <div class="legend-a" role="group" aria-label="Map key" hidden>${agentLegend().map(([title,rows])=>`<div role="group" aria-label="${title}">${rows.map(([mark,text])=>
      `<span class="key-item-a" tabindex="0" role="img" aria-label="${text}">${mark}</span>`).join('')}</div>`).join('')}</div>
    <div class="stage-a">
      <div class="space-a" role="group" aria-label="Computers, agents and projects"><canvas class="sky-a"></canvas><div class="hits-a"></div></div>
      <button class="icon-a reset-a" title="Reset the view" aria-label="Reset the view" data-help="Turns the map back to where it started." hidden>${icon('reset')}</button>
      <div class="sheet-a" role="dialog" hidden></div>
      <div class="peek-a" role="group" aria-label="Task details" hidden></div>
      <div class="note-a" role="status"></div>
    </div>
    <div class="fleet-a" role="group" aria-label="Projects" hidden></div>
    </div>
    <div class="history-a" hidden>
      <div class="detail-a box-a row-a" hidden></div>
      <div class="board-a">
        <div class="time-a box-a">
          <div class="row-a cap-a">${icon('time')}<h2 class="grow-a">Timeline</h2><div class="ranges-a"></div></div>
          <div class="lanes-a"></div>
        </div>
        <div class="box-a stream-a">
          <div class="row-a cap-a">${icon('feed')}<h2 class="grow-a">Events</h2><span class="count-a"></span></div>
          <div class="scroll-a"></div>
        </div>
      </div>
    </div>`;
  let disposed=false,paused=false,loading=false,live=false,now=base,offset=0,selected='',model,chosen=null;
  let epoch=0,after=0,serial=0,raw=[],pending=[],runs=[],triage=0,historyEnabled=true,ctx,tries=0;
  let hosts=new Map(),kinds=new Map(),answers=[],threadJots=[],todos=[],hits=[],names=[],sheet=null,over=null,known=new Map(),was=null,peek=null,fleetSig='';
  let owed=[],feed=null,feedUrl='',health=new Map(),drawn={};
  try{drawn=JSON.parse(localStorage.getItem('loom-map-devices')||'{}')||{};}catch{}
  let keyOpen=!inboxOnly;
  try{keyOpen=(localStorage.getItem('loom-map-key')??(inboxOnly?'0':'1'))==='1';}catch{}
  const order=new Map(),resolved=new Set();
  const abort=new AbortController(),audio=find('.audio-a'),pause=find('.pause-a'),past=find('.past-a');
  const preview=find('.preview-a'),mode=find('.mode-a'),error=find('.error-a'),sky=find('.sky-a'),pane=find('.sheet-a'),card=find('.peek-a');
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
  function note(text){
    const n=find('.note-a');n.textContent=text;n.classList.add('show-a');
    clearTimeout(note.timer);note.timer=setTimeout(()=>n.classList.remove('show-a'),6000);
  }
  function controls(){
    mode.textContent=pref.preview?(paused?'Sample paused':'Sample'):paused?'Paused':error.hidden?(live?'Live':'Connecting'):'Offline';
    mode.classList.toggle('warn-a',paused||pref.preview||!error.hidden);
    const set=(b,name,label,on,help)=>{b.innerHTML=icon(name);b.title=label;b.dataset.help=help;b.setAttribute('aria-label',label);b.setAttribute('aria-pressed',!!on);};
    set(preview,'eye',pref.preview?'Leave sample':'Sample data',pref.preview,'Made-up activity that shows how the map works. Nothing is sent.');
    set(audio,pref.sound?'sound':'mute',pref.sound?'Sound on':'Sound off',pref.sound,'Plays a sound when an agent writes or asks something.');
    set(pause,paused?'play':'pause',paused?'Resume':'Pause',paused,'Stops the map from updating until you resume.');
    find('.key-a').setAttribute('aria-pressed',keyOpen);find('.legend-a').hidden=!keyOpen;
    past.setAttribute('aria-pressed',!!pref.history);
    find('.history-a').hidden=!pref.history;
  }
  preview.onclick=()=>{pref.preview=!pref.preview;render();};
  audio.onclick=async()=>{
    if(pref.sound){pref.sound=false;controls();return;}
    try{ctx=ctx||new AudioContext();await ctx.resume();pref.sound=true;chime(true);}
    catch(e){note('Audio unavailable in this browser');}
    controls();
  };
  pause.onclick=()=>{paused=!paused;controls();if(!paused)poll();};
  past.onclick=()=>{pref.history=!pref.history;controls();paint();};
  find('.key-a').onclick=()=>{
    keyOpen=!keyOpen;controls();
    try{localStorage.setItem('loom-map-key',keyOpen?'1':'0');}catch{}
  };
  // THE PANEL: whatever is under the pointer, else what is open, else how to use the map.
  function info(){
    if(!model)return;
    const h=over||sheet,d=h?.help?{name:h.help[0],what:h.help[1],state:'',act:''}:h?agentDescribe(h,now,model.inbox,model.decisions):
      {...agentDescribe({kind:'you'},now,model.inbox,model.decisions),name:'Synapse',
        what:matchMedia('(hover:none)').matches?'Tap anything to see what it is. Drag sideways to turn the map.':'Point at anything to see what it is, click to open it, drag to turn the map.'};
    find('.info-a').classList.toggle('need-a',!!d.need);
    const need=inboxFor(e=>!e.fyi).length,later=model.decisions.length,ask=find('.ask-a'),bad=[...health.values()].reduce((n,h)=>n+h.problems.length,0);
    ask.textContent=need?need+' waiting on you':later?'Nothing waiting · '+later+(later===1?' decision':' decisions'):'Nothing waiting on you';
    ask.classList.toggle('go-a',!!need);ask.title=ask.textContent;
    const gear=find('.gear-a');gear.textContent='Devices'+(bad?' · '+bad+(bad===1?' problem':' problems'):'');gear.classList.toggle('bad-a',!!bad);
    for(const [cls,text] of [['b',d.name],['.act-a',d.act],['.what-a',d.what],['.state-a',d.state]]){
      const n=find('.info-a '+cls);if(n.textContent!==text)n.textContent=text;n.title=text;
    }
  }
  const openYou=()=>{sheet={kind:'you'};over=null;renderSheet();};
  find('.ask-a').onclick=openYou;
  find('.gear-a').onclick=()=>{if(sheet?.kind==='devices'){closeSheet();return;}sheet={kind:'devices'};over=null;renderSheet();};
  // The panel goes where its "needs you" points.
  find('.info-a').onclick=()=>{if(!sheet&&find('.info-a').classList.contains('need-a'))openYou();};
  function look(ev){
    const g=ev.target.closest('.space-a [data-k]'),b=ev.target.closest('[data-help]'),row=ev.target.closest('.fleet-a [data-family]');
    const next=g?hits[+g.dataset.k]:row?{kind:'task',item:fleet.get(row.dataset.family)}:b?{help:[b.title,b.dataset.help]}:null;
    if(next!==over){over=next;info();}
    spot(row?{family:row.dataset.family}:g&&topicOf(next),!!row);
    if(ev.type!=='pointerover'||ev.pointerType!=='mouse')return;
    if(next?.kind==='task'&&g)showPeek(next,g);
    else if(card.contains(ev.target))clearTimeout(peek?.timer);
    else if(peek){clearTimeout(peek.timer);peek.timer=setTimeout(hidePeek,350);}
  }
  root.addEventListener('pointerover',look);root.addEventListener('focusin',look);
  root.addEventListener('pointerleave',ev=>{if(ev.pointerType==='mouse'){over=null;info();hidePeek();spot(null);}});
  function filter(key){
    selected=key;chosen=null;
    find('.stream-a .scroll-a').scrollTop=0;
    paint();
  }
  for(const [n,s] of [[15,'15m'],[60,'1h'],[1440,'24h'],[10080,'7d']]){
    const b=el('button','',s);
    b.dataset.minutes=n;
    b.onclick=()=>{pref.minutes=n;chosen=null;paint();};
    find('.ranges-a').append(b);
  }
  function label(e){
    if(e.kind==='handoff')return 'Handoff → '+agentName(e.to)+' · '+e.to_device;
    if(e.kind==='message')return 'Message → '+agentName(e.to);
    if(e.shared)return agentVerbs[e.kind]+' · shared with '+agentName(e.shared.agent);
    return agentVerbs[e.kind];
  }
  const duration=e=>e.duration==null?'':(e.duration<1?'<1ms':agentDuration(e.duration))+(e.kind==='triage'||e.kind==='error'?' API':'');
  const age=t=>{const s=el('span','age-a',agentAge(now,t));s.dataset.time=t;return s;};
  async function openJotById(id){
    try{const j=await api('/jots/'+id);if(!disposed)openJot(j);}
    catch(err){note(err.message);}
  }
  function iconButton(name,label,cls=''){
    const b=el('button','icon-a '+cls);b.innerHTML=icon(name);b.title=label;b.setAttribute('aria-label',label);
    return b;
  }

  // THE SHEET: details on demand, for whatever was tapped. Polls refresh it unless a draft is open.
  function closeSheet(){sheet=null;over=null;pane.hidden=true;pane.classList.remove('wide-a');pane.replaceChildren();info();aim();}
  const textButton=(label,run,cls='')=>{const b=el('button','quiet-a '+cls,label);b.type='button';b.onclick=run;return b;};
  function head(markHtml,title,sub,color){
    const top=el('div','row-a head-a');
    const mark=el('span','badge-a');mark.innerHTML=markHtml;mark.style.setProperty('--g',color);
    const text=el('div','grow-a');
    text.append(el('b','cut-a',title));
    if(sub)text.append(el('div','sub-a cut-a',sub));
    const close=iconButton('close','Close');close.onclick=closeSheet;
    top.append(mark,text,close);
    return top;
  }
  const markSvg=(path,letter)=>path?'<svg viewBox="0 0 24 24">'+path+'</svg>':'<span>'+esc(letter)+'</span>';
  function prose(text,cls){
    const box=el('div',cls);
    for(const p of agentLinks(text)){
      if(!p.url){box.append(p.text);continue;}
      const a=el('a','',p.url);a.href=p.url;a.target='_blank';a.rel='noopener noreferrer';box.append(a);
    }
    return box;
  }
  // What led to a question: the earlier conversation and the jots it links to, read in place.
  // A page one of them points at (a mockup, a report) loads in a frame, and only when asked for.
  function background(e){
    const text=(e.jot?.text||'').trim(),earlier=text&&text!==(e.question||'').trim()?text:'',links=(e.jot?.links||[]).slice(0,5);
    if(!earlier&&!links.length)return null;
    const box=el('div','back-a');box.hidden=true;
    let loaded=false;
    const part=(title,body,id)=>{
      const p=el('section');p.append(el('b','',title),prose(body||'No details.','back-text-a'));
      const row=el('div','row-a acts-a'),frames=[];
      const pages=[...new Set(agentLinks(body).filter(l=>l.url&&new URL(l.url).origin!==location.origin).map(l=>l.url))].slice(0,3);
      for(const url of pages){
        const frame=el('iframe');frame.hidden=true;frame.title=url;
        frame.setAttribute('sandbox','allow-scripts allow-same-origin');frame.referrerPolicy='no-referrer';
        const name=pages.length>1?new URL(url).pathname.split('/').filter(Boolean).at(-1)||new URL(url).hostname:'linked page';
        const b=textButton('Show '+name,()=>{
          frame.hidden=!frame.hidden;if(!frame.src)frame.src=url;
          b.textContent=(frame.hidden?'Show ':'Hide ')+name;
        });
        row.append(b);frames.push(frame);
      }
      if(id)row.append(textButton('Open jot',()=>openJotById(id)));
      if(row.childNodes.length)p.append(row);
      p.append(...frames);box.append(p);
    };
    const b=textButton('Show background',async()=>{
      const open=box.hidden;
      box.hidden=!open;b.setAttribute('aria-expanded',open);b.textContent=open?'Hide background':'Show background';
      pane.classList.toggle('wide-a',!!pane.querySelector('[aria-expanded=true]'));
      if(!open||loaded)return;
      loaded=true;
      if(earlier)part('The whole conversation',earlier);
      const wait=el('div','sub-a','Loading…');box.append(wait);
      const jots=await Promise.all(links.map(id=>api('/jots/'+id).catch(()=>null)));
      wait.remove();
      for(const j of jots)if(j)part(j.summary||j.name||'Linked jot',j.text,j.id);
      if(jots.includes(null))box.append(el('div','sub-a','A linked jot could not be opened.'));
    });
    b.setAttribute('aria-expanded','false');
    return {button:b,box};
  }
  // Ends an item for good. The jot is read again first, so nothing written meanwhile is lost.
  function closeButton(jot,done){
    const b=textButton('Mark done',async()=>{
      b.disabled=true;
      try{
        if(!pref.preview)await closeAgentItem({id:jot.id,jot:await api('/jots/'+jot.id)},api);
        done('Marked done');
      }catch(err){note(err.status===409?'This changed just now. Try again.':err.message);b.disabled=false;}
    });
    b.title='Nothing more is needed on this';
    return b;
  }
  // A to-do left for you: one line until it is opened, then what it wants and a box to answer.
  const decisionsFor=test=>model.decisions.filter(d=>test(d)&&!resolved.has('d'+d.id+'-'+d.revision));
  function decision(d){
    const box=el('article','due-a'),b=el('button','jot-row-a'),body=el('div','due-body-a');
    body.hidden=true;b.type='button';b.setAttribute('aria-expanded','false');
    b.append(el('span','grow-a',d.jot.summary||d.jot.name||'Jot '+d.id),age(d.t));
    b.onclick=async()=>{
      const open=body.hidden;
      body.hidden=!open;b.setAttribute('aria-expanded',open);
      if(!open||body.childNodes.length)return;
      body.append(el('div','sub-a','Loading…'));
      let j=d.jot;
      if(!pref.preview)try{j=await api('/jots/'+d.id);}catch(err){body.replaceChildren();body.hidden=true;b.setAttribute('aria-expanded','false');note(err.message);return;}
      const gone=text=>{resolved.add('d'+d.id+'-'+d.revision);box.remove();note(text);tries=4;poll();};
      const e=agentReplyTarget(j),row=el('div','row-a acts-a'),back=pref.preview?null:background({jot:j});
      body.replaceChildren(prose(agentNextStep(j.text)||'No details.','said-a'));
      if(e)body.append(agentReplyForm(e,{request:api,preview:pref.preview,onSent:gone,onFail:err=>note(err.message)}));
      if(back)row.append(back.button);
      if(!pref.preview)row.append(textButton('Open jot',()=>openJotById(d.id)));
      row.append(closeButton(j,gone));body.append(row);
      if(back)body.append(back.box);
    };
    box.append(b,body);
    return box;
  }
  function decisionList(list,most=6){
    const box=el('div','jots-a');
    if(!list.length)return box;
    box.append(el('div','jots-head-a','Your decisions, no hurry'),...list.slice(0,most).map(decision));
    if(list.length>most){
      const more=textButton('Show all '+list.length,()=>{more.setAttribute('aria-expanded','true');more.hidden=true;box.append(...list.slice(most).map(decision));});
      box.append(more);
    }
    return box;
  }
  // A conversation that waits for nothing can still be picked up again.
  function talk(th){
    const box=el('article','msg-a'),row=el('div','row-a acts-a'),e=th.jot&&agentReplyTarget(th.jot);
    box.append(taskBody(th));
    if(e&&agentStarts(e)){
      const b=textButton('Reply',()=>{
        b.setAttribute('aria-expanded','true');b.hidden=true;
        const form=agentReplyForm(e,{request:api,preview:pref.preview,onFail:err=>note(err.message),onSent:text=>{form.remove();b.setAttribute('aria-expanded','false');note(text);tries=4;poll();}});
        box.insertBefore(form,row);form.querySelector('textarea').focus();
      });
      row.append(b);
    }
    if(!pref.preview)row.append(textButton('Open jot',()=>openJotById(th.id)));
    if(row.childNodes.length)box.append(row);
    return box;
  }
  // How a computer is doing, from the status feed.
  function healthBox(h){
    const box=el('div','health-a');
    for(const p of h.problems)box.append(el('div','reason-a',p));
    for(const f of h.facts){
      const row=el('div','fact-a');row.append(el('span','cut-a',f.name));
      const bar=el('i','');if(f.part!=null){bar.className='bar-of-a'+(f.part>.92?' full-a':'');bar.style.setProperty('--p',Math.round(f.part*100)+'%');}
      row.append(bar,el('span','',f.value));box.append(row);
    }
    if(h.links.length){
      const row=el('div','links-a');
      for(const l of h.links)if(/^https?:\/\//i.test(l.url)){
        const a=el('a',l.ok?'':'down-a',l.name);a.href=l.url;a.target='_blank';a.rel='noopener noreferrer';row.append(a);
      }
      box.append(row);
    }
    return box;
  }
  function message(e){
    const box=el('article','msg-a'+(e.fyi?' fyi-a':'')+(e.kind==='stuck'?' stuck-a':''));
    const key=e.kind==='stuck'?'s'+e.id+'-'+e.thread.stage:e.jot?'j'+e.id+'-'+e.revision:e.reply_name;
    if(e.kind==='stuck'){
      box.append(taskBody(e.thread,false));
      // Whatever a reply can move on is moved on from here.
      const to=e.thread.jot&&agentReplyTarget(e.thread.jot);
      const gone=text=>{resolved.add(key);box.remove();note(text);tries=4;poll();};
      if(to&&agentStarts(to))box.append(agentReplyForm(to,{request:api,preview:pref.preview,onFail:err=>note(err.message),onSent:gone}));
      const row=el('div','row-a acts-a');
      row.append(closeButton(e.thread.jot,gone));
      if(!pref.preview)row.append(textButton('Open jot',()=>openJotById(e.id)));
      box.append(row);
      return box;
    }
    const title=agentTitle(e),asked=(e.question||e.summary||'').trim(),same=!asked||asked===title.trim();
    const top=el('div','row-a meta-a');top.append(el('b','grow-a',title),age(e.t));
    const where=e.agent==='You'?'you':agentName(e.agent)+(e.device&&e.device!=='Unknown device'?' on '+e.device:'');
    box.append(top,el('div','from-a',same||e.agent==='You'?'From '+where:where+(e.fyi?' says:':' asks:')));
    if(!same)box.append(prose(asked,'said-a'));
    const finish=text=>{
      resolved.add(key);box.remove();pane.classList.toggle('wide-a',!!pane.querySelector('[aria-expanded=true]'));
      note(text);tries=4;poll();
    };
    box.append(agentReplyForm(e,{request:api,preview:pref.preview,onSent:finish,onFail:err=>note(err.message)}));
    const acts=el('div','row-a acts-a'),back=pref.preview?null:background(e);
    if(back)acts.append(back.button);
    if(e.id&&!pref.preview)acts.append(textButton('Open jot',()=>openJotById(e.id)));
    if(e.kind==='notify'&&e.id){
      const ok=textButton('Got it, no reply',async()=>{
        ok.disabled=true;
        try{
          if(!pref.preview)await dismissAgentMessage(e,api);
          finish('Got it. Nothing more waits on this.');
        }catch(err){note(err.status===409?'This message changed. Look again.':err.message);ok.disabled=false;}
      });
      acts.append(ok);
    }else if(e.jot)acts.append(closeButton(e.jot,finish));
    if(acts.childNodes.length)box.append(acts);
    if(back)box.append(back.box);
    return box;
  }
  function inboxFor(test){
    return model.inbox.filter(e=>test(e)&&!resolved.has(e.kind==='stuck'?'s'+e.id+'-'+e.thread.stage:e.jot?'j'+e.id+'-'+e.revision:e.reply_name));
  }
  // Everything open on a project, and the jots to read next. The lists load when they are asked for.
  const taskMark=p=>'<svg viewBox="0 0 24 24">'+agentTaskIcons[p.look.icon]+'</svg>';
  const taskState=p=>{
    const d=agentDescribe({kind:'task',item:p},now,model.inbox),box=el('div','task-state-a'+(d.need?' need-a':''));
    box.append(el('b','',d.need?d.act:d.state));
    if(d.need)box.append(el('span','',d.state));
    return box;
  };
  const related=new Map();
  function relatedJots(tag){
    const old=related.get(tag);
    if(old&&Date.now()-old.at<60000)return old.jots;
    const q='/jots?brief=1&limit=5&tag='+encodeURIComponent(tag);
    const jots=Promise.all([api(q+'&tag=todo&not_tag=status:done'),api(q)]).then(sets=>sets.map(s=>s.jots));
    related.set(tag,{at:Date.now(),jots});
    jots.catch(()=>related.delete(tag));
    return jots;
  }
  function jotList(p){
    const box=el('div','jots-a'),seen=new Set();
    const group=(title,jots)=>{
      const fresh=jots.filter(j=>j.id&&!seen.has(j.id));
      if(!fresh.length)return;
      box.append(el('div','jots-head-a',title));
      for(const j of fresh){
        seen.add(j.id);
        const b=el('button','jot-row-a');b.type='button';b.title='Open this jot';
        b.innerHTML=icon('open');b.append(el('span','cut-a grow-a',j.summary||j.name||j.title||'Jot '+j.id));
        b.onclick=()=>{if(pref.preview){note('Sample data has no jots to open');return;}hidePeek();openJotById(j.id);};
        box.append(b);
      }
    };
    group('This task',[...p.threads.map(th=>({id:th.id,summary:th.title})),...p.asks.map(e=>({id:e.id,summary:agentTitle(e)})),
      ...(p.work?.id?[{id:p.work.id,summary:p.work.summary}]:[])]);
    if(!p.tag||pref.preview)return box;
    const wait=el('div','sub-a','Loading more jots…');box.append(wait);
    relatedJots(p.tag).then(([open,recent])=>{wait.remove();group('Open work on '+p.name,open);group('Recent',recent);if(peek)placePeek();},
      ()=>{wait.textContent='Could not load more jots.';});
    return box;
  }
  // THE HOVER CARD: a project's state and jots beside its marker. Everything holds still while it is
  // open, so a moving marker can be pointed at and the card can be reached.
  function hidePeek(){
    if(!peek)return;
    clearTimeout(peek.timer);peek=null;card.hidden=true;card.replaceChildren();
  }
  function placePeek(){
    const s=find('.stage-a').getBoundingClientRect(),b=peek.box,w=card.offsetWidth,h=card.offsetHeight;
    const right=b.right-s.left+4,x=right+w<s.width-8?right:b.left-s.left-w-4;
    card.style.left=Math.max(8,x)+'px';
    card.style.top=Math.max(8,Math.min(b.top-s.top-12,s.height-h-8))+'px';
  }
  function showPeek(h,g){
    if(sheet)return;
    if(peek?.id===h.item.key){clearTimeout(peek.timer);return;}
    hidePeek();
    const p=h.item,top=el('div','row-a head-a'),mark=el('span','badge-a task-badge-a');
    peek={id:p.key,timer:0,box:g.getBoundingClientRect()};
    mark.innerHTML=taskMark(p);mark.style.setProperty('--g',p.look.color);
    top.append(mark,el('b','grow-a cut-a',p.name),age(p.t));
    const waits=agentDescribe(h,now,model.inbox).need,said=p.asks[0]?.question||p.threads[0]?.said||'';
    card.append(top,taskState(p));
    if(said)card.append(el('div','line-a',said));
    const row=el('div','row-a acts-a');
    row.append(textButton(waits?'Answer':'Show details',()=>{hidePeek();sheet={kind:'task',item:p};renderSheet();},waits?'go-a':''));
    card.append(row,jotList(p));
    card.hidden=false;placePeek();
  }
  function renderSheet(){
    if(!sheet)return;
    hidePeek();
    pane.classList.remove('wide-a');
    const {kind,item}=sheet,body=document.createDocumentFragment();
    if(kind==='devices'){
      const all=[...scene.all].sort((a,b)=>(b.problems.length>0)-(a.problems.length>0)||b.drawn-a.drawn||a.name.localeCompare(b.name));
      body.append(head('<svg viewBox="0 0 24 24">'+agentGlyphs.desktop+'</svg>','Devices','Ticked ones are on the map','#7ff0ff'));
      for(const b of all){
        const row=el('div','row-a device-row-a'),tick=el('input'),name=el('button','jot-row-a'),text=el('span','grow-a'),h=health.get(b.key);
        tick.type='checkbox';tick.checked=b.drawn;tick.setAttribute('aria-label','Draw '+b.name+' on the map');
        tick.onchange=()=>{
          drawn={...drawn,[b.key]:tick.checked};
          try{localStorage.setItem('loom-map-devices',JSON.stringify(drawn));}catch{}
          drawSky();
        };
        const say=b.problems.length?b.problems.length+(b.problems.length===1?' problem':' problems'):h?(h.up?h.up+(h.up===1?' service up':' services up'):'Healthy'):agentKindNames[b.kind]||'';
        text.append(el('b','cut-a',b.name),el('span','sub-a'+(b.problems.length?' bad-a':''),say));
        name.type='button';name.append(text);name.onclick=()=>{sheet={kind:'station',item:b};renderSheet();};
        row.append(tick,name);body.append(row);
      }
      if(health.stale)body.append(el('div','reason-a','The status feed is '+agentDuration(health.stale)+' old, so health is not shown.'));
      body.append(el('div','sub-a','A project on a device that is not drawn is still in the project list. Devices no agent has used start unticked if they are network gear.'));
    }else if(kind==='you'||item.phone){
      const list=inboxFor(()=>true),need=list.filter(e=>!e.fyi).length;
      body.append(head('<svg viewBox="0 0 24 24"><circle cx="12" cy="8" r="4"/><path d="M4 21c1-5 4-7 8-7s7 2 8 7"/></svg>',
        need?need+' waiting on you':'Nothing waiting on you',list.length>need?(list.length-need)+' to read, no answer needed':'','#ffc575'));
      for(const e of list)body.append(message(e));
      if(!item?.phone)body.append(decisionList(decisionsFor(()=>true)));
    }else if(kind==='station'){
      const s=item;
      body.append(head('<svg viewBox="0 0 24 24">'+(agentGlyphs[s.kind]||agentGlyphs.desktop)+'</svg>',s.name,
        s.agents.length?s.agents.length+' agent'+(s.agents.length===1?'':'s'):agentKindNames[s.kind]||'','#8fa9f0'));
      const h=health.get(s.key);if(h)body.append(healthBox(h));
      for(const g of s.agents){
        const [st,text]=agentState(g,now),row=el('button','who-a '+st+'-a');
        const path=agentMarks[g.mark];
        row.style.setProperty('--g',g.color);
        row.innerHTML=`<span class="badge-a">${markSvg(path,agentLetter(g.agent))}</span>`;
        const t=el('span','grow-a');t.append(el('b','cut-a',agentName(g.agent)),el('span','sub-a cut-a',text+(g.waits.length?' · '+agentTitle(g.waits[0]):g.live?' · '+(g.doing.summary||''):'')));
        row.append(t);
        row.onclick=()=>{sheet={kind:'agent',item:g};renderSheet();};
        body.append(row);
      }
    }else if(kind==='agent'){
      const g=item,path=agentMarks[g.mark],[st,text]=agentState(g,now);
      body.append(head(markSvg(path,agentLetter(g.agent)),agentName(g.agent)+' on '+g.device,agentRole(g.agent),g.color));
      const state=el('div','state-line-a '+st+'-a');state.append(el('i','dot-a'),el('span','',text));
      body.append(state);
      const d=g.doing;
      if(d.summary||d.project){
        const now_=el('div','doing-line-a');
        if(g.task||d.project){const tag=el('span','proj-a',g.task?.name||d.project);tag.style.color=g.color;now_.append(tag);}
        now_.append(document.createTextNode(d.summary||''));
        body.append(now_);
      }
      for(const e of inboxFor(e=>e.key===g.key))body.append(message(e));
      const rows=(model.nodes.get(g.key)?.rows||[]).slice(0,5);
      if(rows.length){
        const recent=el('div','recent-a');
        for(const e of rows){
          const r=el('div','row-a');
          r.append(el('span','verb-a',agentVerbs[e.kind]||e.kind),el('span','grow-a cut-a',e.summary||''),age(e.t));
          recent.append(r);
        }
        body.append(recent);
      }
    }else if(kind==='task'){
      const p=item,ids=new Set(p.threads.map(th=>th.id));
      body.append(head(taskMark(p),p.name,p.tag?'Project':'Task',p.look.color),taskState(p));
      const mine=agentAsks(p,model.inbox);
      for(const e of inboxFor(e=>mine.includes(e)))body.append(message(e));
      for(const e of mine)ids.delete(e.id);
      if(p.tag)body.append(decisionList(decisionsFor(d=>d.tag===p.tag),4));
      for(const th of p.threads)if(ids.has(th.id))body.append(talk(th));
      body.append(jotList(p));
    }
    pane.replaceChildren(body);pane.hidden=false;
    info();aim();
  }
  function refreshSheet(){
    if(!sheet||pane.contains(document.activeElement)&&document.activeElement.tagName==='TEXTAREA')return;
    if([...pane.querySelectorAll('textarea')].some(t=>t.value.trim())||pane.querySelector('[aria-expanded=true],.connect-a'))return;
    sheet=follow(sheet);
    renderSheet();
  }
  // The same computer, agent or task in the latest model.
  function follow(h){
    if(h.kind==='devices')return h;
    if(h.kind==='station'){const b=scene?.all.find(b=>b.key===h.item.key);if(b&&!b.drawn)return {kind:'station',item:b};}
    const id=h=>h.kind==='you'?'':h.item.key;
    return hits.find(x=>x.kind===h.kind&&id(x)===id(h))||h.kind==='task'&&hits.find(x=>x.kind==='task'&&x.item.family===h.item.family)||h;
  }
  function pick(target){
    const g=target.closest('[data-k]'),h=g?hits[+g.dataset.k]:over;
    if(!h||h.help){closeSheet();return;}
    sheet=h;over=null;renderSheet();
    if(pref.history&&h.kind==='agent')filter(h.item.key);
  }
  root.addEventListener('keydown',ev=>{if(ev.key==='Escape'&&sheet)closeSheet();});

  // Where a task is: its stage and holder, what the user last asked, the latest agent message,
  // the hops so far, and why it is stuck.
  function taskBody(th,withReason=true,withTop=true){
    const body=document.createDocumentFragment();
    if(withTop){
      const top=el('div','row-a meta-a');
      const who=th.holder&&!['You','todo'].includes(th.holder)?' · '+th.holder:'';
      const stage=el('span','step-a');stage.style.color=agentStageColors[th.stage];stage.textContent=agentStages[th.stage]+who;
      top.append(stage,el('b','grow-a cut-a',th.title),age(th.t));
      body.append(top);
    }
    if(withReason&&th.stuck)body.append(el('div','reason-a',th.stuck));
    else if(!withReason&&th.stuck)body.append(el('div','said-a',th.stuck));
    if(th.asked)body.append(el('div','line-a','You: '+th.asked));
    if(th.said)body.append(el('div','line-a',(th.from||'Agent')+': '+th.said));
    if(th.child)body.append(el('div','line-a','Todo: '+(th.child.summary||th.child.name||th.child.id)));
    const hops=th.trail.map(h=>h.who),shown=hops.slice(-6);
    if(hops.length>1){
      const trail=el('div','trail-a');
      if(hops.length>6)trail.append(el('span','','…'));
      shown.forEach((h,i)=>{if(i)trail.append(el('i',''));trail.append(el('span','',h));});
      body.append(trail);
    }
    return body;
  }

  // THE VIEW. Dragging turns the map. A project pointed at in the list, or whatever is open, is a
  // topic: the map turns and closes in until all of its stops stand apart, and the rest dims.
  const fleet=new Map(),space=find('.space-a'),reset=find('.reset-a'),painter=agentPainter(sky,find('.hits-a'));
  const calm=matchMedia('(prefers-reduced-motion:reduce)'),homeYaw=.35;
  let scene=null,cam=null,yaw=homeYaw,pitch=null,pointed=null,framed='',focus=[],drag=null,ticks=0,last=0,frame=0;
  const topicOf=h=>h?.kind==='devices'?null:h?.kind==='task'?{family:h.item.family}:h?.kind==='station'?{body:h.item.key}:h?.kind==='agent'?{body:h.item.device.toLowerCase()}:null;
  const level=()=>scene.phone?1.05:.5,room=()=>({right:sheet&&scene.W>760?394:0});
  // Pointing marks a topic after a moment, so crossing the list does not swing the map about.
  function spot(topic,turn=false){
    clearTimeout(spot.timer);
    if(JSON.stringify(topic||null)!==JSON.stringify(pointed&&pointed.topic))
      spot.timer=setTimeout(()=>{pointed=topic?{topic,turn}:null;aim();},180);
  }
  function aim(){
    if(!scene)return;
    const topic=pointed?.turn?pointed.topic:topicOf(sheet),next=JSON.stringify([topic,scene.W,scene.sig]);
    painter.focus(pointed?.topic||topic);
    const bodies=topic?agentRelated(scene,topic):[scene.sun,...scene.bodies];
    const turned=topic&&framed!==next&&JSON.stringify(topic)!==JSON.stringify(JSON.parse(framed||'[null]')[0]);
    if(turned&&bodies.length>1)yaw=agentAim(bodies,[scene.sun,...scene.bodies],{yaw,pitch},scene.W,scene.H,{...room(),most:2.4}).yaw;
    framed=next;
    // The top of each route has to fit as well.
    focus=bodies.concat(scene.legs.filter(l=>!topic||(topic.family?l.family===topic.family:bodies.includes(l.a)&&bodies.includes(l.b)))
      .map(l=>{const [x,y,z]=l.pts[l.pts.length>>1];return {x,y,z,r:0};}));
    focus.most=topic?2.4:9;
    reset.hidden=!topic&&Math.abs(Math.sin((yaw-homeYaw)/2))<.02&&pitch===level();
  }
  function tick(t){
    if(disposed)return;
    frame=requestAnimationFrame(tick);
    const dt=Math.min(100,t-last);
    if(!scene||dt<(calm.matches&&!drag?250:24))return;
    last=t;
    if(!calm.matches&&!peek)ticks+=dt;
    const goal=agentFrame(focus,yaw+(calm.matches||drag?0:.07*Math.sin(ticks/9000)),pitch,scene.W,scene.H,{...room(),most:focus.most});
    if(!cam||calm.matches)cam=goal;
    else if(!peek){
      const k=1-Math.exp(-dt/(drag?50:300));
      goal.yaw=cam.yaw+Math.atan2(Math.sin(goal.yaw-cam.yaw),Math.cos(goal.yaw-cam.yaw));
      for(const n in goal)cam[n]+=(goal[n]-cam[n])*k;
    }
    painter.draw(cam,ticks,dt);
  }
  space.onpointerdown=ev=>{if(ev.button===0)drag={id:ev.pointerId,x:ev.clientX,y:ev.clientY,yaw,pitch,moved:false};};
  space.onpointermove=ev=>{
    if(!drag){
      // A route is too thin for a button of its own.
      if(ev.pointerType!=='mouse'||ev.target.closest('[data-k]')||!scene)return;
      const b=space.getBoundingClientRect(),k=painter.route(ev.clientX-b.left,ev.clientY-b.top),h=k==null?null:hits[k];
      space.classList.toggle('on-a',!!h);
      if(h!==over){over=h;info();spot(topicOf(h));}
      return;
    }
    if(ev.pointerId!==drag.id)return;
    const dx=ev.clientX-drag.x,dy=ev.clientY-drag.y;
    if(!drag.moved&&Math.hypot(dx,dy)<6)return;
    if(!drag.moved){drag.moved=true;hidePeek();space.setPointerCapture(ev.pointerId);space.classList.add('turn-a');}
    yaw=drag.yaw-dx*.007;
    if(ev.pointerType==='mouse')pitch=Math.max(.12,Math.min(1.35,drag.pitch+dy*.005));
    reset.hidden=false;
  };
  space.onpointerup=space.onpointercancel=()=>{space.classList.remove('turn-a');space.dataset.moved=drag?.moved?'1':'';drag=null;};
  space.onclick=ev=>{if(space.dataset.moved)space.dataset.moved='';else pick(ev.target);};
  space.onkeydown=ev=>{
    const by={ArrowLeft:.2,ArrowRight:-.2}[ev.key];
    if(by){ev.preventDefault();yaw+=by;reset.hidden=false;}
  };
  reset.onclick=()=>{yaw=homeYaw;pitch=level();closeSheet();};

  // THE PROJECT LIST beside the map.
  function listFleet(){
    const rows=agentFleet(model.tasks,model.decisions),box=find('.fleet-a'),next=JSON.stringify(rows.map(r=>[r.family,r.name,r.look.color,r.lines]));
    for(const r of rows)fleet.set(r.family,r.item);
    if(next===fleetSig)return;
    fleetSig=next;box.hidden=!rows.length;
    box.replaceChildren(el('h2','','Projects'));
    for(const r of rows){
      const b=el('button','project-a'+(r.rank===3?' rest-a':'')),mark=el('span','badge-a task-badge-a'),text=el('span','grow-a');
      b.type='button';b.dataset.family=r.family;mark.innerHTML=taskMark(r);mark.style.setProperty('--g',r.look.color);
      text.append(el('b','cut-a',r.name));
      for(const l of r.lines){const s=el('span','sub-a',l.text);s.style.color=l.color;text.append(s);}
      b.append(mark,text);
      b.onclick=()=>{sheet={kind:'task',item:fleet.get(r.family)};over=null;renderSheet();};
      box.append(b);
    }
  }
  function drawSky(){
    const width=Math.round(space.clientWidth||root.clientWidth||800);
    const out=agentSky(model,now,{width,kinds,order,names,was,health,show:drawn});
    hits=out.hits;
    if(out.sig===scene?.sig){scene.all=out.all;return;}
    if(pitch==null||scene&&scene.phone!==out.phone)pitch=out.phone?1.05:.5;
    scene=out;was=out.places;
    space.style.height=out.H+'px';
    painter.set(out);aim();
  }
  const watch=new ResizeObserver(()=>{if(model&&Math.round(space.clientWidth)!==scene?.W)drawSky();});
  watch.observe(space);
  frame=requestAnimationFrame(tick);

  function detail(){
    const d=find('.detail-a');
    d.hidden=!chosen;
    if(!chosen)return;
    const {e,gap}=chosen;
    d.style.setProperty('--c',model.nodes.get(e.key)?.color||'#88afff');
    const text=el('div','grow-a',agentName(e.agent)+' · '+label(e)+' — '+(e.summary||'Jot '+e.id));
    const parts=[new Date(e.t).toLocaleString(),e.device];
    if(e.origin&&e.origin!==e.device)parts.push('via '+e.origin);
    if(e.duration!=null)parts.push('Duration '+duration(e));
    if(e.response!=null)parts.push('Response time '+agentDuration(e.response));
    if(gap!=null)parts.push(agentDuration(gap)+' after previous event');
    if(e.shared)parts.push(agentDuration(e.interval)+' after '+agentName(e.shared.agent)+' on '+e.shared.device);
    if(e.task)parts.push('Task '+e.task);
    if(e.project)parts.push('Project '+e.project);
    text.append(el('div','mono-a',parts.join('  ·  ')));
    d.replaceChildren(text);
    if(e.id&&!pref.preview){const o=iconButton('open','Open jot');o.onclick=()=>openJotById(e.id);d.append(o);}
    const close=iconButton('close','Close');
    close.onclick=()=>{chosen=null;detail();};
    d.append(close);
  }
  function inspect(e,gap){chosen={e,gap};detail();find('.detail-a').scrollIntoView({block:'nearest'});}
  function stream(rows){
    const section=find('.stream-a'),box=section.querySelector('.scroll-a');
    section.querySelector('.count-a').textContent=rows.length;
    const content=document.createDocumentFragment();
    if(!rows.length)content.append(el('div','empty-a','No events in this window.'));
    rows.slice(0,150).forEach((e,i)=>{
      const b=el('button','event-a');
      const gap=rows[i+1]?e.t-rows[i+1].t:null;
      b.style.setProperty('--c',model.nodes.get(e.key)?.color);
      b.title=[agentName(e.agent),e.device,new Date(e.t).toLocaleString(),e.summary].join(' · ');
      b.innerHTML=`<span class="row-a"><i class="dot-a"></i><strong class="cut-a">${esc(agentName(e.agent))}</strong>
        <span class="cut-a grow-a">${esc(label(e))}</span><span class="mono-a age-a" data-time="${e.t}">${agentAge(now,e.t)}</span></span>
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
      b.title=agentName(n.agent)+' · '+n.device;
      b.setAttribute('aria-pressed',selected===n.key);
      b.innerHTML=`<i class="dot-a" style="color:var(--c)"></i><span class="cut-a">${esc(agentName(n.agent))}<span class="device-a cut-a">${esc(n.device)}</span></span>`;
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
    const all=raw.concat(runs);
    if(triage)all.push({at:triage,kind:'working',task:'triage',agent:'loom-triage',device:'Loom host',summary:'Processing jots'});
    model=agentModel(all,now,pref.minutes,pending,hosts,answers,threadJots,todos,known,owed);
    health=pref.preview?new Map():agentHealth(feed,names,kinds,now);
    listFleet();
    drawSky();
    refreshSheet();
    if(over&&!over.help)over=follow(over);
    info();
    if(!pref.history)return;
    stream(model.rows.filter(e=>!selected||selected===e.key||selected===e.targetKey||selected===e.shared?.key));
    timeline();
    if(!chosen)detail();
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
        ({raw,pending,threadJots,todos,owed}=agentPreview(base,now,pref.sampleDevices));
        fresh=raw.filter(e=>e.at/1000>previous);
      }else{
        const opts={signal:abort.signal},get=path=>api(path,opts);
        const data=await get('/agents?epoch='+epoch+'&after='+after+'&since='+serial);
        if(disposed||paused)return;
        const reset=epoch!==data.epoch;
        if(reset){
          const origin=typeof stats==='undefined'?(await get('/stats')).server?.origin:stats.server?.origin;
          const inventory=await get('/jots/by-name/home-inventory').catch(()=>null);
          known=agentKnownTags((await get('/tags').catch(()=>({tags:[]}))).tags);
          const entries=typeof aclNow==='undefined'?[]:aclNow.entries;
          hosts=agentHosts(inventory?.text||'',origin,data.host,entries);
          kinds=agentKinds(inventory?.text||'');
          watchFeed(agentFeedUrl(inventory?.text||''));
          names=[...new Set(hosts.values())];
          if(names.length>=3)pref.sampleDevices=[hosts.get('Loom host'),...names.filter(n=>n!==hosts.get('Loom host'))].slice(0,3);
        }
        const update=reset||++tries%5===0||data.events.some(e=>e.seq)||triage!==data.triage_start;
        if(update){
          // Tasks also need jots an agent holds or a reply waits on, and todos agents filed for others.
          // A conversation whose message was read is still loaded, so that it can be picked up again.
          const [tr,replied,held,working,filed,seen,mine,...sets]=await Promise.all([get('/triage/runs?limit=100'),get('/jots?brief=1&tag=agent:answer&limit=1024'),
            get('/jots?brief=1&limit=200&tag=replied'),get('/jots?limit=200&tag=agent%3Aworking'),
            get('/jots?brief=1&limit=200&tag=for%3Aagent&not_tag=status%3Adone'),
            get('/jots?brief=1&limit=200&tag=notify%3Aseen'),get('/jots?brief=1&limit=200&tag=for%3Ahuman&not_tag=status%3Adone'),...['notify','tbd','status:needs-input']
            .map(tag=>get('/jots?limit=200&tag='+encodeURIComponent(tag)))]);
          if(disposed||paused)return;
          answers=replied.jots;
          pending=Array.from(new Map(sets.flatMap(s=>s.jots).map(j=>[j.id,j])).values());
          threadJots=Array.from(new Map(seen.jots.concat(sets[0].jots,held.jots,working.jots).map(j=>[j.id,j])).values());
          todos=filed.jots;owed=mine.jots;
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
      if(!first&&arrivals.length)chime(arrivals.some(e=>['notify','ask','question'].includes(e.kind)));
      past.title=historyEnabled?'History':'History (Loom history is off)';
    }catch(e){
      if(disposed)return;
      error.hidden=false;error.textContent='Updates interrupted · '+e.message+' · retrying';
      controls();
    }finally{loading=false;}
  }
  // The feed belongs to another site, so a hidden page from there passes it on. Only that page is heard.
  function watchFeed(url){
    if(url===feedUrl)return;
    feedUrl=url;feed=null;root.querySelector('.feed-a')?.remove();
    if(!url)return;
    const frame=el('iframe','feed-a');frame.hidden=true;frame.title='Status feed';
    frame.setAttribute('sandbox','allow-scripts allow-same-origin');frame.referrerPolicy='origin';frame.src=url;root.append(frame);
  }
  const onFeed=ev=>{
    const frame=root.querySelector('.feed-a');
    if(!frame||ev.source!==frame.contentWindow||ev.origin!==new URL(feedUrl).origin||!ev.data?.checks)return;
    feed=ev.data;if(live&&!paused)paint();
  };
  addEventListener('message',onFeed);
  const timer=setInterval(poll,pref.preview?1000:3000);
  const clock=setInterval(()=>{
    if(disposed||paused||!live||document.hidden||!error.hidden)return;
    const t=Date.now()+offset;
    root.querySelectorAll('.age-a').forEach(a=>{
      a.textContent=a.dataset.timer==='true'?agentDuration(t-a.dataset.time):agentAge(t,+a.dataset.time);
    });
  },1000);
  document.addEventListener('visibilitychange',poll);
  stopAgents=()=>{
    disposed=true;cancelAnimationFrame(frame);clearTimeout(spot.timer);clearInterval(timer);clearInterval(clock);abort.abort();watch.disconnect();
    document.removeEventListener('visibilitychange',poll);removeEventListener('message',onFeed);
    if(ctx)ctx.close();
  };
  pref.sound=false;
  controls();paint();poll();
}
)AGENTS"
