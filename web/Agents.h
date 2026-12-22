// Embedded in the dashboard script, alongside the other view functions.
R"AGENTS(
let stopAgents=null;
const agentPrefs={minutes:60};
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
// As exact as is worth reading: seconds for five minutes, minutes for five hours, hours for a day.
function agentDuration(ms){
  if(ms<1000)return Math.max(0,Math.round(ms))+'ms';
  const s=Math.floor(ms/1000),m=Math.floor(s/60),h=Math.floor(m/60),and=(n,unit)=>n?' '+n+unit:'';
  return h>=24?Math.floor(h/24)+'d':h>=5?h+'h':h?h+'h'+and(m%60,'m'):m>=5?m+'m':m?m+'m'+and(s%60,'s'):s+'s';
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
  moon:'<path d="M20 14.500A8.5 8.5 0 119.5 4a7 7 0 0010.5 10.500z"/>',
  // For what belongs to no project: something asked of you, and anything else.
  ask:'<path d="M7.6 8.8a4.4 4.4 0 118.7 1.1c-.6 2.2-4.3 2.6-4.3 5.4M12 19.4h.01"/>',
  note:'<path d="M5 3.500h14v11l-6 6H5zM19 14.500h-6v6M8.5 8h7M8.500 12h4"/>'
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
  if(!tag)return {color:'#c9b8ff',icon:'ask'};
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
// A LIST ROW says one thing. What a title says again (its project), and what only explains it, stays in the
// tooltip. A date or a time in it becomes a tag beside it.
const agentDates=/\s*\b(?:(?:by|on|until|due|before|after|around|about|since|from|for|at)\s+)?(?:(?:mon|tues|wednes|thurs|fri|satur|sun)day,?\s+)?((?:jan|feb|mar|apr|may|jun|jul|aug|sep|oct|nov|dec)[a-z]*\.?\s+\d{1,2}(?:st|nd|rd|th)?\b(?:,?\s+20\d\d)?|20\d\d-\d\d-\d\d|\d{1,2}(?::\d\d)?\s?[ap]m\b)/gi;
const agentDay=(t,now)=>new Date(t).toLocaleDateString('en-US',{month:'short',day:'numeric',...(new Date(t).getFullYear()===new Date(now).getFullYear()?{}:{year:'numeric'})});
function agentBrief(text,project='',now=Date.now()){
  const full=(text||'').replace(/\s+/g,' ').trim(),chips=[];
  let s=full;
  if(project){
    const m=s.toLowerCase().startsWith(project.toLowerCase())&&s.slice(project.length).match(/^(?:\s*[:–—-]\s*|\s+)(?=\S{2})/);
    if(m)s=s.slice(project.length+m[0].length);
  }
  s=s.replace(/\s*\([^()]*\)?\s*$/,'')||s;
  const cut=s.slice(12).search(/; |\. | [–—-] /);
  if(cut>=0)s=s.slice(0,12+cut);
  s=s.replace(agentDates,(m,d)=>{
    const iso=/^20\d\d-/.test(d)?agentDay(d+'T12:00',now):d.replace(/^[a-z]+/i,w=>w.slice(0,1).toUpperCase()+w.slice(1,3).toLowerCase()).replace(/(\d)(st|nd|rd|th)/i,'$1');
    if(!chips.includes(iso))chips.push(iso);
    return '';
  }).replace(/\s+([,.?:;])/g,'$1').replace(/^[\s,:;.–—-]+|[\s,:;.–—-]+$/g,'').trim()||full;
  if(s.length>72)s=s.slice(0,72).replace(/\s+\S*$/,'')+'…';
  // A name like photoTool keeps its own capitals.
  return {title:/^[a-z]+(?![A-Za-z])/.test(s)?s.slice(0,1).toUpperCase()+s.slice(1):s,full,chips};
}
// When a jot is due, from its tag: {text,late}, or null.
function agentDue(tags,now){
  const m=(tags||[]).map(t=>t.match(/^due:(\d{4}-\d\d-\d\d)(?:t(\d\d:\d\d))?/i)).find(Boolean),t=m&&new Date(m[1]+'T'+(m[2]||'23:59')).getTime();
  if(!m||isNaN(t))return null;
  const left=t-now,date=agentDay(t,now);
  return left<0?{text:'Overdue '+agentDuration(-left),late:true}:date===agentDay(now,now)?{text:m[2]?'Due in '+agentDuration(left):'Due today',late:true}:
    {text:left<14*86400000?'Due in '+agentDuration(left):'Due '+date,late:left<2*86400000};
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

// Writing to many jots at once is tidying up, not work on each of their projects: six jots, or four
// projects, by one agent within two minutes. A task that reports for itself is never tidying up.
function agentSweeps(list){
  const sweeps=new Set(),recent=new Map();
  for(const [e,tag] of list){
    if(!['write','done'].includes(e.kind)||e.task||!e.id)continue;
    const near=(recent.get(e.key)||[]).filter(([w])=>e.t-w.t<120000);
    near.push([e,tag]);
    recent.set(e.key,near);
    if(new Set(near.map(([w])=>w.id)).size>5||new Set(near.map(([,t])=>t).filter(Boolean)).size>3)
      for(const [w] of near)sweeps.add(w);
  }
  return sweeps;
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
  // Work is worked out at the end, when it is known which writes were tidying up.
  const seenWork=[],track=e=>seenWork.push([e,e.kind==='read'?'':tagOf(e)]);
  const follow=(e,tag,sweeps)=>{
    const k=e.kind,on=focus.get(e.key);
    // A read names no project. It continues what the same agent last wrote about.
    if(k==='read'){if(on&&!on.over&&e.t-on.t<600000)on.t=e.t;return;}
    if(!tag||sweeps.has(e)||now-e.t>3*86400000||k==='done'&&!on||['You','Dispatcher'].includes(e.agent)||/^loom-/.test(e.agent)||['seen','question','answered'].includes(k))return;
    // Where it was worked on, in order: the route the map draws.
    if(!visits.has(tag))visits.set(tag,[]);
    if(visits.get(tag).at(-1)?.who!==e.device)visits.get(tag).push({who:e.device,t:e.t});
    if(now-e.t>86400000)return;
    const key=runKey(e.device.toLowerCase(),tag);
    if(!work.has(key))work.set(key,{tag,device:e.device,t:0});
    const w=work.get(key);
    // An agent works on one project at a time, so the one it leaves has stopped. Two cases are different:
    // a task that reports for itself, and an agent back within minutes, which is two sessions side by side.
    if(on&&on!==w&&!on.task&&!e.task&&e.t-w.t>300000)on.over=true;
    Object.assign(w,{agent:e.agent,t:e.t,id:e.id||w.id,summary:e.summary||w.summary||'',task:e.task||'',
      over:['done','notify','ask','finish','fail','handoff'].includes(k)});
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
  const sweeps=agentSweeps(seenWork);
  for(const [e,tag] of seenWork)follow(e,tag,sweeps);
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
  for(const p of board){
    p.look=p.tag?look(p.family):{...agentLook(p.family,known),icon:p.stage==='yours'||agentStuck(p)?'ask':'note'};
    p.name=p.tag?p.look.name:agentBrief(p.title,'',now).title||'Untitled task';
  }
  // Your decisions by project, the ones that matter most first, and last what belongs to none.
  const piles=[...new Set(decisions.map(d=>d.tag))].sort((a,b)=>!a-!b).map(tag=>{
    const l=tag?look(tag):{...agentLook(''),name:'Other'},mine=decisions.filter(d=>d.tag===tag);
    return {key:'pile '+tag,tag,family:tag,name:l.name,look:l,list:mine,place:'You',stage:'done',from:'',to:'',threads:[],asks:[],work:null,t:mine[0].t,title:''};
  });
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
  return {list,nodes,devices:[...devices.values()],rows:rows.reverse(),bands,inbox,decisions,piles,since,threads,tasks:board,look,focus,visits,fleet:[...fleet.values()]};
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
    // A todo someone has since edited is being worked on: passed on, not stuck. A day after the last edit it is
    // an open to-do like any other, and nothing is on its way.
    const worked=!!child&&(child.updated||child.id)-child.id>60e6,settled=stage==='done'&&worked&&now-child.updated/1000>86400000;
    if(child&&!settled&&!tags.includes('status:done')&&['yours','done'].includes(stage)){
      stage='passed';holder='todo';hop('Todo',child.id/1000);t=Math.max(t,(worked?child.updated:child.id)/1000);
    }
    if(!stage)continue;
    const age=now-t;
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

const agentIcons={
  bell:'<path d="M5 10a7 7 0 0114 0v4l2 4H3l2-4zM10 21h4"/>',
  feed:'<path d="M2 12h5l3-8 4 16 3-8h5"/>',
  time:'<path d="M3 4h18M3 9h7m4 0h4M6 14h10m-4 5h9"/>',
  pause:'<path d="M8 5v14M16 5v14" stroke-width="3"/>',play:'<path d="M6 4l13 8-13 8z"/>',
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
  satellite:'<rect x="7" y="3" width="10" height="18" rx="3"/><path d="M9.500 10.500a3.6 3.6 0 015 0M12 13.500h.01M10.500 17.500h3"/>',
  internet:agentTaskIcons.globe,
  gadget:'<rect x="4" y="7" width="16" height="10" rx="2"/><path d="M8 17v3M16 17v3M8 12h.01M12 12h4"/>',
  node:'<path d="M12 2.5l8.2 4.75v9.5L12 21.5l-8.2-4.75v-9.5z"/><circle cx="12" cy="12" r="3"/>'
};
const agentKindNames={desktop:'Desktop computer',laptop:'Laptop',server:'Server',nas:'Network storage',phone:'Phone',
  router:'Network equipment',satellite:'Mesh satellite',internet:'The internet',gadget:'Small device',node:'Device Loom has no name for'};
function agentKind(name,role=''){
  const first=role.split(/\.\s/)[0],test=s=>
    /phone|mobile|android/.test(s)?'phone':/laptop|notebook|macbook|surface/.test(s)?'laptop':
    /\bnas\b|synology|qnap/.test(s)?'nas':/satellite|extender|access point|mesh node/.test(s)?'satellite':/router|switch|gateway|firewall/.test(s)?'router':
    /desktop|workstation|tower/.test(s)?'desktop':/server|linux|ubuntu|debian|apache|nginx|loom host/.test(s)?'server':'';
  return /\bkvm\b/i.test(name)?'gadget':test((first+' '+name).toLowerCase())||test(role.toLowerCase())||(/^[\d.:a-f]+$/i.test(name)?'node':'desktop');
}
const agentInventory=text=>text.split('\n').map(row=>row.match(/^\|\s*\**([\w.-]+(?: [\w.-]+)*)\**\s*\|[^|]*\|([^|]*)\|/)).filter(Boolean).map(m=>[m[1],m[2].trim()]);
const agentKinds=inventory=>new Map(agentInventory(inventory).map(([name,role])=>[name.toLowerCase(),agentKind(name,role)]));
// What the inventory says of a computer that shows in its drawing: its system, its maker and its model.
const agentMakers=['be quiet!','Synology','QNAP','Lenovo','Dell','ASUS','Framework','TP-Link','Ubiquiti','Raspberry Pi'];
function agentMakes(inventory){
  return new Map(agentInventory(inventory).map(([name,role])=>{
    const s=name+' '+role;
    return [name.toLowerCase(),{os:/linux|ubuntu|debian|fedora|proxmox/i.test(s)?'linux':/\bwindows\b|\bwin ?\d/i.test(s)?'windows':'',
      maker:agentMakers.find(m=>s.toLowerCase().includes(m.toLowerCase()))||'',model:(s.match(/\bDS\d{3,4}\+?/)||[''])[0]}];
  }));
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
// A project's state in a word or two, for a tag. rank says how soon you want to know.
function agentTag(p){
  const stuck=!!agentStuck(p),[rank,text]=stuck?[0,'Stuck']:({yours:[0,'Needs you'],running:[1,'Working'],queued:[2,'Queued'],handoff:[2,'Handed over'],passed:[2,'Passed on']})[p.stage]||[3,'Quiet'];
  return {rank,text,color:stuck?agentStageColors.stalled:agentStageColors[p.stage]};
}
// Anything on the map in plain words: its name, how it is doing, and what it needs from the user, if that
// is anything at all.
function agentDescribe(h,now,inbox=[],decisions=[]){
  const {kind,item}=h,count=(n,one,many)=>n+' '+(n===1?one:many),join=(...parts)=>parts.filter(Boolean).join(' · ');
  if(kind==='devices')return {name:'Devices',state:'',act:''};
  if(kind==='station'&&item.link&&!item.agents.some(g=>g.live))return {name:item.name,state:item.link.say,act:''};
  if(kind==='you'||kind==='station'&&item.phone){
    const need=kind==='you'?inbox.filter(e=>!e.fyi).length:item.waiting,fyi=kind==='you'?inbox.length-need:0,later=kind==='you'?decisions.length:0;
    return {name:kind==='you'?'You':'Your phone',act:need?count(need,'thing waits','things wait')+' for your answer':'',need:!!need,
      state:join(fyi&&count(fyi,'message','messages')+' to read',later&&count(later,'decision','decisions')+' when you have time')||(need?'':'Nothing waiting')};
  }
  if(kind==='pile'){
    const soon=item.list.map(d=>agentDue(d.jot.tags,now)).find(d=>d?.late);
    return {name:item.look.name,act:'',state:join(count(item.list.length,'decision','decisions')+' when you have time',soon?.text)};
  }
  if(kind==='station'){
    const bad=item.problems||[],who=test=>[...new Set(item.agents.filter(test).map(g=>agentName(g.agent)))],live=who(g=>g.live),waits=who(g=>g.waits.length);
    return {name:item.name,state:live.length?live.join(', ')+' at work':item.t?'Last activity '+agentAge(now,item.t):agentKindNames[item.kind]||'',
      act:waits.length?waits.join(', ')+(waits.length>1?' wait':' waits')+' for your answer':bad.length?count(bad.length,'problem','problems')+': '+bad[0]:'',need:!!waits.length};
  }
  if(kind==='agent'){
    const doing=item.doing?.summary||agentVerbs[item.doing?.kind]||'',n=item.waits.length;
    return {name:agentName(item.agent)+' on '+item.device,need:!!n,act:n?'Waits for your answer: '+agentTitle(item.waits[0])+(n>1?' and '+(n-1)+' more':''):'',
      state:n?'':join(agentState(item,now)[1],doing)};
  }
  const {stage,place,from,to,work,threads}=item,stuck=agentStuck(item),waits=stage==='yours',age=agentAge(now,item.t),there=place==='You'?'':place;
  const said=waits&&threads.find(th=>th.stage==='yours')?.said||item.title,title=said!==item.name?said:'';
  const state=stage==='running'?agentName(work?.agent||'An agent')+(there&&' on '+there):stage==='done'?there?'Last worked on '+there:'Done':
    stage==='queued'?'Waiting for an agent'+(to?' on '+to:''):stage==='handoff'?'Handed to '+(there||'you'):stage==='passed'?'Passed to another agent':
    waits?(from?'Asked from '+from:'Asked'):agentStages[stage];
  return {name:item.name,state:join(state,title,age),act:stuck?'Needs you: '+stuck:waits?'Needs your answer':'',need:!!stuck||waits};
}
// The map key. Every computer, mark and stage drawn on the map has an entry here. Only the symbol shows
// until it is pointed at, so each text has to make sense alone.
const agentLegendStages=[[['running'],'A firefly round a project: an agent is working on it'],[['queued'],'On its way to an agent, waiting for it to start'],
  [['handoff','passed'],'Passed to another agent'],[['yours'],'Beside your phone, or you: the project waits for your answer'],
  [['saved','stalled','failed'],'A stuck project: it needs you'],[['done'],'Parked: a quiet project, where it was last worked on']];
const agentShapeKey={
  desktop:['<path d="M4 5l9-2.5 7 3v14l-7 3L4 20zM13 2.5v20M4 5l9 1.5 7-1"/><circle cx="8.5" cy="11" r="2.2" stroke="#ff9a3d"/>','A tower: a desktop computer. Its fans turn while an agent works there'],
  server:['<path d="M2 11l4-4h16v6l-3 4H2zM2 11h17v6M19 11l3-4"/><path d="M5 14h6" stroke="#ff9a3d"/><circle cx="15.5" cy="14" r=".7" stroke="#58f2c8"/>','A flat blade: a server, with the mark of its system'],
  nas:['<path d="M3 6h18v13H3zM7 6v13M11 6v13M15 6v13"/><circle cx="18" cy="10" r=".8" stroke="#58f2c8"/>','A box with four doors: network storage'],
  laptop:['<path d="M6 4h13v10H6zM6 14l-4 5h16l1-5"/>','A laptop'],
  phone:['<path d="M9.500 6h11q1.500 0 .8 1.400l-4.600 9.200q-.7 1.400-2.200 1.400h-11q-1.500 0-.8-1.400L7.300 7.400Q8 6 9.500 6z" stroke="#ff7fb4"/><path d="M8.500 18l-.2 1.500" stroke="#ffcf85"/>','Your phone. Messages for you arrive here'],
  router:['<path d="M3 14h18v6H3zM6 14V5M10 14V5M14 14V5M18 14V5"/>','A box with antennas: network equipment'],
  satellite:['<rect x="7" y="2.500" width="10" height="19" rx="3"/><path d="M9.300 10.500a3.800 3.800 0 015.400 0" stroke="#6adfff"/><circle cx="12" cy="13.500" r=".6" stroke="#58f2c8"/>','A mesh satellite. It carries the Wi-Fi further'],
  internet:[agentTaskIcons.globe,'A globe: the internet, with the speed that was measured last'],
  gadget:['<path d="M4 9h16v8H4z"/><circle cx="8" cy="13" r=".8" stroke="#58f2c8"/>','A small box: a small device, or one Loom has no name for']
};
// Two gears that mesh, for work going on. Each tooth of one meets a gap of the other.
const agentGears=(()=>{
  const at=(r,a)=>[(r*Math.cos(a)).toFixed(2),(r*Math.sin(a)).toFixed(2)].join(' ');
  const gear=(teeth,r,from)=>'M'+Array.from({length:teeth},(_,i)=>[[-.3,-.9],[-.17,.95],[.17,.95],[.3,-.9]].map(([o,h])=>at(r+h,from+(i+o)*Math.PI*2/teeth))).flat().join('L')+
    'Z'+'M'+at(r*.36,0)+'A'+r*.36+' '+r*.36+' 0 1 0 '+at(r*.36,Math.PI)+'A'+r*.36+' '+r*.36+' 0 1 0 '+at(r*.36,0)+'Z';
  const way=-.73,big=gear(9,6.5,way),small=gear(6,4.33,way+Math.PI+Math.PI/6);
  return label=>'<svg class="gears-a" viewBox="0 0 24 24" fill="currentColor" fill-rule="evenodd" role="img" aria-label="'+label+'"><g transform="translate(8.1 15.2)"><path class="big-a" d="'+big+
    '"/></g><g transform="translate(16.17 7.98)"><path class="small-a" d="'+small+'"/></g></svg>';
})();
function agentLegend(){
  const svg=body=>'<svg viewBox="0 0 24 24" fill="none" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">'+body+'</svg>';
  const ring=(color,extra='')=>svg('<circle cx="12" cy="12" r="5" fill="'+color+'" fill-opacity=".4"/><circle cx="12" cy="12" r="10" stroke="'+color+'" '+extra+'/>');
  const marker=(color,name)=>svg('<circle cx="12" cy="12" r="10.5" fill="#080c28" stroke="'+color+'"/><g stroke="'+color+'" transform="translate(5.5 5.5) scale(.54)">'+agentTaskIcons[name]+'</g>');
  const marks=Object.entries(agentMarks).map(([k,path])=>[svg('<g stroke="'+agentQuiet+'">'+path+'</g>'),agentRoles[k]]);
  const letter=(ch,text)=>['<span class="key-letter-a">'+ch+'</span>',text];
  const flags={yours:'?',saved:'!'};
  return [
    ['Computers',[['<span class="key-letter-a key-you-a">2</span>','You, with the number of things waiting on you'],
      ...Object.values(agentShapeKey).map(([body,text])=>[svg('<g stroke="#8fc8ff" stroke-width="1.5">'+body+'</g>'),text]),
      [ring('#ffc575'),'Amber ring: an agent here is waiting on you']]],
    ['Markers: projects',[[marker('#3fd0ff','camera'),'A project. Each one keeps its own color and icon'],
      ['<span style="color:#8ff0ff">'+agentGears('')+'</span>','Gears in the list: an agent is working on the project'],
      ...agentLegendStages.map(([stages,text])=>{
        const c=agentStageColors[stages[0]],flag=flags[stages[0]];
        return [svg('<circle cx="12" cy="12" r="5.5" fill="#8fa9f0"'+(stages[0]==='done'?' fill-opacity=".35"':'')+'/>'+(stages[0]==='running'?'<path d="M4.5 17.5A10 7 -35 0 1 18.5 5" stroke="#dcff7a" stroke-width="1.5" stroke-opacity=".6"/><circle cx="19" cy="5.5" r="2" fill="#fbffe6" stroke="#dcff7a"/>':
            '<circle cx="12" cy="12" r="10" stroke="'+c+'"/>')+
          (flag?'<text x="12" y="16" text-anchor="middle" font-size="12" font-weight="700" fill="#0a0e2c">'+flag+'</text>':'')),text];
      })]],
    ['Routes',[[svg('<path d="M2 19Q9 5 22 6" stroke="#3fd0ff" stroke-width="1.6"/><path d="M2 19Q9 5 22 6" stroke="#fff" stroke-width="2.6" stroke-dasharray=".1 5.6"/>'),'Bright line: the route a project is on now. Its dots move the way it goes'],
      [svg('<path d="M2 19Q9 5 22 6" stroke="#3fd0ff" stroke-width="1.6" stroke-dasharray="3 3.5" stroke-opacity=".75"/>'),'Dashed line: where a project has been in the last three days']]],
    ['Decisions and network',[[svg('<circle cx="11" cy="13" r="8.500" fill="#080c28" stroke="#c9b8ff" stroke-width="1.500"/><circle cx="18.500" cy="5.500" r="4.500" fill="#c9b8ff"/><text x="18.500" y="8.300" text-anchor="middle" font-size="8" font-weight="800" fill="#0a0e2c">2</text>'),'Around you: a project with decisions for you, when you have time, and how many'],
      ...[['A cable. The thicker the line, the faster it is','stroke-width="3"'],['Wi-Fi, or a satellite','stroke-width="1.8" stroke-dasharray="3.500 4"'],['A connection that is not written down anywhere','stroke-width="1.6" stroke-dasharray=".5 4"']].map(([text,how],i)=>
        [svg('<path d="M2.500 18L21.500 6" stroke="'+['#4df0dc','#ff9be6','#aab8dc'][i]+'" '+how+'/>'),'Network: '+text.slice(0,1).toLowerCase()+text.slice(1)])]],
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
  return how==='sent'?'Sent. An agent should start within a minute.':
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
function agentReplyForm(e,{request,field='',button='go-a',ready=()=>true,onSent,onFail}){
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
    const p=agentReplyPlan(e,agentJotKey());
    plan.replaceChildren(el('span','',p.text));plan.classList.toggle('warn-a',!!p.connect);
    if(e.kind==='note'){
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
    if(!saveOnly&&agentStarts(e)&&!agentJotKey()){connect(true);return;}
    send.disabled=true;input.readOnly=true;
    try{
      const how=saveOnly?(await saveAgentReply(e,text,request),'saved'):await sendAgentReply(e,text,request);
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
    if(x.link?.mbps>0)h.facts.push({name:'Network',value:agentSpeed(x.link.mbps)+(x.link.wired===false?', Wi-Fi':', cable')});
    if(x.uptime_s)h.facts.push({name:'Running for',value:agentDuration(x.uptime_s*1000)});
    for(const v of list(x.volumes))volume(h,v);
    for(const d of list(x.smart))if(d.passed===false||d.media_errors>0)h.problems.push('Drive '+(d.model||d.dev)+(d.passed===false?' is failing':' has '+d.media_errors+' media errors'));
    for(const u of list(x.units))if(u.active!=='active')h.problems.push(u.name+' is '+u.active);
  }
  const web=agentInternet(feed);
  if(web)out.set(agentNetKey,{problems:[],links:[],up:0,facts:[{name:'Download',value:agentSpeed(web.down)},web.up&&{name:'Upload',value:agentSpeed(web.up)},
    web.ping&&{name:'Response',value:web.ping+' ms'},{name:'Measured',value:agentAge(now,web.at)}].filter(Boolean)});
  for(const b of list(feed.backups)){
    const h=of(b.host);
    if(!b.ok)h.problems.push(b.name+' failed'+(b.detail?' ('+b.detail+')':''));
    else if(b.last&&b.every_h&&secs-b.last>b.every_h*5400)h.problems.push(b.name+' is overdue');
  }
  return out;
}
// THE NETWORK: how each computer is connected. The speed of a cable comes from the status feed, which
// reads it from the computer itself, or else from the inventory. The one to the internet is measured.
const agentSpeed=mbps=>mbps>=1000?+(mbps/1000).toFixed(1)+' Gb/s':Math.round(mbps)+' Mb/s';
function agentInternet(feed){
  const x=feed?.network?.internet,n=k=>typeof x?.[k]==='number'&&x[k]>0?x[k]:0;
  return n('down')&&n('at')?{down:n('down'),up:n('up'),ping:Math.round(n('ping')),at:n('at')*1000}:null;
}
function agentNetwork(feed,inventory,now){
  const roles=new Map(agentInventory(inventory).map(([name,role])=>[name.toLowerCase(),role])),web=agentInternet(feed);
  const wifi='#ff9be6',cable='#4df0dc',plain='#aab8dc';
  const speeds=web&&[agentSpeed(web.down)+' down',web.up&&agentSpeed(web.up)+' up',web.ping&&web.ping+' ms'].filter(Boolean);
  return {of(b){
    if(b.kind==='internet')return {wired:true,mbps:web?.down||0,color:'#8ff0ff',
      lines:web?[...speeds,...(now-web.at>172800000?['measured '+agentAge(now,web.at)]:[])]:['not measured yet'],
      say:web?speeds.join(', ')+' · measured '+agentAge(now,web.at)+', once a day':'The speed is not measured yet'};
    const role=roles.get(b.key)||'',fed=Object.entries(feed?.hosts||{}).find(([n])=>n.toLowerCase()===b.key)?.[1]?.link;
    const m=role.match(/(?:(\d+)\s*x\s*)?(\d+(?:\.\d+)?)\s*(gbe|gb\/s|gbps|mb\/s|mbps)/i),told=m?m[2]*(/^g/i.test(m[3])?1000:1):0,twice=m?.[1]>1?m[1]+' x ':'';
    if(/wi-?fi|wireless/i.test(role.split(/\.\s/)[0])||fed?.wired===false||!m&&!fed&&['phone','laptop'].includes(b.kind))return {wired:false,mbps:0,color:wifi,lines:['Wi-Fi'],say:'On Wi-Fi'};
    const mbps=fed?.mbps>0?+fed.mbps:told;
    if(mbps)return {wired:true,mbps,color:cable,lines:[(twice&&mbps===told?twice:'')+agentSpeed(mbps)],say:'On a cable, '+(twice&&mbps===told?twice:'')+agentSpeed(mbps)};
    if(b.kind==='satellite')return {wired:false,mbps:0,color:wifi,lines:['mesh'],say:'Mesh satellite. The router does not tell how fast its link is'};
    return {wired:null,mbps:0,color:plain,lines:[],say:'How it is connected is not written down'};
  }};
}
// Where that feed is, named in the inventory jot: a page that passes it on with postMessage.
const agentFeedUrl=inventory=>inventory.match(/^\W*status feed:?\W*(https?:\/\/[^\s)>*]+)/im)?.[1]||'';

// The projects as a list: one row each, whatever number of markers it has, and a few tags for its state.
// Those with nothing but decisions for you come last, as long-term ones.
function agentFleet(tasks,piles=[]){
  const rows=new Map();
  for(const p of tasks){
    const s=p.stage,{rank,text,color}=agentTag(p);
    let r=rows.get(p.family);
    if(!r)rows.set(p.family,r={family:p.family,name:p.name,look:p.look,rank,item:p,lines:[],busy:false});
    if(rank<r.rank)Object.assign(r,{rank,item:p});
    // Gears say that it is worked on, and a quiet one needs no word for it.
    if(s==='running')r.busy=true;
    if(rank!==1&&rank!==3&&!r.lines.some(l=>l.text===text))r.lines.push({rank,text,color});
  }
  for(const g of piles){
    const n=g.list.length,line={rank:4,text:n+(n===1?' decision':' decisions'),color:'#c9b8ff'};
    if(rows.has(g.tag))rows.get(g.tag).lines.push(line);
    else rows.set(g.tag,{family:g.tag,name:g.look.name,look:g.look,rank:4,item:null,pile:g,lines:[line],busy:false});
  }
  for(const r of rows.values())r.lines.sort((a,b)=>a.rank-b.rank);
  return [...rows.values()].sort((a,b)=>a.rank-b.rank||(b.item?.t||0)-(a.item?.t||0));
}
// The name, drawn in thin lines that stop just short of touching, like a synapse. A spark sits in the A.
const agentWordmark=(()=>{
  const S='M16 3H6a4.5 4.5 0 0 0 0 9h.6M10.4 12H11a4.5 4.5 0 0 1 0 9H.5',letters=[[0,S],[29,'M0 3l8 9.5L16 3M8 16.4V21'],[59,'M0 21V3l15 18V3'],
    [87,'M0 21L9.5 3 19 21'],[119,'M0 21V3h9.5a5 5 0 0 1 0 10H4.4'],[146,S],[176,'M0 3h13.5M0 12h9.5M0 21h13.5']];
  return '<svg class="word-a" viewBox="-3 -2 196 28" role="img" aria-label="Synapse"><defs><linearGradient id="word-a" gradientUnits="userSpaceOnUse" x1="0" y1="0" x2="190" y2="0">'+
    '<stop class="w1-a" offset="0"/><stop class="w2-a" offset=".5"/><stop class="w3-a" offset="1"/></linearGradient></defs>'+
    '<path fill="none" stroke="url(#word-a)" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" d="'+
    letters.map(([x,d])=>d.replace(/M([\d.]+)/g,(m,n)=>'M'+(+n+x))
      .replace(/L([\d.]+) ([\d.]+)(?: ([\d.]+) ([\d.]+))?/g,(m,p,q,r,s)=>'L'+(+p+x)+' '+q+(r?' '+(+r+x)+' '+s:''))
      .replace(/H([\d.]+)/g,(m,n)=>'H'+(+n+x))).join('')+'"/>'+
    '<path class="spark-a" d="M96.5 10.2q.5 5.1 5.4 5.8-4.9.7-5.4 5.8-.5-5.1-5.4-5.8 4.9-.7 5.4-5.8z"/></svg>';
})();
function viewAgents(target,inboxOnly=false){
  const root=el('section','ag'),find=s=>root.querySelector(s);
  const pref=inboxOnly?{...agentPrefs,history:false}:agentPrefs;
  const icon=agentIcon,esc=escHtml,base=Date.now();
  target.append(root);
  if(inboxOnly)root.classList.add('inbox-only-a');
  root.innerHTML=`
    <div class="bar-a row-a">
      ${agentWordmark}
      <button class="ask-a"></button>
      <button class="gear-a"></button>
      <button class="net-a" title="How everything is connected, and how fast">Network</button>
      <span class="mode-a" role="status">Connecting</span><span class="grow-a"></span>
      <button class="icon-a pause-a"></button><button class="icon-a past-a" title="History" aria-label="History">${icon('time')}</button>
      <button class="icon-a key-a" title="What the symbols mean. Drag to turn the map, scroll to zoom in or out, click anything to open it." aria-label="Map key">${icon('help')}</button>
    </div>
    <div class="error-a" role="alert" hidden></div>
    <div class="view-a">
    <div class="legend-a" role="group" aria-label="Map key" hidden>${agentLegend().map(([title,rows])=>`<div role="group" aria-label="${title}">${rows.map(([mark,text])=>
      `<span class="key-item-a" tabindex="0" role="img" aria-label="${text}">${mark}</span>`).join('')}</div>`).join('')}</div>
    <div class="stage-a">
      <div class="space-a" role="group" aria-label="Computers, agents and projects"><canvas class="sky-a"></canvas><div class="hits-a"></div></div>
      <button class="icon-a reset-a" title="Reset the view" aria-label="Reset the view" hidden>${icon('reset')}</button>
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
  let epoch=0,after=0,serial=0,raw=[],pending=[],runs=[],triage=0,historyEnabled=true,tries=0;
  let hosts=new Map(),kinds=new Map(),makes=new Map(),answers=[],threadJots=[],todos=[],hits=[],names=[],sheet=null,over=null,known=new Map(),was=null,peek=null,fleetSig='';
  let owed=[],feed=null,feedUrl='',health=new Map(),drawn={};
  try{drawn=JSON.parse(localStorage.getItem('loom-map-devices')||'{}')||{};}catch{}
  let network=false,inventory='';
  try{network=!inboxOnly&&localStorage.getItem('loom-map-network')==='1';}catch{}
  let keyOpen=!inboxOnly;
  try{keyOpen=(localStorage.getItem('loom-map-key')??(inboxOnly?'0':'1'))==='1';}catch{}
  const order=new Map(),resolved=new Set();
  const abort=new AbortController(),pause=find('.pause-a'),past=find('.past-a');
  const mode=find('.mode-a'),error=find('.error-a'),sky=find('.sky-a'),pane=find('.sheet-a'),card=find('.peek-a');
  function note(text){
    const n=find('.note-a');n.textContent=text;n.classList.add('show-a');
    clearTimeout(note.timer);note.timer=setTimeout(()=>n.classList.remove('show-a'),6000);
  }
  function controls(){
    mode.textContent=paused?'Paused':error.hidden?(live?'':'Connecting'):'Offline';mode.title=live?'Live':'';
    mode.classList.toggle('warn-a',paused||!error.hidden);
    const set=(b,name,label,on)=>{b.innerHTML=icon(name);b.title=label;b.setAttribute('aria-label',label);b.setAttribute('aria-pressed',!!on);};
    set(pause,paused?'play':'pause',paused?'Resume':'Pause',paused);
    find('.key-a').setAttribute('aria-pressed',keyOpen);find('.legend-a').hidden=!keyOpen;
    find('.net-a').setAttribute('aria-pressed',network);
    past.setAttribute('aria-pressed',!!pref.history);
    find('.history-a').hidden=!pref.history;
  }
  pause.onclick=()=>{paused=!paused;controls();if(!paused)poll();};
  past.onclick=()=>{pref.history=!pref.history;controls();paint();};
  find('.key-a').onclick=()=>{
    keyOpen=!keyOpen;controls();
    try{localStorage.setItem('loom-map-key',keyOpen?'1':'0');}catch{}
  };
  find('.net-a').onclick=()=>{
    network=!network;controls();closeSheet();lens=null;
    try{localStorage.setItem('loom-map-network',network?'1':'0');}catch{}
    if(model)drawSky();
  };
  // What waits on you, and what is wrong, in the two buttons at the top.
  function info(){
    if(!model)return;
    const need=inboxFor(e=>!e.fyi).length,later=model.decisions.length,ask=find('.ask-a'),bad=[...health.values()].reduce((n,h)=>n+h.problems.length,0);
    ask.textContent=need?need+' waiting on you':later?later+(later===1?' decision':' decisions')+' for you':'Nothing waiting on you';
    ask.classList.toggle('go-a',!!need);
    const gear=find('.gear-a');gear.textContent='Devices'+(bad?' · '+bad+(bad===1?' problem':' problems'):'');gear.classList.toggle('bad-a',!!bad);
  }
  find('.ask-a').onclick=()=>{sheet={kind:'you'};over=null;renderSheet();};
  find('.gear-a').onclick=()=>{if(sheet?.kind==='devices'){closeSheet();return;}sheet={kind:'devices'};over=null;renderSheet();};
  // How fast the map moves: a quarter with the pointer over it, and not at all while the pointer is on
  // something, so that it can be read and clicked without a chase. The keyboard stops it as well.
  let pace=1;
  function look(ev){
    const g=ev.target.closest('.space-a [data-k]'),row=ev.target.closest('.fleet-a [data-family]');
    const next=over=g?hits[+g.dataset.k]:row?{kind:'task',item:fleet.get(row.dataset.family)}:null;
    spot(row?{family:row.dataset.family}:g&&topicOf(next),!!row);
    if(ev.type==='focusin'){
      if(!ev.target.matches(':focus-visible'))return;
      if(g)pace=0;else if(!root.matches(':hover'))pace=1;
    }else if(ev.pointerType!=='mouse')return;
    else pace=g?0:ev.target.closest('.stage-a')?.25:1;
    if(g)showPeek(next,g);
    else if(card.contains(ev.target))clearTimeout(peek?.timer);
    else if(peek){clearTimeout(peek.timer);peek.timer=setTimeout(hidePeek,peek.brief?60:350);}
  }
  root.addEventListener('pointerover',look);root.addEventListener('focusin',look);
  root.addEventListener('focusout',ev=>{if(!root.contains(ev.relatedTarget)&&!root.matches(':hover')){pace=1;hidePeek();}});
  root.addEventListener('pointerleave',ev=>{if(ev.pointerType==='mouse'){over=null;pace=1;hidePeek();spot(null);}});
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
  // A TAG: a state, a date or an age, in its own color.
  const chip=(text,color='')=>{const c=el('span','chip-a',text);if(color)c.style.setProperty('--c',color);return c;};
  const ageChip=t=>{const c=chip(agentDuration(Math.max(1000,now-t)));c.classList.add('age-a');c.dataset.time=t;c.dataset.timer='true';c.title='Changed '+new Date(t).toLocaleString();return c;};
  // A jot in a list: a short title, and its dates as tags. The tooltip has the whole title.
  function jotWords(text,tags,t,project){
    const s=agentBrief(text,project,now),name=el('span','grow-a',s.title),box=el('span','chips-a'),due=agentDue(tags,now);
    name.title=s.full;
    if(due)box.append(chip(due.text,due.late?'#ff8da0':'#ffc575'));
    if(tags?.includes('priority:high'))box.append(chip('High','#ff8da0'));
    box.append(...s.chips.map(c=>chip(c,'#6adfff')));
    if(t)box.append(ageChip(t));
    return [name,box];
  }
  // The project a message or a decision belongs to, or a sign that it belongs to none.
  function tagMark(tag,fallback='ask'){
    const l=tag?model.look(tag):{...agentLook(''),icon:fallback,name:'No project'},m=el('span','badge-a task-badge-a small-a');
    m.innerHTML='<svg viewBox="0 0 24 24">'+agentTaskIcons[l.icon]+'</svg>';m.style.setProperty('--g',l.color);m.title=l.name;
    return m;
  }
  async function openJotById(id){
    try{const j=await api('/jots/'+id);if(!disposed)openJot(j);}
    catch(err){note(err.message);}
  }
  function iconButton(name,label,cls=''){
    const b=el('button','icon-a '+cls);b.innerHTML=icon(name);b.title=label;b.setAttribute('aria-label',label);
    return b;
  }

  // THE SHEET: details on demand, for whatever was tapped. Polls refresh it unless a draft is open.
  function closeSheet(){sheet=null;over=null;pane.hidden=true;pane.classList.remove('wide-a');pane.replaceChildren();aim();}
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
        await closeAgentItem({id:jot.id,jot:await api('/jots/'+jot.id)},api);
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
    const title=d.jot.summary||d.jot.name||'Jot '+d.id;
    b.append(...jotWords(title,d.jot.tags,d.t,d.tag));
    b.onclick=async()=>{
      const open=body.hidden;
      body.hidden=!open;b.setAttribute('aria-expanded',open);
      if(!open||body.childNodes.length)return;
      body.append(el('div','sub-a','Loading…'));
      let j=d.jot;
      try{j=await api('/jots/'+d.id);}catch(err){body.replaceChildren();body.hidden=true;b.setAttribute('aria-expanded','false');note(err.message);return;}
      const gone=text=>{resolved.add('d'+d.id+'-'+d.revision);box.remove();note(text);tries=4;poll();};
      const e=agentReplyTarget(j),row=el('div','row-a acts-a'),back=background({jot:j});
      body.replaceChildren(el('div','line-a',title),prose(agentNextStep(j.text)||'No details.','said-a'));
      if(e)body.append(agentReplyForm(e,{request:api,onSent:gone,onFail:err=>note(err.message)}));
      if(back)row.append(back.button);
      row.append(textButton('Open jot',()=>openJotById(d.id)));
      row.append(closeButton(j,gone));body.append(row);
      if(back)body.append(back.box);
    };
    box.append(b,body);
    return box;
  }
  function decisionList(list,most=6,byProject=false){
    const box=el('div','jots-a');
    if(!list.length)return box;
    const some=(into,list,most)=>{
      into.append(...list.slice(0,most).map(decision));
      if(list.length<=most)return;
      const more=textButton('Show all '+list.length,()=>{more.setAttribute('aria-expanded','true');more.hidden=true;into.append(...list.slice(most).map(decision));});
      into.append(more);
    };
    box.append(el('div','jots-head-a','Your decisions, no hurry'));
    if(!byProject){some(box,list,most);return box;}
    for(const g of model.piles){
      const mine=list.filter(d=>d.tag===g.tag),part=el('section','pile-a'),top=el('div','row-a pile-head-a');
      if(!mine.length)continue;
      top.append(tagMark(g.tag),el('b','grow-a cut-a',g.name));part.append(top);some(part,mine,3);box.append(part);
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
        const form=agentReplyForm(e,{request:api,onFail:err=>note(err.message),onSent:text=>{form.remove();b.setAttribute('aria-expanded','false');note(text);tries=4;poll();}});
        box.insertBefore(form,row);form.querySelector('textarea').focus();
      });
      row.append(b);
    }
    row.append(textButton('Open jot',()=>openJotById(th.id)));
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
      if(to&&agentStarts(to))box.append(agentReplyForm(to,{request:api,onFail:err=>note(err.message),onSent:gone}));
      const row=el('div','row-a acts-a');
      row.append(closeButton(e.thread.jot,gone));
      row.append(textButton('Open jot',()=>openJotById(e.id)));
      box.append(row);
      return box;
    }
    const title=agentTitle(e),asked=(e.question||e.summary||'').trim(),same=!asked||asked===title.trim();
    const top=el('div','row-a meta-a'),short=el('b','grow-a',same?title:agentBrief(title,e.tag,now).title);
    short.title=title;top.append(tagMark(e.tag,e.fyi?'note':'ask'),short,ageChip(e.t));
    const where=e.agent==='You'?'you':agentName(e.agent)+(e.device&&e.device!=='Unknown device'?' on '+e.device:'');
    box.append(top,el('div','from-a',same||e.agent==='You'?'From '+where:where+(e.fyi?' says:':' asks:')));
    if(!same)box.append(prose(asked,'said-a'));
    const finish=text=>{
      resolved.add(key);box.remove();pane.classList.toggle('wide-a',!!pane.querySelector('[aria-expanded=true]'));
      note(text);tries=4;poll();
    };
    box.append(agentReplyForm(e,{request:api,onSent:finish,onFail:err=>note(err.message)}));
    const acts=el('div','row-a acts-a'),back=background(e);
    if(back)acts.append(back.button);
    if(e.id)acts.append(textButton('Open jot',()=>openJotById(e.id)));
    if(e.kind==='notify'&&e.id){
      const ok=textButton('Got it, no reply',async()=>{
        ok.disabled=true;
        try{
          await dismissAgentMessage(e,api);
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
    const box=el('div','task-state-a'),row=el('div','chips-a'),{text,color}=agentTag(p),stuck=agentStuck(p),due=p.threads.map(th=>agentDue(th.jot?.tags,now)).find(Boolean);
    // One known only by its decisions has no state to tell.
    if(p.list)return box;
    const at=p.stage==='queued'?p.to:p.place==='You'?p.from:p.place;
    row.append(chip(text,color));
    if(at&&at!=='You')row.append(chip((['queued','handoff'].includes(p.stage)?'→ ':'')+at));
    if(due)row.append(chip(due.text,due.late?'#ff8da0':'#ffc575'));
    row.append(ageChip(p.t));box.append(row);
    if(stuck)box.append(el('span','',stuck));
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
  function jotList(p,skip=[]){
    const box=el('div','jots-a'),seen=new Set(skip);
    const group=(title,jots)=>{
      const fresh=jots.filter(j=>j.id&&!seen.has(j.id));
      if(!fresh.length)return;
      box.append(el('div','jots-head-a',title));
      for(const j of fresh){
        seen.add(j.id);
        const b=el('button','jot-row-a');b.type='button';b.title='Open this jot';
        b.append(...jotWords(j.summary||j.name||j.title||'Jot '+j.id,j.tags,j.t||(j.updated||j.id)/1000,p.tag));
        b.onclick=()=>{hidePeek();openJotById(j.id);};
        box.append(b);
      }
    };
    group('This task',[...p.threads.map(th=>({id:th.id,summary:th.title,tags:th.jot?.tags,t:th.t})),...p.asks.map(e=>({id:e.id,summary:agentTitle(e),tags:e.jot?.tags,t:e.t})),
      ...(p.work?.id?[{id:p.work.id,summary:p.work.summary,t:p.work.t}]:[])]);
    if(!p.tag)return box;
    const wait=el('div','sub-a','Loading more jots…');box.append(wait);
    relatedJots(p.tag).then(([open,recent])=>{wait.remove();group('Open work on '+p.name,open);group('Recent',recent);if(peek)placePeek();},
      ()=>{wait.textContent='Could not load more jots.';});
    return box;
  }
  // THE HOVER CARD beside what is pointed at: a project's state and jots, or a line on anything else. The
  // map holds still while it is open, so that the card can be read and reached.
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
    const id=h.kind+' '+(h.item?.key||''),d=agentDescribe(h,now,model.inbox,model.decisions);
    if(peek?.id===id){clearTimeout(peek.timer);return;}
    hidePeek();
    peek={id,timer:0,box:g.getBoundingClientRect(),brief:h.kind!=='task'};
    card.classList.toggle('brief-a',peek.brief);
    if(peek.brief){
      card.append(el('b','',d.name));
      if(d.act)card.append(el('span','sub-a'+(d.need?' need-a':' bad-a'),d.act));
      if(d.state)card.append(el('span','sub-a',d.state));
      for(const x of (h.kind==='pile'?h.item.list:[]).slice(0,4)){
        const row=el('span','row-a pile-row-a');row.append(...jotWords(x.jot.summary||x.jot.name||'',x.jot.tags,x.t,x.tag));card.append(row);
      }
      card.hidden=false;placePeek();
      return;
    }
    const p=h.item,top=el('div','row-a head-a'),mark=el('span','badge-a task-badge-a');
    mark.innerHTML=taskMark(p);mark.style.setProperty('--g',p.look.color);
    top.append(mark,el('b','grow-a cut-a',p.name));
    const waits=d.need,said=p.asks[0]?.question||p.threads[0]?.said||'';
    card.append(top,taskState(p));
    if(said||p.title&&p.title!==p.name)card.append(el('div','line-a',said||agentBrief(p.title,p.tag,now).title));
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
    }else if(kind==='you'||item.phone){
      const list=inboxFor(()=>true),need=list.filter(e=>!e.fyi).length;
      body.append(head('<svg viewBox="0 0 24 24"><circle cx="12" cy="8" r="4"/><path d="M4 21c1-5 4-7 8-7s7 2 8 7"/></svg>',
        need?need+' waiting on you':'Nothing waiting on you',list.length>need?(list.length-need)+' to read, no answer needed':'','#ffc575'));
      for(const e of list)body.append(message(e));
      if(!item?.phone)body.append(decisionList(decisionsFor(()=>true),6,true));
    }else if(kind==='station'){
      const s=item;
      body.append(head('<svg viewBox="0 0 24 24">'+(agentGlyphs[s.kind]||agentGlyphs.desktop)+'</svg>',s.name,
        s.link?s.link.say:s.agents.length?s.agents.length+' agent'+(s.agents.length===1?'':'s'):agentKindNames[s.kind]||'','#8fa9f0'));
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
      const yours=p.tag?decisionsFor(d=>d.tag===p.tag):[];
      body.append(decisionList(yours,4));
      for(const th of p.threads)if(ids.has(th.id))body.append(talk(th));
      body.append(jotList(p,yours.map(d=>d.id)));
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
  // The panel for a project in the list or for its decisions. What belongs to no project is in yours.
  const openFor=p=>p.list&&!p.tag?{kind:'you'}:{kind:'task',item:p.list&&model.tasks.find(t=>t.family===p.tag)||p};
  function pick(target){
    const g=target.closest('[data-k]'),h=g?hits[+g.dataset.k]:over;
    if(!h){goHome();return;}
    // What was clicked is read in its panel, so the map may turn to it.
    sheet=h.kind==='pile'?openFor(h.item):h;over=null;pace=pace||.25;renderSheet();
    if(pref.history&&h.kind==='agent')filter(h.item.key);
  }
  root.addEventListener('keydown',ev=>{if(ev.key==='Escape'){if(sheet)closeSheet();else if(lens)goHome();}});

  // Where a task is: its stage and holder, what the user last asked, the latest agent message,
  // the hops so far, and why it is stuck.
  function taskBody(th,withReason=true,withTop=true){
    const body=document.createDocumentFragment();
    if(withTop){
      const top=el('div','row-a meta-a');
      const who=th.holder&&!['You','todo'].includes(th.holder)?' · '+th.holder:'';
      const stage=chip(agentStages[th.stage]+who,agentStageColors[th.stage]);
      const name=el('b','grow-a cut-a',agentBrief(th.title,th.tag,now).title);name.title=th.title;
      top.append(name,stage,ageChip(th.t));
      body.append(top);
    }
    if(withReason&&th.stuck)body.append(el('div','reason-a',th.stuck));
    else if(!withReason&&th.stuck)body.append(el('div','said-a',th.stuck));
    const line=(who,text)=>{const s=agentBrief(text,th.tag,now),d=el('div','line-a',who+': '+s.title);d.title=s.full;body.append(d);};
    if(th.asked)line('You',th.asked);
    if(th.said)line(th.from||'Agent',th.said);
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
  let scene=null,cam=null,yaw=homeYaw,pitch=null,pointed=null,framed='',focus=[],drag=null,far=null,ticks=0,life=0,rate=1,last=0,frame=0,lens=null,wheeled=-1e4;
  const topicOf=h=>h?.kind==='devices'?null:h?.kind==='task'||h?.kind==='pile'&&h.item.tag?{family:h.item.family}:h?.kind==='pile'||h?.kind==='you'?{body:''}:h?.kind==='station'?{body:h.item.key}:h?.kind==='agent'?{body:h.item.device.toLowerCase()}:null;
  // A tall space looks down on the map more steeply than a wide one, so that the orbits fill either.
  const level=()=>Math.asin(Math.max(.42,Math.min(.87,scene.H/scene.W*.85))),room=()=>({right:sheet&&scene.W>760?394:0});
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
    // Your own panel goes with the whole map, and names each group of your decisions.
    const whole=!topic||topic.body==='',bodies=whole?[scene.you,...scene.bodies]:agentRelated(scene,topic);
    const moved=JSON.stringify(topic)!==JSON.stringify(JSON.parse(framed||'[null]')[0]),turned=!whole&&moved;
    if(moved)lens=null;
    if(turned&&bodies.length>1)yaw=agentAim(bodies,[scene.you,...scene.bodies],{yaw,pitch},scene.W,scene.H,{...room(),most:2.4}).yaw;
    framed=next;
    // The top of each route has to fit as well.
    focus=bodies.concat(scene.legs.filter(l=>whole||(topic.family?l.family===topic.family:bodies.includes(l.a)&&bodies.includes(l.b)))
      .map(l=>{const [x,y,z]=l.pts[l.pts.length>>1];return {x,y,z,r:0};}),
      bodies.includes(scene.you)?scene.piles.map(({at:[x,y,z]})=>({x,y,z,r:0})):[]);
    focus.most=whole?9:2.4;
    reset.hidden=whole&&!lens&&Math.abs(Math.sin((yaw-homeYaw)/2))<.02&&pitch===level();
  }
  // The natural view from this side, before any zooming in. It sways a little.
  const natural=()=>agentFrame(focus,yaw+(calm.matches||drag?0:.07*Math.sin(ticks/9000)/Math.max(1,lens?.k||1)),pitch,scene.W,scene.H,{...room(),most:focus.most});
  function tick(t){
    if(disposed)return;
    frame=requestAnimationFrame(tick);
    const dt=Math.min(100,t-last);
    if(!scene||dt<(calm.matches&&!drag?250:24))return;
    last=t;
    const zooming=t-wheeled<700;
    // It stops and slows down at once, and picks up again gently.
    const want=peek?0:pace;
    rate=want<rate?want:rate+(want-rate)*Math.min(1,dt/500);
    if(!calm.matches){ticks+=dt*rate;life+=dt;}
    const goal=agentHold(natural(),lens);
    if(!cam||calm.matches)cam=goal;
    else if(want||zooming||drag){
      const k=1-Math.exp(-dt/(drag?50:zooming?90:300));
      goal.yaw=cam.yaw+Math.atan2(Math.sin(goal.yaw-cam.yaw),Math.cos(goal.yaw-cam.yaw));
      for(const n in goal)cam[n]+=(goal[n]-cam[n])*k;
    }
    painter.draw(cam,ticks,dt,life);
  }
  space.onpointerdown=ev=>{if(ev.button===0)drag={id:ev.pointerId,x:ev.clientX,y:ev.clientY,yaw,pitch,moved:false};};
  space.onpointermove=ev=>{
    if(!drag){
      // A route is too thin for a button of its own.
      if(ev.pointerType!=='mouse'||ev.target.closest('[data-k]')||!scene)return;
      const b=space.getBoundingClientRect(),k=painter.route(ev.clientX-b.left,ev.clientY-b.top),h=k==null?null:hits[k];
      space.classList.toggle('on-a',!!h);
      if(h!==over){over=h;spot(topicOf(h));}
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
    if(ev.key==='+'||ev.key==='='||ev.key==='-'){ev.preventDefault();zoom(scene.W/2,scene.H/2,ev.key==='-'?.7:1.4);}
  };
  // Scrolling closes in on what is under the pointer. Scrolling back leads out to the natural view, and on
  // from there until the whole map is small.
  function zoom(x,y,by){
    if(!scene||!cam||drag)return;
    let depth=0,least=1e9;
    for(const b of [scene.you,...scene.bodies]){
      const p=agentProject(cam,b.x,b.y,b.z),d=Math.hypot(p.x-x,p.y-y);
      if(d<least){least=d;depth=p.near;}
    }
    hidePeek();wheeled=performance.now();
    const home=natural();far=agentFar(scene,home,room());
    lens=agentZoom(lens,cam,home,x,y,by,depth,far);aim();
  }
  space.addEventListener('wheel',ev=>{
    // All the way out, the page scrolls.
    if(!ev.deltaY||ev.deltaY>0&&lens&&far&&lens.k<=far.k+.001)return;
    ev.preventDefault();
    const b=space.getBoundingClientRect(),d=ev.deltaY*(ev.deltaMode===1?33:ev.deltaMode===2?400:1);
    zoom(ev.clientX-b.left,ev.clientY-b.top,Math.exp(-Math.max(-240,Math.min(240,d))*(ev.ctrlKey?.01:.0022)));
  },{passive:false});
  function goHome(){yaw=homeYaw;pitch=level();lens=null;closeSheet();}
  reset.onclick=goHome;

  // THE PROJECT LIST beside the map.
  function listFleet(){
    const rows=agentFleet(model.tasks,model.piles),box=find('.fleet-a'),next=JSON.stringify(rows.map(r=>[r.family,r.name,r.look.color,r.rank,r.lines,r.busy]));
    for(const r of rows)fleet.set(r.family,r.item||r.pile);
    if(next===fleetSig)return;
    fleetSig=next;box.hidden=!rows.length;
    box.replaceChildren(el('h2','','Projects'));
    for(const r of rows){
      if(r.rank===4&&!box.querySelector('.later-a')){const h=el('h2','later-a','Long term');h.title='Projects with decisions for you, when you have time';box.append(h);}
      const b=el('button','project-a'+(r.rank===3?' rest-a':'')),mark=el('span','badge-a task-badge-a'),text=el('span','grow-a');
      b.type='button';b.dataset.family=r.family;mark.innerHTML=taskMark(r);mark.style.setProperty('--g',r.look.color);
      text.append(el('b','cut-a',r.name));
      text.append(...r.lines.map(l=>chip(l.text,l.color)));
      b.append(mark,text);
      if(r.busy){const g=el('span','');g.innerHTML=agentGears('An agent is working on this');g.style.color=r.look.color;b.append(g);}
      b.onclick=()=>{sheet=openFor(fleet.get(r.family));over=null;renderSheet();};
      box.append(b);
    }
  }
  function drawSky(){
    const width=Math.round(space.clientWidth||root.clientWidth||800);
    const out=agentSky(model,now,{width,height:space.clientHeight,kinds,makes,order,names,was,health,show:drawn,
      net:network?agentNetwork(feed,inventory,now):null});
    hits=out.hits;
    if(out.sig===scene?.sig){scene.all=out.all;return;}
    const level0=pitch==null||scene&&pitch===level();
    scene=out;was=out.places;
    if(level0)pitch=level();
    painter.set(out);aim();
  }
  const watch=new ResizeObserver(()=>{if(model&&(space.clientWidth!==scene?.W||space.clientHeight!==scene?.H))drawSky();});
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
    if(e.id){const o=iconButton('open','Open jot');o.onclick=()=>openJotById(e.id);d.append(o);}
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
    health=agentHealth(feed,names,kinds,now);
    listFleet();
    drawSky();
    refreshSheet();
    if(over)over=follow(over);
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
      const opts={signal:abort.signal},get=path=>api(path,opts);
      const data=await get('/agents?epoch='+epoch+'&after='+after+'&since='+serial);
      if(disposed||paused)return;
      const reset=epoch!==data.epoch;
      if(reset){
        const origin=typeof stats==='undefined'?(await get('/stats')).server?.origin:stats.server?.origin;
        const listed=await get('/jots/by-name/home-inventory').catch(()=>null);
        inventory=listed?.text||'';
        known=agentKnownTags((await get('/tags').catch(()=>({tags:[]}))).tags);
        const entries=typeof aclNow==='undefined'?[]:aclNow.entries;
        hosts=agentHosts(inventory,origin,data.host,entries);
        kinds=agentKinds(inventory);
        makes=agentMakes(inventory);
        watchFeed(agentFeedUrl(inventory));
        // A mesh satellite is drawn even when nobody wrote down its address.
        names=[...new Set([...hosts.values(),...agentInventory(inventory).filter(([n,role])=>agentKind(n,role)==='satellite').map(([n])=>n)])];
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
      const fresh=data.events;
      for(const e of fresh)if(e.seq)after=Math.max(after,e.seq);
      serial=data.serial;epoch=data.epoch;triage=data.triage_start;historyEnabled=data.history;
      raw=raw.concat(fresh).sort((a,b)=>b.at-a.at).slice(0,3200);
      now=data.now/1000;offset=now-Date.now();
      error.hidden=true;
      live=true;controls();
      paint();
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
  const timer=setInterval(poll,3000);
  const clock=setInterval(()=>{
    if(disposed||paused||!live||document.hidden||!error.hidden)return;
    const t=Date.now()+offset;
    root.querySelectorAll('.age-a').forEach(a=>{
      a.textContent=a.dataset.timer==='true'?agentDuration(Math.max(1000,t-a.dataset.time)):agentAge(t,+a.dataset.time);
    });
  },1000);
  document.addEventListener('visibilitychange',poll);
  stopAgents=()=>{
    disposed=true;cancelAnimationFrame(frame);clearTimeout(spot.timer);clearInterval(timer);clearInterval(clock);abort.abort();watch.disconnect();
    document.removeEventListener('visibilitychange',poll);removeEventListener('message',onFeed);
  };
  controls();paint();poll();
}
)AGENTS"
