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
    const m=row.match(/^\|\s*\**([\w.-]+(?: [\w.-]+)*)\**\s*\|\s*((?:\d+\.\d+\.\d+)?\.\d+)\b[^|]*\|/);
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

// TASKS. Color on the map always means the project: a task token, the agent on it and the dots on its
// road share it. Computers and idle agents stay one pale blue.
const agentTaskColors=['#3fd0ff','#a78bff','#3ee6a4','#ff86d3','#5e8dff','#d2f05c','#ff9a5a','#d77bff','#2fe0d0','#f7e463',
  '#ff7fa0','#8fe36a','#9db6ff','#ffb0e8'];
const agentQuiet='#b9c6ff';
const agentTaskIcons={
  aperture:'<circle cx="12" cy="12" r="9"/><path d="M12 3l4.5 8M20.5 9h-9M20 16l-4.5-8M12 21l-4.5-8M3.5 15h9M4 8l4.5 8"/>',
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
const agentIconWords=[[/loom/,'weave'],[/post|photo/,'aperture'],[/image|picture/,'picture'],[/deck|card/,'cards'],[/game|play/,'pad'],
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
// One token per project and place: a project that waits on you while an agent works on it elsewhere
// has two. from and to are the ends of the road it is moving along.
const agentStageOrder=['saved','stalled','failed','queued','running','handoff','yours','read','passed','done'];
function agentTasks(threads,inbox,work,moves,now){
  const groups=new Map(),day=86400000,rank=s=>agentStageOrder.indexOf(s);
  const add=(tag,id,place,stage,t,title,road={})=>{
    if(!place||place==='Unknown device')return null;
    const family=String(tag||id),key=JSON.stringify([family,place.toLowerCase()]);
    let g=groups.get(key);
    if(!g)groups.set(key,g={key,tag,family,place,stage:'',from:'',to:'',threads:[],asks:[],work:null,t:0,title:''});
    if(!g.stage||rank(stage)<rank(g.stage))Object.assign(g,{stage,title,from:road.from||'',to:road.to||''});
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
  // conversations stay with the token that is left.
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
function agentModel(raw,now,minutes,pending,hosts=new Map(),answers=[],threadJots=[],todos=[],known=new Map()){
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
  const topicOf=new Map(),work=new Map(),focus=new Map();
  for(const j of [...todos,...threadJots,...pending])topicOf.set(j.id,agentTopic(j,known));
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
    if(!tag||now-e.t>86400000||k==='done'&&!on||['You','Dispatcher'].includes(e.agent)||/^loom-/.test(e.agent)||['seen','question','answered'].includes(k))return;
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
  return {list,nodes,devices:[...devices.values()],rows:rows.reverse(),bands,inbox,since,threads,tasks:board,look,focus,fleet:[...fleet.values()]};
}

// One entry per conversation jot: who holds it now, the hops it took, and whether it is stuck.
// The feed gives the history (replies, runs, messages); the jot's current tags win over it, and
// an open todo that links back to the jot is work passed on to some other agent.
const agentStages={running:'Running',queued:'Queued',handoff:'Handed off',yours:'Your turn',read:'Your turn',
  passed:'Passed on',saved:'Not sent',stalled:'Stalled',failed:'Failed',done:'Done'};
const agentStageHelp={running:'An agent is working on it now',queued:'Your reply is waiting for an agent to start',
  handoff:'Moving to an agent on another computer',yours:'An agent is waiting for your answer',read:'You read it and have not replied',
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
      else if(k==='seen'&&stage==='yours')stage='read';
    }
    const fyi=agentFyi(said);
    if(j){
      // Current tags are the truth; the feed only says how the task got there.
      if(tags.includes('agent:working'))stage=now-pulse<180000?'running':'stalled';
      else if(tags.includes('replied'))stage=tags.includes('reply:loom')?'saved':'queued';
      else if(tags.includes('notify'))stage=fyi?'done':'yours';
      else if(tags.includes('notify:seen'))stage=fyi?'done':'read';
    }else{
      // Loom loads every jot a reply waits on or a message is out for. One it did not load has
      // neither any more: its reply was taken or dismissed, so an old reply event proves nothing.
      if(stage==='queued'||stage==='saved')stage='done';
      else if(stage==='yours')stage='read';
    }
    if(stage==='running'&&now-pulse>180000)stage='stalled';
    const child=todos.filter(c=>(c.links||[]).includes(id)&&(c.tags||[]).includes('todo')&&!c.tags.includes('status:done')&&c.id/1000>=replyAt)
      .sort((a,b)=>b.id-a.id)[0];
    if(child&&['yours','read','done'].includes(stage)){stage='passed';holder='todo';hop('Todo',child.id/1000);t=Math.max(t,child.id/1000);}
    if(!stage)continue;
    const age=now-t;
    // A todo someone has since edited is being worked on: passed on, not stuck.
    const worked=!!child&&(child.updated||child.id)-child.id>60e6;
    const stuck=stage==='saved'?'Your reply is saved, but it was not sent to an agent.':
      stage==='queued'&&age>agentReplyExpires?'Never picked up. The dispatcher skips replies older than 6 hours; send it again.':
      stage==='queued'&&age>600000?'Waiting '+agentDuration(age)+' for the dispatcher. It may be at its hourly cap or not running.':
      stage==='stalled'?'The run on '+holder+' stopped reporting.':
      stage==='failed'?'The run on '+holder+' failed.':
      stage==='passed'&&age>1800000&&!worked?'Left as a todo ('+(child.summary||child.name)+'). Nothing picks those up; reply to hand it on.':'';
    threads.push({id,jot:j||null,stage,holder,asked,said,from,t,trail,fyi,stuck,child:child||null,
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
  node:'<path d="M12 2.5l8.2 4.75v9.5L12 21.5l-8.2-4.75v-9.5z"/><circle cx="12" cy="12" r="3"/>'
};
const agentKindNames={desktop:'Desktop computer',laptop:'Laptop',server:'Server',nas:'Network storage',phone:'Phone',
  router:'Network equipment',node:'Device Loom has no name for'};
function agentKind(name,role=''){
  const first=role.split(/\.\s/)[0],test=s=>
    /phone|mobile|android/.test(s)?'phone':/laptop|notebook|macbook|surface/.test(s)?'laptop':
    /\bnas\b|synology|qnap/.test(s)?'nas':/router|switch|gateway|firewall/.test(s)?'router':
    /desktop|workstation|tower/.test(s)?'desktop':/server|linux|ubuntu|debian|apache|nginx|loom host/.test(s)?'server':'';
  return test((first+' '+name).toLowerCase())||test(role.toLowerCase())||(/^[\d.:a-f]+$/i.test(name)?'node':'desktop');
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
const agentStageColors={running:'#58f2c8',queued:'#6adfff',handoff:'#b99bff',yours:'#ffc575',read:'#ffc575',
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
function agentDescribe(h,now,inbox=[]){
  const {kind,item}=h,idle='Nothing needed from you',count=(n,one,many)=>n+' '+(n===1?one:many);
  if(kind==='you'){
    const need=inbox.filter(e=>!e.fyi).length,fyi=inbox.length-need;
    return {name:'You',what:'The centre of the map. What agents ask or tell you collects here.',
      state:[need?count(need,'thing is','things are')+' waiting on you':'',fyi?count(fyi,'message','messages')+' to read, no answer needed':''].filter(Boolean).join(' · ')||'Nothing new',
      act:need?'Needs you: open it to answer':idle,need:!!need};
  }
  if(kind==='station'){
    const live=item.agents.filter(g=>g.live).map(g=>agentName(g.agent)),waits=item.agents.filter(g=>g.waits.length).map(g=>agentName(g.agent));
    return {name:item.name,what:(agentKindNames[item.kind]||agentKindNames.desktop)+' · '+count(item.agents.length,'agent','agents'),
      state:live.length?live.join(', ')+(live.length>1?' are':' is')+' active here':item.t?'Quiet. Last activity '+agentAge(now,item.t):'Quiet',
      act:waits.length?'Needs you: '+waits.join(', ')+(waits.length>1?' are':' is')+' waiting for your answer':idle,need:!!waits.length};
  }
  if(kind==='agent'){
    const [,text]=agentState(item,now),doing=item.doing?.summary||agentVerbs[item.doing?.kind]||'';
    const base={name:agentName(item.agent)+' on '+item.device,what:agentRole(item.agent),need:!!item.waits.length,
      act:item.waits.length?'Needs you: open it to answer':idle};
    if(item.waits.length)return {...base,state:'Asked about: '+agentTitle(item.waits[0])+(item.waits.length>1?' and '+(item.waits.length-1)+' more':'')};
    return {...base,state:text+(doing?' · '+doing:'')};
  }
  const {stage,place,from,to,work,threads}=item,stuck=agentStuck(item),waits=['yours','read'].includes(stage);
  const where=stage==='queued'?(to?' for '+to:''):['handoff','passed'].includes(stage)?(place==='You'?'':' to '+place):waits?(from?' · asked from '+from:''):place==='You'?'':' on '+place;
  const talks=threads.length+item.asks.length;
  return {name:item.name,what:(item.tag?'Project':'Task')+(talks?' · '+count(talks,'conversation','conversations'):' · seen from what agents write in Loom'),
    state:(stage==='running'&&!threads.length?agentName(work.agent)+' is working'+where:agentStages[stage]+where)+(item.title&&item.title!==item.name?' · '+item.title:'')+' · '+agentAge(now,item.t),
    act:stuck?'Needs you: '+stuck:waits?'Needs you: open it to reply':idle,need:!!stuck||waits};
}
// The map key. Every mark, stage and line style drawn by agentSky has an entry here. Only the symbol
// shows until it is pointed at, so each text has to make sense alone.
const agentLegendStages=[[['running'],'A task being worked on, on the computer it sits on'],[['queued'],'A task on its way to an agent, waiting for it to start'],
  [['handoff','passed'],'A task passed to another agent'],[['yours','read'],'A task waiting for your answer'],
  [['saved','stalled','failed'],'A stuck task: it needs you'],[['done'],'A quiet task, where it was last worked on']];
function agentLegend(){
  const svg=body=>'<svg viewBox="0 0 24 24" fill="none" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">'+body+'</svg>';
  const ring=(color,extra='')=>svg('<circle cx="12" cy="12" r="5" fill="'+color+'" fill-opacity=".4"/><circle cx="12" cy="12" r="10" stroke="'+color+'" '+extra+'/>');
  const lane=(extra='')=>svg('<path d="M1 12h22" stroke="#5a78d8" stroke-width="11" stroke-linecap="butt"/><path d="M1 12h22" stroke="#101a4a" stroke-width="8" stroke-linecap="butt"/>'+extra);
  const token=(color,name)=>svg('<circle cx="12" cy="12" r="11" fill="'+color+'"/><g stroke="#0a0e2c" stroke-width="2.4" transform="translate(4.5 4.5) scale(.62)">'+agentTaskIcons[name]+'</g>');
  const marks=Object.entries(agentMarks).map(([k,path])=>[svg('<g stroke="'+agentQuiet+'">'+path+'</g>'),agentRoles[k]]);
  const letter=(ch,text)=>['<span class="key-letter-a">'+ch+'</span>',text];
  const flags={yours:'?',saved:'!'};
  return [
    ['Tokens: tasks',[[token('#3fd0ff','aperture'),'A project. Each one keeps its own color and icon. Point at it for its state and its jots'],
      [token('#d2f05c','star'),'Another project, in its own color. An agent working on it takes that color too'],
      ...agentLegendStages.map(([stages,text])=>{
        const c=agentStageColors[stages[0]],flag=flags[stages[0]];
        return [svg('<circle cx="12" cy="12" r="5.5" fill="#8fa9f0"'+(stages[0]==='done'?' fill-opacity=".35"':'')+'/><circle cx="12" cy="12" r="10" stroke="'+c+'"'+(stages[0]==='running'?' stroke-dasharray="5 4"':'')+'/>'+
          (flag?'<text x="12" y="16" text-anchor="middle" font-size="12" font-weight="700" fill="#0a0e2c">'+flag+'</text>':'')),text];
      })]],
    ['Roads',[[lane(),'A road. Tasks travel on it between you and the computers'],
      [lane('<path d="M2 12h20" stroke="#3fd0ff" stroke-width="4" stroke-dasharray=".1 6"/>'),'Moving dots: work under way. They run toward you when a task needs your answer']]],
    ['Small icons: agents',[...marks,letter('A',agentRoles['']),letter('?',agentRole('Unnamed agent'))]],
    ['Big circles: computers',[[svg('<g stroke="#8fa9f0">'+agentGlyphs.desktop+'</g>'),'A computer or phone'],
      [ring('#8fa9f0','stroke-dasharray="5 4"'),'Turning ring: something is active on this computer'],[ring('#ffc575'),'Amber ring: an agent here is waiting on you'],
      [ring('#66739a','stroke-opacity=".4"'),'Dim: this computer has been quiet for a while']]],
    ['The centre',[['<span class="key-letter-a key-you-a">2</span>','The number at the centre: things waiting on you'],
      [svg('<circle cx="12" cy="12" r="3.5" fill="#a8dcff"/>'),'Pale dots under you: messages that need no answer']]]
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
function agentStarts(e){return !!e.jot&&['notify','unsent','again'].includes(e.kind);}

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
  if(agentStarts(e))return !jot?{text:'To start an agent from this browser, connect it to Jot once.',connect:true}:
    {text:e.kind==='unsent'?'Your saved reply goes to an agent, usually within a minute.':'Sending starts an agent on this, usually within a minute.'};
  if(e.kind==='ask')return {text:'Your answer is saved on the jot. Loom’s triage reads it on its next run.'};
  if(e.kind==='note')return {text:'Your reply is added to this jot. No agent starts; the next one to open the jot will see it.'};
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
  input.placeholder=unsent?'Add to your reply (optional)':e.fyi||e.kind==='again'?'Reply (optional)':'Your answer';
  input.setAttribute('aria-label','Reply');
  input.oninput=()=>{input.style.height='auto';input.style.height=Math.min(input.scrollHeight+2,220)+'px';};
  input.onkeydown=ev=>{if(ev.key==='Enter'&&(ev.metaKey||ev.ctrlKey)){ev.preventDefault();form.requestSubmit();}};
  send.type='submit';form.append(input,send);box.append(form,plan);
  const explain=()=>{
    const p=preview?{text:'Sample only. Nothing is sent.'}:agentReplyPlan(e,agentJotKey());
    plan.replaceChildren(el('span','',p.text));plan.classList.toggle('warn-a',!!p.connect);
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

// The map: you at the centre, each computer around you with its agents docked to it, roads between
// them, and a token per task. A token rides the road while its task moves, and parks where the task is.
function agentSky(model,now,{width,kinds=new Map(),order=new Map(),esc=s=>s,was=null,still=false}){
  const day=86400000,phone=width<560,W=width;
  const H=phone?Math.round(Math.max(W*1.5,560)):Math.round(Math.min(Math.max(W*.54,510),740));
  // Each computer is a dock: tokens crown it, its agents sit in a row beneath, then its name
  // and what the busy ones are on. The ellipse leaves room above and below for both.
  const ry=(H-(phone?166:186))/2,cy=(phone?68:74)+ry,cx=W/2,rx=W/2-(phone?78:170),R=phone?32:40;
  const stations=new Map(),hits=[];
  const station=name=>{
    const key=name.toLowerCase();
    if(!stations.has(key))stations.set(key,{name,key,agents:[],kind:kinds.get(key)||agentKind(name),color:'#8fa9f0',t:0});
    return stations.get(key);
  };
  for(const f of model.fleet){
    if(f.device==='Jot mobile'||now-f.t>14*day)continue;
    const n=model.nodes.get(f.key),run=n?.active.at(-1),waits=n?.waiting||[],age=now-f.t;
    const s=station(f.device),live=!!run||age<180000&&!['finish','fail','seen'].includes(f.kind);
    const on=model.focus.get(f.key),task=live&&on&&now-on.t<1800000?model.look(on.tag):null;
    s.t=Math.max(s.t,f.t);
    s.agents.push({key:f.key,agent:f.agent,device:f.device,mark:agentMark(f.agent),t:f.t,run,waits,task,
      color:task?.color||agentQuiet,doing:run||f,live,warm:age<1800000});
  }
  const tasks=model.tasks.slice(0,phone?7:12);
  for(const p of tasks)for(const who of [p.place,p.from,p.to])if(who&&!['You','Unknown device'].includes(who))station(who).t||=p.t;
  // Keep each computer where it was: a newcomer takes the next place, the quietest drop off first.
  const list=[...stations.values()].sort((a,b)=>b.t-a.t).slice(0,phone?6:8);
  for(const s of list)if(!order.has(s.key))order.set(s.key,order.size);
  list.sort((a,b)=>order.get(a.key)-order.get(b.key));
  const N=list.length,start=phone?-Math.PI/2:-Math.PI/2+Math.PI/Math.max(N,1),row=phone?42:46;
  list.forEach((s,i)=>{
    s.a=start+i*2*Math.PI/Math.max(N,1);
    s.x=cx+Math.cos(s.a)*rx;s.y=cy+Math.sin(s.a)*ry;
    s.agents.sort((p,q)=>q.live-p.live||q.waits.length-p.waits.length||q.t-p.t);
    s.shown=s.agents.slice(0,phone?4:5);
    const m=s.shown.length;
    s.shown.forEach((g,j)=>{g.x=s.x+(j-(m-1)/2)*30;g.y=s.y+row;});
    s.live=s.agents.some(g=>g.live);s.wait=s.agents.some(g=>g.waits.length);s.warm=s.agents.some(g=>g.warm);
  });
  const at=new Map(list.map(s=>[s.key,s]));
  const me={x:cx,y:cy,you:true},point=who=>who==='You'?me:at.get((who||'').toLowerCase());
  const hit=(kind,item)=>{hits.push({kind,item});return hits.length-1;};
  const trim=(s,n)=>(s||'').length>n?s.slice(0,n-1).trimEnd()+'…':s||'';
  const f1=v=>v.toFixed(1);
  // ROADS. A spoke curves from you to each computer and a ring joins the computers. lane shifts a
  // path sideways, so two tasks on one road keep apart; ox,oy make it relative to a parked token.
  const road=(a,b,lane=0,ox=0,oy=0)=>{
    if(!a||!b||a===b)return '';
    const xy=(x,y)=>f1(x-ox)+' '+f1(y-oy);
    if(!a.you&&!b.you){
      const turn=Math.atan2(Math.sin(b.a-a.a),Math.cos(b.a-a.a)),p=s=>xy(cx+Math.cos(s.a)*(rx+lane),cy+Math.sin(s.a)*(ry+lane));
      return `M${p(a)} A${f1(rx+lane)} ${f1(ry+lane)} 0 0 ${turn>0?1:0} ${p(b)}`;
    }
    const s=a.you?b:a,dx=s.x-cx,dy=s.y-cy,len=Math.hypot(dx,dy)||1,ux=dx/len,uy=dy/len,bend=len*.1+lane;
    const p=xy(cx+ux*(R+10)-uy*lane,cy+uy*(R+10)+ux*lane),q=xy(s.x-ux*28-uy*lane,s.y-uy*28+ux*lane);
    const c=xy((cx+s.x)/2-uy*bend,(cy+s.y)/2+ux*bend);
    return a.you?`M${p} Q${c} ${q}`:`M${q} Q${c} ${p}`;
  };
  // Where each token parks: on the crown of its computer, or round you.
  const parked=new Map(),drawn=[];
  for(const p of tasks){
    const holder=point(p.place);
    if(!holder)continue;
    if(!parked.has(holder))parked.set(holder,[]);
    if(parked.get(holder).length>=(holder.you?7:4))continue;
    parked.get(holder).push(p);drawn.push(p);
  }
  let roads='',flows='',tokens='',defs='',stationsSvg='';
  const lanes=new Map(),lit=new Map(),places=new Map();
  for(const p of drawn){
    if(!places.has(p.family))places.set(p.family,new Set());
    places.get(p.family).add(p.place);
  }
  for(const p of drawn){
    const holder=point(p.place),mates=parked.get(holder),n=mates.indexOf(p),m=mates.length,c=p.look.color,k=hit('task',p);
    const a=-Math.PI/2+(holder.you?(n%2?1:-1)*Math.ceil(n/2)*.6:(n-(m-1)/2)*.68),dist=holder.you?R+29:phone?42:47;
    const x=holder.x+Math.cos(a)*dist,y=holder.y+Math.sin(a)*dist;
    // The ends of the road this task is using: out to the work, or in to you with a question.
    const waits=['yours','read'].includes(p.stage),ends=waits?[point(p.from),me]:p.stage==='running'?[me,holder]:
      p.stage==='queued'?[me,point(p.to)]:p.stage==='handoff'?[point(p.from),holder]:[];
    const far=ends.find(e=>e&&!e.you),lane=far?[0,5,-5][(lanes.get(far)||0)%3]:0;
    const d=ends.length?road(ends[0],ends[1],lane):'';
    if(d){
      lanes.set(far,(lanes.get(far)||0)+1);
      if(ends.some(e=>e.you)&&!lit.has(far))lit.set(far,c);
      flows+=`<path class="flow-a" d="${d}" stroke="${c}"/><path class="reach-a" data-k="${k}" d="${d}"/>`;
    }
    let motion='';
    if(!still){
      const ride=d&&['queued','handoff'].includes(p.stage),from=was?.get(p.family);
      if(ride)motion=`<animateMotion dur="5s" repeatCount="indefinite" calcMode="linear" keyPoints="0;1;1" keyTimes="0;.86;1" path="${road(ends[0],ends[1],lane,x,y)}"/>`+
        '<animate attributeName="opacity" dur="5s" repeatCount="indefinite" values="0;1;1;0" keyTimes="0;.08;.9;1"/>';
      else if(p.stage==='running'&&!holder.you){
        const w=m>1?.1:.5,on=t=>f1(holder.x+Math.cos(a+t)*dist-x)+' '+f1(holder.y+Math.sin(a+t)*dist-y);
        motion=`<animateMotion dur="6s" repeatCount="indefinite" calcMode="spline" keyPoints="0;1;0" keyTimes="0;.5;1" keySplines=".45 0 .55 1;.45 0 .55 1" path="M${on(-w)} A${dist} ${dist} 0 0 1 ${on(w)}"/>`;
      }
      // A task that changed hands since the last drawing travels there once.
      if(!ride&&from&&!from.has(p.place)){
        const left=[...from].find(w=>!places.get(p.family).has(w)),path=left&&road(point(left),holder,lane,x,y);
        if(path)motion+=`<animateMotion class="move-a" begin="indefinite" dur="2.8s" calcMode="linear" keyPoints="0;1" keyTimes="0;1" path="${path}"/>`;
      }
    }
    const stuck=!!agentStuck(p),flag=stuck?'!':waits?'?':'';
    // Names go where nothing is beside them: at both ends of a row, or on top.
    const side=holder.you?(n?Math.sign(Math.cos(a)):0):n===m-1?1:n===0?-1:null;
    const label=side===null||phone&&!holder.you?'':side?`<text class="task-name-a" x="${side*20}" y="4" style="text-anchor:${side>0?'start':'end'}">${esc(trim(p.name,18))}</text>`:
      `<text class="task-name-a" y="-22">${esc(trim(p.name,22))}</text>`;
    tokens+=`<g class="task-a${stuck?' stuck-a':waits?' wait-a':p.stage==='running'?' live-a':p.stage==='done'?' rest-a':''}" data-k="${k}" tabindex="0" role="button"
      transform="translate(${f1(x)} ${f1(y)})" style="--p:${c};--s:${agentStageColors[p.stage]}" aria-label="${esc(p.name+': '+agentStages[p.stage]+(p.title&&p.title!==p.name?', '+p.title:''))}">
      <g>${motion}<circle class="grab-a" r="20"/><circle class="state-ring-a" r="15.5"/><circle class="face-a" r="11.5"/>
      <g class="task-icon-a" transform="translate(-7.2 -7.2) scale(.6)">${agentTaskIcons[p.look.icon]}</g>
      ${flag?`<g class="flag-a" transform="translate(11.5 -11)"><circle r="7"/><text y="4">${flag}</text></g>`:''}${label}</g></g>`;
  }
  const lay=(d,cls='',c='')=>`<g class="road-a${cls}"${c?` style="--p:${c}"`:''}><path class="kerb-a" d="${d}"/><path class="bed-a" d="${d}"/><path class="mid-a" d="${d}"/></g>`;
  if(N>1)roads+=lay(`M${f1(cx-rx)} ${f1(cy)} A${f1(rx)} ${f1(ry)} 0 1 1 ${f1(cx+rx)} ${f1(cy)} A${f1(rx)} ${f1(ry)} 0 1 1 ${f1(cx-rx)} ${f1(cy)}`,' ring-road-a');
  for(const s of list)roads+=lay(road(me,s),lit.has(s)?' lit-a':'',lit.get(s));
  list.forEach((s,i)=>{
    defs+=`<radialGradient id="aura${i}-a"><stop offset="0" stop-color="${s.color}" stop-opacity=".5"/>`+
      `<stop offset=".45" stop-color="${s.color}" stop-opacity=".14"/><stop offset="1" stop-color="${s.color}" stop-opacity="0"/></radialGradient>`;
    const state=s.wait?' wait-a':s.live?' live-a':s.warm?' warm-a':' dormant-a';
    const k=hit('station',s);
    let agents='';
    for(const g of s.shown){
      const gk=hit('agent',g),path=agentMarks[g.mark];
      const st=(g.waits.length?' wait-a':'')+(g.live?' live-a':g.warm?' warm-a':' dormant-a');
      agents+=`<g class="agent-a${st}" data-k="${gk}" tabindex="0" role="button" transform="translate(${f1(g.x)} ${f1(g.y)})"
        style="--g:${g.color}" aria-label="${esc(agentName(g.agent)+' on '+g.device)}">
        <circle class="spin-a" r="14"/><circle class="disc-a" r="10.5"/>
        ${path?`<g class="sign-a" transform="translate(-6.5 -6.5) scale(.54)">${path}</g>`:`<text class="letter-a" y="4">${esc(agentLetter(g.agent))}</text>`}</g>`;
    }
    // What the busy agents are on: one short line each, under the computer's name.
    const base=s.shown.length?row+30:phone?42:48;
    const lines=s.shown.filter(g=>g.live||g.waits.length).slice(0,2).map((g,j)=>{
      const d=g.doing;
      const text=trim(g.waits.length?'Asks: '+agentTitle(g.waits[0]):[g.task?.name||d.project,d.summary||agentVerbs[d.kind]].filter(Boolean).join(' · '),phone?24:32);
      return `<text class="doing-a" y="${base+16+j*15}" fill="${g.color}">${esc(text)}</text>`;
    }).join('');
    stationsSvg+=`<g class="station-a${state}" style="--c:${s.color}">
      <circle class="aura-a" cx="${f1(s.x)}" cy="${f1(s.y)}" r="${phone?62:76}" fill="url(#aura${i}-a)"/>
      <g class="dock-a" data-k="${k}" tabindex="0" role="button" aria-label="${esc(s.name)}" transform="translate(${f1(s.x)} ${f1(s.y)})">
        <circle class="base-a" r="${phone?21:25}"/><circle class="orbit-a" r="${phone?25:29}"/>
        <g class="glyph-a" transform="translate(-13 -13) scale(1.08)">${agentGlyphs[s.kind]||agentGlyphs.desktop}</g>
        <text class="name-a" y="${base}">${esc(s.name)}</text>${lines}
      </g>${agents}</g>`;
  });
  // You: the woven core, ringed in amber while anything waits on you.
  const waiting=model.inbox.filter(e=>!e.fyi).length,fyi=model.inbox.length-waiting;
  let weave='';
  for(let j=0;j<6;j++)weave+=`<ellipse rx="${(R*.78).toFixed(1)}" ry="${(R*.3).toFixed(1)}" transform="rotate(${j*30})"/>`;
  let pips='';
  for(let j=0;j<Math.min(fyi,6);j++){
    const a=Math.PI/2+(j-(Math.min(fyi,6)-1)/2)*.32;
    pips+=`<circle class="pip-a" cx="${(Math.cos(a)*(R+13)).toFixed(1)}" cy="${(Math.sin(a)*(R+13)).toFixed(1)}" r="2.6"/>`;
  }
  const youKey=hit('you',null);
  const you=`<g class="you-a${waiting?' wait-a':''}" data-k="${youKey}" tabindex="0" role="button" transform="translate(${cx} ${cy})"
      aria-label="${waiting?waiting+' waiting on you':'Nothing waiting on you'}">
    <circle r="${R*2.3}" fill="url(#youglow-a)"/><circle class="ring-a" r="${R+6}"/>
    <circle r="${R}" fill="url(#youcore-a)"/><g class="weave-a">${weave}</g>${pips}
    ${waiting?`<text class="count-a" y="${R*.3}">${waiting}</text>`:`<text class="you-label-a" y="4">you</text>`}</g>`;
  const empty=N?'':`<text class="hush-a" x="${cx}" y="${cy+R*2.6}">Quiet. Agents appear here as they work.</text>`;
  const svg=`<defs>${defs}
    <radialGradient id="youglow-a"><stop offset="0" stop-color="#7d5cff" stop-opacity=".5"/><stop offset=".5" stop-color="#2fb8ff" stop-opacity=".13"/><stop offset="1" stop-color="#2fb8ff" stop-opacity="0"/></radialGradient>
    <linearGradient id="youcore-a" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#8b5cff"/><stop offset=".55" stop-color="#3a6dff"/><stop offset="1" stop-color="#19d3ff"/></linearGradient>
  </defs><g class="roads-a">${roads}</g><g class="flows-a">${flows}</g>${stationsSvg}${you}${tokens}${empty}`;
  const sig=JSON.stringify([W,list.map(s=>[s.key,s.kind,s.shown.map(g=>[g.key,g.live,g.warm,g.waits.length,g.doing.summary,g.doing.project,g.color])]),
    drawn.map(p=>[p.key,p.stage,p.from,p.to,p.name,p.title,p.look.color,!!agentStuck(p)]),model.inbox.map(e=>[e.id,e.fyi])]);
  return {svg,W,H,hits,sig,places};
}

function viewAgents(target,inboxOnly=false){
  const root=el('section','ag'),find=s=>root.querySelector(s);
  const pref=inboxOnly?{...agentPrefs,preview:false,sound:false,history:false}:agentPrefs;
  const icon=agentIcon,esc=escHtml,base=Date.now();
  target.append(root);
  if(inboxOnly)root.classList.add('inbox-only-a');
  root.innerHTML=`
    <div class="bar-a row-a">
      <span class="mode-a" role="status">Connecting</span><span class="grow-a"></span>
      <button class="icon-a preview-a"></button><button class="icon-a audio-a"></button>
      <button class="icon-a pause-a"></button><button class="icon-a past-a" title="History" aria-label="History" data-help="A timeline and a list of everything the agents did.">${icon('time')}</button>
      <button class="icon-a key-a" title="Map key" aria-label="Map key" data-help="Shows or hides what the icons, colors, lines and dots mean.">${icon('help')}</button>
    </div>
    <div class="info-a"><b class="cut-a"></b><span class="act-a"></span><span class="what-a"></span><span class="state-a"></span></div>
    <div class="error-a" role="alert" hidden></div>
    <div class="view-a">
    <div class="legend-a" role="group" aria-label="Map key" hidden>${agentLegend().map(([title,rows])=>`<div role="group" aria-label="${title}">${rows.map(([mark,text])=>
      `<span class="key-item-a" tabindex="0" role="img" aria-label="${text}">${mark}</span>`).join('')}</div>`).join('')}</div>
    <div class="stage-a">
      <svg class="sky-a" xmlns="http://www.w3.org/2000/svg" role="group" aria-label="Computers, agents and tasks"></svg>
      <div class="sheet-a" role="dialog" hidden></div>
      <div class="peek-a" role="group" aria-label="Task details" hidden></div>
      <div class="note-a" role="status"></div>
    </div>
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
  let hosts=new Map(),kinds=new Map(),answers=[],threadJots=[],todos=[],hits=[],skySig='',sheet=null,over=null,known=new Map(),was=null,peek=null;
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
    const h=over||sheet,d=h?.help?{name:h.help[0],what:h.help[1],state:'',act:''}:h?agentDescribe(h,now,model.inbox):
      {...agentDescribe({kind:'you'},now,model.inbox),name:'Aether',
        what:matchMedia('(hover:none)').matches?'Tap anything on the map to see what it is.':'Point at anything to see what it is. Click it to open it.'};
    find('.info-a').classList.toggle('need-a',!!d.need);
    for(const [cls,text] of [['b',d.name],['.act-a',d.act],['.what-a',d.what],['.state-a',d.state]]){
      const n=find('.info-a '+cls);if(n.textContent!==text)n.textContent=text;n.title=text;
    }
  }
  function look(ev){
    const g=ev.target.closest('.sky-a [data-k]'),b=ev.target.closest('[data-help]');
    const next=g?hits[+g.dataset.k]:b?{help:[b.title,b.dataset.help]}:null;
    if(next!==over){over=next;info();}
    if(ev.type!=='pointerover'||ev.pointerType!=='mouse')return;
    if(next?.kind==='task'&&g.matches('.task-a'))showPeek(next,g);
    else if(card.contains(ev.target))clearTimeout(peek?.timer);
    else if(peek){clearTimeout(peek.timer);peek.timer=setTimeout(hidePeek,350);}
  }
  root.addEventListener('pointerover',look);root.addEventListener('focusin',look);
  root.addEventListener('pointerleave',ev=>{if(ev.pointerType==='mouse'){over=null;info();hidePeek();}});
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
  function closeSheet(){sheet=null;over=null;pane.hidden=true;pane.classList.remove('wide-a');pane.replaceChildren();info();}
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
  function message(e){
    const box=el('article','msg-a'+(e.fyi?' fyi-a':'')+(e.kind==='stuck'?' stuck-a':''));
    const key=e.kind==='stuck'?'s'+e.id+'-'+e.thread.stage:e.jot?'j'+e.id+'-'+e.revision:e.reply_name;
    if(e.kind==='stuck'){
      box.append(taskBody(e.thread,false));
      // Whatever a reply can move on is moved on from here.
      const to=e.thread.jot&&agentReplyTarget(e.thread.jot);
      if(to&&agentStarts(to))box.append(agentReplyForm(to,{request:api,preview:pref.preview,onFail:err=>note(err.message),
        onSent:text=>{resolved.add(key);box.remove();note(text);tries=4;poll();}}));
      const row=el('div','row-a acts-a');row.append(el('span','grow-a'));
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
          finish('Marked as read');
        }catch(err){note(err.status===409?'This message changed. Look again.':err.message);ok.disabled=false;}
      });
      acts.append(ok);
    }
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
  // THE HOVER CARD: a task's state and jots beside its token. Everything holds still while it is
  // open, so a moving token can be pointed at and the card can be reached.
  function hidePeek(){
    if(!peek)return;
    clearTimeout(peek.timer);peek=null;card.hidden=true;card.replaceChildren();sky.unpauseAnimations?.();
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
    peek={id:p.key,timer:0,box:g.querySelector('.grab-a').getBoundingClientRect()};
    mark.innerHTML=taskMark(p);mark.style.setProperty('--g',p.look.color);
    top.append(mark,el('b','grow-a cut-a',p.name),age(p.t));
    const waits=agentDescribe(h,now,model.inbox).need,said=p.asks[0]?.question||p.threads[0]?.said||'';
    card.append(top,taskState(p));
    if(said)card.append(el('div','line-a',said));
    const row=el('div','row-a acts-a');
    row.append(textButton(waits?'Answer':'Show details',()=>{hidePeek();sheet={kind:'task',item:p};renderSheet();},waits?'go-a':''));
    card.append(row,jotList(p));
    card.hidden=false;sky.pauseAnimations?.();placePeek();
  }
  function renderSheet(){
    if(!sheet)return;
    hidePeek();
    pane.classList.remove('wide-a');
    const {kind,item}=sheet,body=document.createDocumentFragment();
    if(kind==='you'){
      const list=inboxFor(()=>true),need=list.filter(e=>!e.fyi).length;
      body.append(head('<svg viewBox="0 0 24 24"><circle cx="12" cy="8" r="4"/><path d="M4 21c1-5 4-7 8-7s7 2 8 7"/></svg>',
        need?need+' waiting on you':'Nothing waiting on you',list.length>need?(list.length-need)+' to read, no answer needed':'','#ffc575'));
      for(const e of list)body.append(message(e));
    }else if(kind==='station'){
      const s=item;
      body.append(head('<svg viewBox="0 0 24 24">'+(agentGlyphs[s.kind]||agentGlyphs.desktop)+'</svg>',s.name,
        s.agents.length+' agent'+(s.agents.length===1?'':'s'),s.color));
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
      const msgs=inboxFor(e=>ids.has(e.id)||p.asks.some(a=>a.id?a.id===e.id:a.key===e.key&&a.task===e.task));
      for(const e of msgs){body.append(message(e));ids.delete(e.id);}
      for(const th of p.threads)if(ids.has(th.id)){const box=el('article','msg-a');box.append(taskBody(th));body.append(box);}
      body.append(jotList(p));
    }
    pane.replaceChildren(body);pane.hidden=false;
    info();
  }
  function refreshSheet(){
    if(!sheet||pane.contains(document.activeElement)&&document.activeElement.tagName==='TEXTAREA')return;
    if([...pane.querySelectorAll('textarea')].some(t=>t.value.trim())||pane.querySelector('[aria-expanded=true],.connect-a'))return;
    sheet=follow(sheet);
    renderSheet();
  }
  // The same computer, agent or task in the latest model.
  function follow(h){
    const id=h=>h.kind==='you'?'':h.item.key;
    return hits.find(x=>x.kind===h.kind&&id(x)===id(h))||h.kind==='task'&&hits.find(x=>x.kind==='task'&&x.item.family===h.item.family)||h;
  }
  function pick(target){
    const g=target.closest('[data-k]');
    if(!g){closeSheet();return;}
    const h=hits[+g.dataset.k];
    if(!h)return;
    sheet=h;over=null;renderSheet();
    if(pref.history&&h.kind==='agent')filter(h.item.key);
  }
  sky.onclick=ev=>pick(ev.target);
  sky.onkeydown=ev=>{if(ev.key==='Enter'||ev.key===' '){ev.preventDefault();pick(ev.target);}};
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

  function drawSky(){
    const width=Math.round(sky.clientWidth||root.clientWidth||800);
    const out=agentSky(model,now,{width,kinds,order,esc,was,still:matchMedia('(prefers-reduced-motion:reduce)').matches});
    hits=out.hits;
    if(out.sig===skySig)return;
    skySig=out.sig;was=out.places;
    sky.setAttribute('viewBox','0 0 '+out.W+' '+out.H);
    sky.style.height=out.H+'px';
    sky.innerHTML=out.svg;
    for(const m of sky.querySelectorAll('.move-a'))m.beginElement?.();
  }
  const watch=new ResizeObserver(()=>{if(model&&Math.round(sky.clientWidth)!==JSON.parse(skySig||'[0]')[0])drawSky();});
  watch.observe(sky);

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
    model=agentModel(all,now,pref.minutes,pending,hosts,answers,threadJots,todos,known);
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
          known=agentKnownTags((await get('/tags').catch(()=>({tags:[]}))).tags);
          const entries=typeof aclNow==='undefined'?[]:aclNow.entries;
          hosts=agentHosts(inventory?.text||'',origin,data.host,entries);
          kinds=agentKinds(inventory?.text||'');
          const names=[...new Set(hosts.values())];
          if(names.length>=3)pref.sampleDevices=[hosts.get('Loom host'),...names.filter(n=>n!==hosts.get('Loom host'))].slice(0,3);
        }
        const update=reset||++tries%5===0||data.events.some(e=>e.seq)||triage!==data.triage_start;
        if(update){
          // Tasks also need jots an agent holds or a reply waits on, and todos agents filed for others.
          const [tr,replied,held,working,filed,...sets]=await Promise.all([get('/triage/runs?limit=100'),get('/jots?brief=1&tag=agent:answer&limit=1024'),
            get('/jots?brief=1&limit=200&tag=replied'),get('/jots?brief=1&limit=200&tag=agent%3Aworking'),
            get('/jots?brief=1&limit=200&tag=for%3Aagent&not_tag=status%3Adone'),...['notify','tbd','status:needs-input']
            .map(tag=>get('/jots?limit=200&tag='+encodeURIComponent(tag)))]);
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
      if(!first&&arrivals.length)chime(arrivals.some(e=>['notify','ask','question'].includes(e.kind)));
      past.title=historyEnabled?'History':'History (Loom history is off)';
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
    root.querySelectorAll('.age-a').forEach(a=>{
      a.textContent=a.dataset.timer==='true'?agentDuration(t-a.dataset.time):agentAge(t,+a.dataset.time);
    });
  },1000);
  document.addEventListener('visibilitychange',poll);
  stopAgents=()=>{
    disposed=true;clearInterval(timer);clearInterval(clock);abort.abort();watch.disconnect();
    document.removeEventListener('visibilitychange',poll);
    if(ctx)ctx.close();
  };
  pref.sound=false;
  controls();paint();poll();
}
)AGENTS"
