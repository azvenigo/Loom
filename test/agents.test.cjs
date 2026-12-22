// Run with node --test test/agents.test.cjs. Exercise the same reducer embedded in Loom.
const {test} = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const script = file => {
    const source = fs.readFileSync(path.join(__dirname, '../web', file), 'utf8');
    return source.slice(source.indexOf('R"AGENTS(')+9, source.lastIndexOf(')AGENTS"'));
};
const names = 'agentHosts,agentModel,saveAgentReply,dismissAgentMessage,agentKind,agentKinds,sendAgentReply,agentSky,agentMarks,'+
    'agentStageColors,agentLegend,agentLegendStages,agentDescribe,agentLinks,agentJotLink,agentReplyPlan,agentReplyTarget,agentName,agentLetter,'+
    'agentTopic,agentKnownTags,agentLook,agentTaskColors,agentTaskIcons,agentFleet,agentProject,agentFrame,agentAim,agentHold,agentZoom,agentRelated,agentTokenAt,agentShapeKey,agentShapes,agentDevices,agentWire,agentFirefly,agentMakes,agentSweeps,agentGears,agentAsks,agentNextStep,agentHealth,agentFeedUrl,closeAgentItem,agentFar,agentBrief,agentDue,agentDuration,agentAge,agentNetwork';
const {agentHosts,agentModel,saveAgentReply,dismissAgentMessage,agentKind,agentKinds,sendAgentReply,agentSky,agentMarks,
    agentStageColors,agentLegend,agentLegendStages,agentDescribe,agentLinks,agentJotLink,agentReplyPlan,agentReplyTarget,
    agentName,agentLetter,agentTopic,agentKnownTags,agentLook,agentTaskColors,agentTaskIcons,agentFleet,agentProject,agentFrame,agentAim,agentHold,agentZoom,
    agentRelated,agentTokenAt,agentShapeKey,agentShapes,agentDevices,agentWire,agentFirefly,agentMakes,agentSweeps,agentGears,agentAsks,agentNextStep,agentHealth,agentFeedUrl,closeAgentItem,agentFar,agentBrief,agentDue,agentDuration,agentAge,agentNetwork} =
    vm.runInNewContext(script('SynapseDevices.h') + script('SynapseMap.h') + script('Agents.h') + '\n({'+names+'})',{URL,URLSearchParams});

const now = 4_000_000;
function event(secondsAgo, kind, extra={}) {
    return {at:(now-secondsAgo*1000)*1000, agent:'builder', device:'lab', kind, ...extra};
}

test('concurrent runs, elapsed time across the left edge and expired heartbeats', () => {
    const model = agentModel([
        event(1,'finish',{task:'one'}), event(1000,'start',{task:'one'}),
        event(30,'pulse',{task:'two'}), event(50,'start',{task:'two'}),
        event(91,'start',{task:'three'})
    ], now, 15, []);
    assert.equal(model.list[0].active.length,1);
    assert.equal(model.list[0].active[0].task,'two');
    assert.equal(model.rows[0].duration,999000);
    assert.equal(model.bands.length,2);
    assert.ok(!model.rows.some(r=>r.kind==='pulse'));
});

test('shared edits and directed reports stay distinct, even on a shared IP', () => {
    const events = [
        event(12,'write',{id:7,seq:1}),
        event(9,'write',{id:7,seq:2,agent:'reviewer'}),
        event(3,'message',{to:'Reviewer',task:'review'})
    ];
    const {rows} = agentModel(events,now,60,[]);
    assert.equal(rows[1].interval,3000);
    assert.equal(rows[1].shared.key,rows[2].key);
    assert.equal(rows[1].targetKey,undefined);
    assert.equal(rows[0].targetKey,rows[1].key);
    events.push(event(1,'start',{agent:'reviewer',device:'another lab',task:'other'}));
    assert.equal(agentModel(events,now,60,[]).rows[1].targetKey,undefined);
});

test('phone queue, answer latency and device questions are separate', () => {
    const events = [
        event(120,'notify',{id:8,seq:1,summary:'Latest question'}),
        event(90,'reply',{id:8,seq:2,agent:'user'}),
        event(60,'question',{task:'build'}),
        event(20,'answered',{task:'build'})
    ];
    const pending = [{id:8,tags:['notify'],summary:'Original title'}];
    const open = agentModel(events.slice(0,1),now,60,pending);
    assert.equal(open.inbox[0].summary,'Latest question');
    assert.equal(open.nodes.get(open.rows[0].targetKey).device,'Jot mobile');
    const closed = agentModel(events,now,60,[]);
    assert.equal(closed.inbox.length,0);
    assert.equal(closed.rows[0].response,40000);
    assert.equal(closed.rows[2].response,30000);
});

test('open jots remain available even when history is empty', () => {
    const open = agentModel([],now,60,[{id:1,tags:['status:needs-input'],summary:'Pick a date'}]);
    assert.equal(open.inbox[0].kind,'ask');
    assert.equal(open.list.length,1);
    assert.equal(open.rows.length,0);
});

test('a fast dispatch keeps the latest instruction and orders equal timestamps by cursor', () => {
    const model = agentModel([
        event(1,'finish',{serial:2,id:7,task:'job'}),
        event(1,'start',{serial:1,id:7,task:'job'}),
        event(1,'claim',{seq:4,id:7,summary:'Original title'}),
        event(1,'reply',{seq:3,id:7,summary:'Run tests'})
    ],now,60,[]);
    assert.equal(model.rows[0].duration,0);
    assert.equal(model.rows[1].summary,'Run tests');
    assert.ok(model.list.every(n=>!n.active.length));
});

test('reported and observed device names group multiple agents with a stable color', () => {
    const aliases=agentHosts('| **studio** | .9 |', 'http://192.0.2.9:7700', 'studio');
    const events=[
        event(15,'start',{device:'studio',task:'build'}),
        event(10,'start',{agent:'reviewer',device:null,origin:'::ffff:192.0.2.9',task:'review'})
    ];
    const original=agentModel(events,now,15,[],aliases);
    assert.equal(original.devices.length,1);
    assert.equal(original.devices[0].members.length,2);
    const extra=event(1,'start',{device:'other',task:'other'});
    const next=agentModel([...events,extra],now,15,[],aliases);
    assert.equal(next.devices.find(d=>d.device==='studio').color,original.devices[0].color);
});

test('handoff moves a task and its project while preserving time on the source', () => {
    const events=[
        event(20,'start',{task:'build',project:'Loom',summary:'Compile',id:123}),
        event(15,'message',{task:'build',to:'builder',to_device:'studio'}),
        event(10,'handoff',{task:'build',to:'builder',to_device:'studio'}),
        event(9,'pulse',{task:'build'}),
        event(8,'finish',{task:'build'})
    ];
    const owner=(model,device)=>model.list.find(n=>n.device===device);
    const before=agentModel(events.slice(0,2),now,15,[]);
    assert.equal(owner(before,'lab').active.length,1);
    const pending=agentModel(events,now,15,[]);
    assert.equal(owner(pending,'lab').active.length,0);
    assert.equal(owner(pending,'studio').incoming[0].project,'Loom');
    assert.equal(pending.rows[0].duration,10000);
    events.push(event(5,'pulse',{task:'build',device:'studio'}));
    events.push(event(4,'handoff',{task:'build',device:'studio',to:'builder',to_device:'lab'}));
    events.push(event(2,'pulse',{task:'build'}));
    const resumed=agentModel(events,now,15,[]);
    assert.equal(owner(resumed,'studio').active.length,0);
    assert.equal(owner(resumed,'lab').active[0].id,123);
    assert.equal(owner(resumed,'lab').active[0].summary,'Compile');
});

test('an answer from another device closes the question and shows the response time', () => {
    const query=event(10,'question',{task:'build',reply_name:'agent-answer-1'});
    const model=agentModel([query],now,60,[],new Map(),[
        {id:now*1000,name:query.reply_name,origin:'192.0.2.3'}
    ]);
    assert.equal(model.inbox.length,0);
    assert.equal(model.rows[0].kind,'deviceAnswer');
    assert.equal(model.rows[0].agent,'You');
    assert.equal(model.rows[0].targetKey,model.rows[1].key);
    assert.equal(model.rows[0].response,10000);
});

test('a reply draft cannot change a newer jot revision and sends a conditional patch', async () => {
    const e={kind:'notify',id:10,revision:11,jot:{}};
    await assert.rejects(saveAgentReply(e,'yes',async()=>({id:10,updated:12})),{status:409});
    const writes=[];
    await saveAgentReply(e,'yes',async(path,options)=>{
        if(!options)return {id:10,updated:11,text:'Original?',tags:['notify','todo']};
        writes.push([path,JSON.parse(options.body)]);
    });
    assert.deepEqual(writes,[['/jots/10?expect_updated=11',{
        text:'Original?\n\nyou: yes',tags:['todo','notify:seen','replied','reply:loom'],editor:'user'
    }]]);
});

test('a message that needs nothing is FYI: listed last, shown by its latest entry, not waiting', () => {
    const pending = [
        {id:20,tags:['notify'],summary:'Image',text:'Make one.\n\nagent (lab): Done. https://x/a.png Nothing needed.'},
        {id:21,tags:['notify'],summary:'Deploy',text:'Ship it?\n\nagent (lab): Staging or prod?'}
    ];
    const model = agentModel([event(5,'notify',{id:20,seq:1}),event(60,'notify',{id:21,seq:2})],now,60,pending);
    assert.equal(JSON.stringify(model.inbox.map(e=>[e.id,!!e.fyi])),'[[21,false],[20,true]]');
    assert.equal(model.inbox[1].summary,'Done. https://x/a.png Nothing needed.');
    assert.equal(model.list.reduce((n,a)=>n+a.waiting.length,0),1);
});

test('Got it swaps notify for notify:seen with a conditional patch and touches nothing else', async () => {
    const e={kind:'notify',id:10,revision:11,jot:{}};
    await assert.rejects(dismissAgentMessage(e,async()=>({id:10,updated:12})),{status:409});
    const writes=[];
    await dismissAgentMessage(e,async(path,options)=>{
        if(!options)return {id:10,updated:11,text:'x',tags:['todo','notify']};
        writes.push([path,options.method,JSON.parse(options.body)]);
    });
    assert.deepEqual(writes,[['/jots/10?expect_updated=11','PATCH',{tags:['todo','notify:seen'],editor:'user'}]]);
});

test('a task shows who holds it, the hops it took, and why it is stuck', () => {
    const ev = [
        event(4000,'reply',{id:9,seq:1,summary:'swap the icon'}),
        event(3990,'start',{id:9,task:'r1',device:'gpu'}),
        event(3900,'finish',{id:9,task:'r1',device:'gpu'}),
        event(3890,'notify',{id:9,seq:2,agent:'claude',device:'gpu',summary:'Cropped. Left a todo for the build machine.'})
    ];
    const todo = {id:(now-3880*1000)*1000,tags:['todo','for:agent'],summary:'Install the icon',links:[9]};
    let m = agentModel(ev,now,60,[],new Map(),[],[{id:9,tags:['notify:seen'],summary:'App icon'}],[todo]);
    let th = m.threads.find(t=>t.id===9);
    assert.equal(th.stage,'passed');
    assert.equal(JSON.stringify(th.trail.map(h=>h.who)),'["You","gpu","You","Todo"]');
    assert.match(th.stuck,/Nothing picks those up/);
    assert.equal(m.inbox[0].kind,'stuck');

    // A reply saved in Loom never reaches an agent: stuck, whatever the todo says.
    ev.push(event(60,'homeReply',{id:9,seq:3,agent:'user',summary:'why not hand it on?'}));
    m = agentModel(ev,now,60,[],new Map(),[],[{id:9,tags:['notify:seen','replied','reply:loom']}],[todo]);
    th = m.threads.find(t=>t.id===9);
    assert.equal(th.stage,'saved');
    assert.equal(th.asked,'why not hand it on?');
    assert.match(th.stuck,/not sent to an agent/);
    assert.equal(agentReplyTarget(th.jot).kind,'unsent');

    // A live run is not stuck; a silent one is.
    ev.push(event(30,'reply',{id:9,seq:4,summary:'go'}),event(20,'start',{id:9,task:'r2',device:'build'}));
    m = agentModel(ev,now,60,[],new Map(),[],[{id:9,tags:['agent:working']}],[todo]);
    th = m.threads.find(t=>t.id===9);
    assert.equal(th.stage,'running');
    assert.equal(th.holder,'build');
    assert.equal(th.stuck,'');
    assert.ok(!m.inbox.some(e=>e.kind==='stuck'));
    m = agentModel(ev,now+600000,60,[],new Map(),[],[{id:9,tags:['agent:working']}],[todo]);
    assert.equal(m.threads.find(t=>t.id===9).stage,'stalled');

    // An FYI that was read closes the task.
    const done = [event(100,'reply',{id:11,seq:9}),event(50,'notify',{id:11,seq:10,summary:'All set. Nothing needed.'})];
    m = agentModel(done,now,60,[],new Map(),[],[{id:11,tags:['notify:seen']}],[]);
    assert.equal(m.threads[0].stage,'done');
    assert.equal(m.threads[0].open,false);
});

test('a task shows the newest agent line in its jot, not an older phone message', () => {
    const ev = [event(4000,'reply',{id:9,seq:1,summary:'push'}),
        event(3900,'notify',{id:9,seq:2,agent:'claude',device:'gpu',summary:'Not pushed: agents here cannot push.'}),
        event(20,'start',{id:9,task:'r1',device:'build'})];
    const said = text => {
        const th = agentModel(ev,now,60,[],new Map(),[],[{id:9,tags:['agent:working'],text}],[]).threads[0];
        return [th.stage,th.from,th.said].join('|');
    };
    assert.equal(said('Pick one\n\nagent (gpu): Not pushed: agents here cannot push.\n\nagent (lab): passing to build: the branch is pushed.'),
        'running|lab|passing to build: the branch is pushed.');
    assert.equal(said(undefined),'running|gpu|Not pushed: agents here cannot push.');
});

test('each computer gets a shape from its inventory role, or else its name', () => {
    const kinds = agentKinds([
        '| Host | IP | Role |',
        '| **alpha** | .10 | Main desktop. Has a laptop dock. |',
        '| Lab Box | .11 | Storage server for the lab |',
        '| beta | .12 | Synology NAS |'
    ].join('\n'));
    assert.equal(kinds.get('alpha'),'desktop');
    assert.equal(kinds.get('lab box'),'server');
    assert.equal(kinds.get('beta'),'nas');
    assert.equal(agentKind('Jot mobile'),'phone');
    assert.equal(agentKind('travel-laptop'),'laptop');
});

test('a reply goes through Jot with its key, and is never quietly saved without one', async () => {
    const e={kind:'notify',id:'10',revision:11,jot:{}};
    const posts=[];
    const how=await sendAgentReply(e,'go',null,{url:'http://jot.test',k:'a b'},async(url,o)=>{posts.push([url,o]);return {ok:true};});
    assert.equal(how,'sent');
    assert.equal(posts[0][0],'http://jot.test/jot/remind?k=a%20b');
    assert.equal(posts[0][1].headers['Content-Type'],'text/plain');
    assert.deepEqual(JSON.parse(posts[0][1].body),{id:10,action:'reply',text:'go',revision:11});
    await assert.rejects(sendAgentReply(e,'go',null,{url:'http://jot.test',k:'x'},async()=>({ok:false,status:404})),e=>e.connect&&/did not accept/.test(e.message));
    await assert.rejects(sendAgentReply(e,'go',null,{url:'http://jot.test',k:'x'},async()=>{throw TypeError('x');}),e=>e.connect&&/Could not reach/.test(e.message));

    const writes=[];
    const request=async(path,options)=>{
        if(!options)return {id:10,updated:11,text:'Q?',tags:['notify']};
        writes.push(path);
    };
    const none=()=>assert.fail("posted without a key");
    await assert.rejects(sendAgentReply(e,'go',request,null,none),e=>e.connect);
    assert.deepEqual(writes,[]);
    assert.equal(await sendAgentReply({...e,kind:'ask'},'go',request,null,none),'saved');
    assert.deepEqual(writes,['/jots/10?expect_updated=11']);
});

test('a reply that was only saved can be sent from the jot, with or without more text', async () => {
    const hour=3600000,jot=(tags,age=0)=>({id:10,updated:(now-age)*1000,text:'Q?\n\nyou: yes',tags});
    const kind=(tags,age)=>(agentReplyTarget(jot(tags,age),now)||{}).kind;
    assert.equal(kind(['for:human','notify:seen','replied','reply:loom']),'unsent');
    assert.equal(kind(['notify:seen','replied']),undefined);            // on its way
    assert.equal(kind(['notify:seen','replied'],7*hour),'unsent');      // too old to be picked up
    assert.equal(kind(['notify:seen','agent:working']),undefined);
    assert.equal(kind(['for:human','notify:seen']),'again');
    const bodies=[],post=async(url,o)=>{bodies.push(JSON.parse(o.body));return {ok:true,status:204};},key={url:'http://jot.test',k:'x'};
    const e=agentReplyTarget(jot(['notify:seen','replied','reply:loom']),now);
    assert.equal(await sendAgentReply(e,'',null,key,post),'sent');
    assert.equal(await sendAgentReply(e,'and this',null,key,post),'sent');
    assert.deepEqual(bodies,[{id:10,action:'send'},{id:10,action:'send',text:'and this'}]);
});

// Where each body lands on the screen, seen from one side.
const shown = (sky,yaw,pitch=.5) => {
    const all = [sky.you,...sky.bodies], c = agentFrame(all,yaw,pitch,sky.W,sky.H);
    return all.map(b=>({b,...agentProject(c,b.x,b.y,b.z)}));
};
const numbers = v => {
    if(typeof v==='number')assert.ok(Number.isFinite(v));
    else if(Array.isArray(v))v.forEach(numbers);
};

test('the map shows each computer, its agents, a marker per task and what waits on you', () => {
    const ev = [
        event(4000,'start',{agent:'claude',device:'gpu',task:'old'}),
        event(3990,'finish',{agent:'claude',device:'gpu',task:'old'}),
        event(30,'reply',{id:9,seq:1,summary:'swap the icon'}),
        event(20,'start',{id:9,agent:'claude',device:'build',task:'r2'}),
        event(5,'question',{agent:'codex',device:'build',task:'icon',summary:'Which size?',reply_name:'r'})
    ];
    const m = agentModel(ev,now,60,[],new Map(),[],[{id:9,tags:['agent:working'],summary:'App icon'}],[]);
    const sky = agentSky(m,now,{width:900}), body = name => sky.bodies.find(b=>b.name===name);
    assert.ok(body('build').live&&body('build').wait);
    assert.ok(body('gpu')&&!body('gpu').live);
    assert.ok(sky.hits.some(h=>h.label==='Claude on build'));
    const token = sky.tokens.find(t=>t.p.threads[0]?.id===9);
    assert.ok(token.running);
    assert.equal(token.home,body('build'));
    assert.match(sky.hits[token.k].label,/^App icon: Running/);
    assert.equal(token.way.a.phone,true,'your reply left from the phone');
    for(const l of sky.legs)numbers(l.pts);
    for(const t of sky.tokens)numbers(agentTokenAt(t,5000));
    assert.equal(agentSky(m,now,{width:900}).sig,sky.sig);
    assert.ok(sky.H>sky.W*.4);
    assert.ok(agentSky(m,now,{width:380}).H>380);
});

test('each computer is drawn as what the inventory says it is', () => {
    const kinds = agentKinds('| **rack** | .5 | Home server |\n| **travel** | .6, 192.0.2.7 (VPN) | Laptop |\n| **disk** | .8 | Synology NAS |');
    const hosts = agentHosts('| **travel** | .6, 192.0.2.7 (VPN) | Laptop |','http://198.51.100.2:7700','rack');
    assert.equal(hosts.get('198.51.100.6'),'travel');
    assert.equal(hosts.get('192.0.2.7'),'travel');
    const sky = agentSky(agentModel([],now,60,[]),now,{width:900,kinds,names:['rack','travel','disk']});
    const kind = Object.fromEntries(sky.bodies.map(b=>[b.name,b.kind])), size = Object.fromEntries(sky.bodies.map(b=>[b.name,b.r]));
    assert.deepEqual(kind,{Phone:'phone',rack:'server',travel:'laptop',disk:'nas'});
    assert.ok(size.travel>size.Phone);
});

test('the inventory says which mark, maker and model a drawing carries', () => {
    const makes = agentMakes('| Host | IP | Role |\n|---|---|---|\n| **rack** | .5 | Ubuntu Linux, home server |\n| **web box** | .6 | Windows. Apache |\n'+
        '| **disk** | .8 | Synology DS920+, 2x1 GbE |\n| **desk** | .9 | Desktop, Win11, in a be quiet! tower |\n| Lenovo Slim | .10 | Laptop |\n| hub | .11 | Darwin |');
    assert.deepEqual(plain(makes.get('rack')),{os:'linux',maker:'',model:''});
    assert.deepEqual(plain(makes.get('web box')),{os:'windows',maker:'',model:''});
    assert.deepEqual(plain(makes.get('disk')),{os:'',maker:'Synology',model:'DS920+'});
    assert.deepEqual(plain(makes.get('desk')),{os:'windows',maker:'be quiet!',model:''});
    assert.equal(makes.get('lenovo slim').maker,'Lenovo');
    assert.equal(makes.get('hub').os,'');
    const sky = agentSky(agentModel([],now,60,[]),now,{width:900,makes,kinds:new Map([['disk','nas']]),names:['disk']});
    assert.equal(sky.bodies.find(b=>b.name==='disk').make.model,'DS920+');
});

test('every kind of computer has a drawing that fits its place on the map', () => {
    for(const kind of Object.keys(agentDevices)){
        for(const make of [{},{os:'linux',maker:'Synology',model:'DS920+'},{os:'windows',maker:'be quiet!',model:''}]){
            const parts = agentShapes(kind,make);
            assert.ok(parts.length,kind);
            for(const {v,faces} of parts){
                for(const c of v){numbers(plain(c));assert.ok(Math.hypot(...c)<36,kind+' '+c);}
                assert.ok(faces.length);
            }
        }
        if(kind!=='node')assert.ok(agentShapeKey[kind],kind+' is in the key');
    }
    assert.notDeepEqual(plain(agentShapes('server',{os:'linux'})),plain(agentShapes('server',{os:'windows'})));
});

test('the light of a running task stays round its marker, and no two fly alike', () => {
    const all = [];
    for(const seed of [.1,.5,.9])for(let ms=0;ms<60000;ms+=130){
        const at = plain(agentFirefly(seed,ms)), next = plain(agentFirefly(seed,ms+33));
        numbers(at);
        assert.ok(Math.hypot(...at)>.6&&Math.hypot(...at)<1.3,at.join(' '));
        assert.ok(Math.hypot(...at.map((n,i)=>n-next[i]))<.3,'it never jumps');
        all.push(at);
    }
    assert.ok(all.some(p=>p[2]>.5)&&all.some(p=>p[2]<-.5),'it passes in front and behind');
    assert.notDeepEqual(plain(agentFirefly(.1,5000)),plain(agentFirefly(.5,5000)));
});

test('tidying up many jots at once is not work on their projects', () => {
    const known = tags('app','site','docs','shop');
    const running = ev => agentModel(ev,now,60,[],new Map(),[],[],[],known).tasks.filter(t=>t.stage==='running').map(t=>t.name).sort();
    const write = (at,id,topic,extra={}) => event(at,'write',{id,seq:1000-at,agent:'claude',device:'desk',summary:'Edited',topic,...extra});
    assert.deepEqual(plain(running([write(60,1,'app')])),['App']);
    // Six jots within two minutes, or four projects.
    assert.deepEqual(plain(running([1,2,3,4,5,6].map(i=>write(70-i,i,i%2?'app':'site')))),[]);
    assert.deepEqual(plain(running(['app','site','docs','shop'].map((t,i)=>write(70-i,i+1,t)))),[]);
    // Six versions of one jot are work on that jot.
    assert.deepEqual(plain(running([1,2,3,4,5,6].map(i=>write(70-i,1,'app')))),['App']);
});

test('an agent is shown on the project it is on now', () => {
    const known = tags('app','site');
    const running = ev => agentModel(ev,now,60,[],new Map(),[],[],[],known).tasks.filter(t=>t.stage==='running').map(t=>t.name).sort();
    const write = (at,id,topic,agent='claude') => event(at,'write',{id,seq:1000-at,agent,device:'desk',summary:'Edited',topic});
    assert.deepEqual(plain(running([write(200,1,'app'),write(60,2,'site')])),['Site']);
    // Back on the first one within minutes: two sessions side by side.
    assert.deepEqual(plain(running([write(200,1,'app'),write(130,2,'site'),write(60,1,'app')])),['App','Site']);
    assert.deepEqual(plain(running([write(200,1,'app'),write(60,2,'site','codex')])),['App','Site']);
});

test('the gears mesh: where they meet, a tooth of one faces a gap of the other', () => {
    const svg = agentGears('Working'), [x1,y1,x2,y2] = [...svg.matchAll(/translate\(([\d.]+) ([\d.]+)\)/g)].flatMap(m=>[+m[1],+m[2]]);
    const at = Math.atan2(y2-y1,x2-x1), far = Math.hypot(x2-x1,y2-y1);
    const reach = (d,way) => Math.max(...d.split('Z')[0].slice(1).split('L').map(p=>p.split(' ').map(Number))
        .filter(([x,y])=>Math.abs(Math.atan2(Math.sin(Math.atan2(y,x)-way),Math.cos(Math.atan2(y,x)-way)))<.16).map(p=>Math.hypot(...p)),0);
    const [big,small] = [...svg.matchAll(/ d="([^"]+)"/g)].map(m=>m[1]);
    assert.ok(reach(big,at)>7,'a tooth points at the small gear');
    assert.ok(reach(small,at+Math.PI)<4,'which has a gap there');
    assert.ok(Math.abs(far-6.5-4.33)<.1,'and they are one pitch apart');
    assert.ok(!/NaN|undefined/.test(svg));
});

test('an old reply on a jot that no longer carries replied is not queued', () => {
    const ev = [event(9000,'notify',{id:12,seq:1,summary:'How replies work'}),event(8000,'reply',{id:12,seq:2,summary:'thanks'})];
    let m = agentModel(ev,now,60,[],new Map(),[],[{id:99,tags:['notify']}],[]);
    assert.equal(m.threads.find(t=>t.id===12).stage,'done');
    assert.ok(!m.inbox.some(e=>e.kind==='stuck'));
    m = agentModel(ev,now,60,[],new Map(),[],[{id:12,tags:['replied']}],[]);
    assert.equal(m.threads.find(t=>t.id===12).stage,'queued');
});

test('a linked todo that someone has worked on is passed on, not stuck', () => {
    const ev = [event(9000,'notify',{id:13,seq:1,summary:'Can agents reach me?'}),event(8000,'reply',{id:13,seq:2,summary:'build it'})];
    const filed = (now-7990*1000)*1000;
    const todo = {id:filed,tags:['todo','for:agent'],summary:'Build the dispatcher',links:[13]};
    const jots = [{id:13,tags:['notify:seen']}];
    let th = agentModel(ev,now,60,[],new Map(),[],jots,[todo]).threads.find(t=>t.id===13);
    assert.equal(th.stage,'passed');
    assert.match(th.stuck,/Nothing picks those up/);
    th = agentModel(ev,now,60,[],new Map(),[],jots,[{...todo,updated:filed+3600e6}]).threads.find(t=>t.id===13);
    assert.equal(th.stage,'passed');
    assert.equal(th.stuck,'');
    // A day after its last edit nothing is on its way any more. One nobody touched still asks for you.
    const later = todo => agentModel(ev,now+90000e3,60,[],new Map(),[],jots,[todo]).threads.find(t=>t.id===13);
    assert.equal(later({...todo,updated:filed+3600e6}).stage,'done');
    assert.match(later(todo).stuck,/Nothing picks those up/);
});

// Values from the vm have another realm's prototypes, so compare them as plain data.
const plain = v => JSON.parse(JSON.stringify(v));

test('a waiting card carries the whole question, not an excerpt', () => {
    const long = 'Four questions. '+'Which size, and why? '.repeat(40)+'Last one: ship it?';
    const model = agentModel([event(60,'notify',{id:7,seq:1,agent:'claude',summary:'Four questions. Which…'})],now,60,[
        {id:7,tags:['notify'],summary:'Title',text:long},
        {id:8,tags:['tbd'],summary:'Dentist',text:'call them\n\ntriage: needs input → Which day?'},
        {id:9,tags:['tbd'],summary:'No question line',text:'all of this'}
    ]);
    const q = id => model.inbox.find(e=>e.id===id).question;
    assert.equal(q(7),long);
    assert.equal(q(8),'Which day?');
    assert.equal(q(9),'all of this');
});

test('a read is named by its client and says what it is doing', () => {
    const model = agentModel([
        event(5,'read',{agent:'claude-code',summary:'loom_get'}),
        event(9,'write',{agent:'claude',id:3,seq:1}),
        event(12,'read',{agent:'MCP client',device:'other',summary:'loom_unknown'})
    ],now,60,[]);
    assert.equal(model.rows[0].key,model.rows[1].key);
    assert.equal(model.rows[0].summary,'Reading a jot');
    assert.equal(model.rows[2].agent,'Unnamed agent');
    assert.equal(model.rows[2].summary,'Reading Loom');
    assert.equal(agentName('loom-triage'),'Loom triage');
    assert.equal(agentLetter('Unnamed agent'),'?');
});

test('every mark and stage on the map has an entry in the key', () => {
    const drawn = agentLegend().flatMap(([,rows])=>rows);
    assert.ok(drawn.every(([mark,text])=>mark&&text));
    for(const path of Object.values(agentMarks))assert.ok(drawn.some(([mark])=>mark.includes(path)));
    assert.deepEqual(plain(agentLegendStages.flatMap(([stages])=>stages)).sort(),Object.keys(agentStageColors).sort());
    for(const [stages] of agentLegendStages)for(const s of stages)assert.equal(agentStageColors[s],agentStageColors[stages[0]]);
});

test('anything on the map can be described, and says whether it needs you', () => {
    const ev = [
        event(20,'start',{id:9,agent:'claude',device:'build',task:'r2',summary:'Rendering'}),
        event(5,'question',{agent:'codex',device:'build',task:'icon',summary:'Which size?',reply_name:'r'})
    ];
    const model = agentModel(ev,now,60,[]);
    const {hits} = agentSky(model,now,{width:900});
    const told = hits.map(h=>agentDescribe(h,now,model.inbox));
    assert.ok(told.every(d=>d.name&&(d.state||d.act)));
    assert.ok(told.every(d=>!/undefined|NaN|Nothing needed/.test(JSON.stringify(d))));
    assert.ok(told.every(d=>!d.need||d.act),'whatever needs you says what it needs');
    const by = name => told.find(d=>d.name===name);
    assert.equal(by('Claude on build').act,'');
    assert.match(by('Codex on build').act,/^Waits for your answer: Which size\?/);
    assert.match(by('You').act,/1 thing waits for your answer/);
    assert.ok(hits.some(h=>h.kind==='task'&&h.item.stage==='yours'&&h.item.from==='build'));
    assert.ok(told.some(d=>d.name==='Your phone'));
});

test('links in a message are found without the punctuation around them', () => {
    assert.deepEqual(plain(agentLinks('See https://a.example/x.html. Then (http://b.example/?q=1), ok')),[
        {text:'See '},{url:'https://a.example/x.html'},{text:'. Then ('},{url:'http://b.example/?q=1'},{text:'), ok'}]);
    assert.deepEqual(plain(agentLinks('javascript:alert(1)')),[{text:'javascript:alert(1)'}]);
    assert.deepEqual(plain(agentLinks('')),[]);
});

test('the reply box says what sending does, and takes the key from a Jot address', () => {
    assert.match(agentReplyPlan({kind:'notify',jot:{}},{url:'x',k:'y'}).text,/starts an agent/);
    const off = agentReplyPlan({kind:'notify',jot:{}},null);
    assert.ok(off.connect&&/connect it to Jot/.test(off.text));
    assert.match(agentReplyPlan({kind:'question',agent:'claude'},null).text,/Claude looks for it/);
    assert.deepEqual(plain(agentJotLink(' http://jot.example:81/?k=abc ')),{url:'http://jot.example:81',k:'abc'});
    assert.deepEqual(plain(agentJotLink('http://loom.example/m#waiting&jot=http%3A%2F%2Fjot.example&k=abc')),
        {url:'http://jot.example',k:'abc'});
    for(const bad of ['','abc','http://jot.example/','javascript:x?k=1'])assert.equal(agentJotLink(bad),null);
});

test('a jot marked for the user can be answered in place, and keeps its tags', async () => {
    assert.equal(agentReplyTarget({id:1,tags:['idea']}),'');
    assert.equal(agentReplyTarget({id:1,tags:['for:human','status:done']}),'');
    assert.equal(agentReplyTarget({id:1,tags:['for:human','notify'],text:'q'}).kind,'notify');
    assert.equal(agentReplyTarget({id:1,tags:['status:needs-input']}).kind,'ask');
    const jot = {id:1,updated:5,tags:['for:human','design'],text:'Pick one.'}, sent = [];
    await saveAgentReply(agentReplyTarget(jot),'the first',async(url,init)=>{sent.push([url,init]);return jot;});
    assert.equal(sent[1][0],'/jots/1?expect_updated=5');
    assert.deepEqual(JSON.parse(sent[1][1].body),{text:'Pick one.\n\nyou: the first',tags:['for:human','design'],editor:'user'});
});

const tags = (...names) => agentKnownTags(names.map((tag,i)=>({tag,count:1,first:100+i})));

test('a jot belongs to the project its title mentions, and each project keeps its color', () => {
    const known = tags('app','photo-tool','site','todo','type:project');
    assert.deepEqual([...known.keys()],['app','photo-tool','site']);
    assert.equal(agentTopic({name:'photo-tool-monitors',tags:['app','photo-tool','todo']},known),'photo-tool');
    assert.equal(agentTopic({summary:'Photo-tool: crash on start',topic:'app'},known),'photo-tool');
    assert.equal(agentTopic({summary:'Crash on start',topic:'app'},known),'app');
    assert.equal(agentTopic({tags:['todo','for:agent']},known),'');
    assert.equal(agentTopic({summary:'A note for myPhotos',tags:['app']},tags('app','myphotos')),'myphotos');
    assert.equal(agentTopic({summary:'A note for the Site',tags:['app']},known),'app');
    const later = tags('app','photo-tool','site','newer');
    assert.equal(agentLook('site',known).color,agentLook('site',later).color);
    assert.notEqual(agentLook('site',known).color,agentLook('app',known).color);
    assert.equal(new Set(agentTaskColors).size,agentTaskColors.length);
    for(const t of known.keys())assert.ok(agentTaskIcons[agentLook(t,known).icon]);
});

test('a project waits on you and is worked on elsewhere at the same time', () => {
    const known = tags('app','site');
    const ev = [
        event(60,'notify',{id:9,seq:1,agent:'claude',device:'build',summary:'Which size?',topic:'app'}),
        event(20,'write',{id:12,seq:2,agent:'claude',device:'laptop',summary:'App builds',topic:'app'}),
        event(5000,'write',{id:13,seq:3,agent:'claude',device:'laptop',summary:'Site is up',topic:'site'}),
        event(6000,'write',{id:14,seq:4,agent:'claude',device:'build',summary:'Site draft',topic:'site'})
    ];
    const jots = [{id:9,tags:['notify','app'],summary:'App icon',text:'claude: Which size?'}];
    const m = agentModel(ev,now,60,jots,new Map(),[],jots,[],known);
    const app = m.tasks.filter(p=>p.tag==='app').map(p=>[p.place,p.stage,p.from]);
    assert.deepEqual(plain(app).sort(),[['You','yours','build'],['laptop','running','']]);
    assert.equal(m.tasks.find(p=>p.tag==='app').name,'App');
    assert.deepEqual(plain(m.tasks.filter(p=>p.tag==='site').map(p=>[p.place,p.stage])),[['laptop','done']]);
    const sky = agentSky(m,now,{width:900});
    const color = agentLook('app',known).color;
    const legs = sky.legs.filter(l=>l.family==='app'&&!l.past);
    assert.deepEqual(plain(legs.map(l=>[l.a.name,l.b.name,l.color])).sort(),[['You','laptop',color],['build','Phone',color]].sort());
    assert.equal(sky.bodies.find(b=>b.name==='laptop').shown[0].color,color);
    // Quiet work keeps the route it took between the two computers.
    assert.deepEqual(plain(sky.legs.filter(l=>l.family==='site').map(l=>[l.a.name,l.b.name,l.past])),[['build','laptop',true]]);
    assert.deepEqual([...sky.places.get('app')].sort(),['You','laptop']);
});

test('a project flies while queued, and travels once when it changes hands', () => {
    const jots = [{id:9,tags:['replied','app'],summary:'App icon'}];
    const ev = [
        event(300,'notify',{id:9,seq:1,agent:'claude',device:'build',summary:'Which size?'}),
        event(10,'reply',{id:9,seq:2,agent:'user',device:'',summary:'Large'})
    ];
    const queued = agentModel(ev,now,60,[],new Map(),[],jots,[]);
    assert.equal(queued.tasks[0].stage,'queued');
    const sky = agentSky(queued,now,{width:900}), [token] = sky.tokens;
    assert.ok(token.flying);
    assert.notDeepEqual(plain(agentTokenAt(token,1000)),plain(agentTokenAt(token,4000)));
    ev.push(event(5,'start',{id:9,agent:'claude',device:'build',task:'r'}));
    const running = agentModel(ev,now,60,[],new Map(),[],[{...jots[0],tags:['agent:working','app']}],[]);
    assert.ok(agentSky(running,now,{width:900,was:sky.places}).tokens[0].once.length);
    assert.ok(!agentSky(running,now,{width:900}).tokens[0].once);
});

test('the project list has one row per project, the ones that need you first', () => {
    const known = tags('app','site','docs');
    const ev = [
        event(60,'notify',{id:9,seq:1,agent:'claude',device:'build',summary:'Which size?',topic:'app'}),
        event(20,'write',{id:12,seq:2,agent:'claude',device:'laptop',summary:'App builds',topic:'app'}),
        event(5000,'write',{id:13,seq:3,agent:'claude',device:'laptop',summary:'Site is up',topic:'site'}),
        event(10,'write',{id:14,seq:4,agent:'codex',device:'build',summary:'Docs draft',topic:'docs'})
    ];
    const jots = [{id:9,tags:['notify','app'],summary:'App icon',text:'claude: Which size?'}];
    const rows = agentFleet(agentModel(ev,now,60,jots,new Map(),[],jots,[],known).tasks);
    // Work shows as gears, and a quiet project as its name alone.
    assert.deepEqual(plain(rows.map(r=>[r.name,r.lines.map(l=>l.text),r.busy])),
        [['App',['Needs you'],true],['Docs',[],true],['Site',[],false]]);
    assert.ok(rows.every(r=>r.look.color&&r.lines.every(l=>l.color)));
});

test('a message you have read waits for nobody', () => {
    const ev = [event(900,'notify',{id:9,seq:1,agent:'claude',device:'build',summary:'Replied as requested'})];
    const stage = (tags,later=0) => agentModel(ev,now+later,60,[],new Map(),[],[{id:9,tags,summary:'Set up'}],[]).threads[0].stage;
    assert.equal(stage(['notify:seen','todo']),'done');
    assert.equal(stage(['notify:seen','todo','status:done']),'done');
    assert.equal(stage(['notify:seen','for:human']),'done');
});

test('whatever says it needs you can be answered', () => {
    const known = tags('app','site');
    const ev = [event(900,'notify',{id:9,seq:1,agent:'claude',device:'build',summary:'Try it',topic:'app'}),
        event(800,'notify',{id:10,seq:2,agent:'claude',device:'build',summary:'Which one?',topic:'site'})];
    const jots = [{id:9,tags:['notify:seen','app'],text:'claude: Try it'},{id:10,tags:['notify','site'],text:'claude: Which one?'}];
    for(const loaded of [jots,[jots[1]],[]]){
        const pending = loaded.filter(j=>j.tags.includes('notify'));
        const model = agentModel(ev,now,60,pending,new Map(),[],loaded,[],known);
        for(const p of model.tasks)assert.equal(p.stage==='yours',agentAsks(p,model.inbox).length>0,p.name+' with '+loaded.length+' jots');
    }
});

test('to-dos left for you are apart from what waits, and can be closed', async () => {
    const owed = [{id:1,tags:['todo','for:human','app'],summary:'Pick a name'},{id:2,tags:['for:human'],summary:'Notes'},
        {id:3,tags:['todo','for:human','notify'],summary:'Asked'},{id:4,tags:['todo','for:human','agent:working'],summary:'Held'}];
    const model = agentModel([],now,60,[owed[2]],new Map(),[],[],[],tags('app'),owed);
    assert.deepEqual(plain(model.decisions.map(d=>[d.id,d.tag])),[[1,'app']]);
    assert.deepEqual(plain(model.inbox.map(e=>e.id)),[3]);
    assert.match(agentDescribe({kind:'you'},now,model.inbox,model.decisions).state,/1 decision when you have time/);
    const sent = [], request = async (url,o) => sent.push([url,JSON.parse(o.body).tags]);
    await closeAgentItem({id:1,jot:owed[0]},request);
    await closeAgentItem({id:3,jot:{id:3,updated:8,tags:['todo','notify']}},request);
    assert.deepEqual(sent,[['/jots/1?expect_updated=1',['todo','for:human','app','status:done']],
        ['/jots/3?expect_updated=8',['todo','notify:seen','status:done']]]);
});

test('a to-do says what it wants next', () => {
    assert.equal(agentNextStep('History here.\n\nNext: try the build, then say push.\n- more'),'try the build, then say push.');
    assert.equal(agentNextStep('Intro\n\n## Open questions\n1. Which?\n2. When?\n\n## Log\nold'),'1. Which?\n2. When?');
    assert.equal(agentNextStep('Rename the icons.\nAll of them.\n\nDetails'),'Rename the icons.\nAll of them.');
    assert.equal(agentNextStep('Next week it ships.'),'Next week it ships.');
    assert.equal(agentNextStep(''),'');
    assert.ok(agentNextStep('x'.repeat(2000)).length<=420);
});

test('network gear is drawn only when asked for, and problems show on what is', () => {
    const kinds = new Map([['gate','router'],['store','nas'],['build','server']]), names = ['gate','store','build'];
    const feed = {generated:now/1000,interval_s:600,checks:[{host:'nas',name:'Files',ok:false,detail:'timeout'},{host:'build',name:'Site',ok:true,link:'https://a.example'}],
        storage:[{host:'build',mount:'/',size:1e12,used:.95e12}],backups:[{host:'build',name:'Nightly',ok:true,last:now/1000-10*86400,every_h:24}],hosts:{build:{at:now/1000,uptime_s:7200}}};
    const health = agentHealth(feed,names,kinds,now);
    assert.deepEqual(plain(health.get('store').problems),['Files is down (timeout)']);
    assert.deepEqual(plain(health.get('build').problems),['/ is 95% full','Nightly is overdue']);
    const sky = show => agentSky(agentModel([],now,60,[]),now,{width:900,kinds,names,health,show});
    const drawn = show => plain(sky(show).bodies.map(b=>b.key)).filter(k=>names.includes(k)).sort();
    assert.deepEqual(drawn({}),['build','store']);
    assert.deepEqual(drawn({gate:true,store:false}),['build','gate']);
    assert.equal(sky({}).all.length,3);
    assert.notEqual(sky({}).sig,agentSky(agentModel([],now,60,[]),now,{width:900,kinds,names}).sig);
    assert.ok(agentHealth({...feed,generated:1},names,kinds,now).stale>0);
    assert.equal(agentHealth(null,names,kinds,now).size,0);
    assert.equal(agentFeedUrl('a\n- **Status feed:** https://x.example/feed.html\nb'),'https://x.example/feed.html');
    assert.equal(agentFeedUrl('nothing'),'');
});

test('any number of computers stays inside the map from every side', () => {
    for(const [width,height] of [[360],[900],[1500],[1900,430],[700,1100]])for(let n=1;n<9;n++){
        const ev = Array.from({length:n},(_,i)=>event(20+i,'start',{agent:'claude',device:'pc'+i,task:'t'+i,project:'job'+i,summary:'Busy'}));
        const sky = agentSky(agentModel(ev,now,60,[]),now,{width,height});
        if(height)assert.equal(sky.H,height);
        assert.ok(sky.bodies.length>Math.min(n,7));
        for(let yaw=0;yaw<6.3;yaw+=.4)for(const pitch of [.12,.5,1.35])for(const {b,x,y,s} of shown(sky,yaw,pitch))
            assert.ok(x-b.r*s>=0&&x+b.r*s<=sky.W&&y-b.r*s>=0&&y+b.r*s<=sky.H,[width,n,yaw,pitch,b.name,x,y].join(' '));
    }
});

test('zooming keeps what is under the pointer there, and zooming out ends at the natural view', () => {
    const sky = agentSky(agentModel([event(20,'start',{agent:'claude',device:'pc',task:'t',summary:'Busy'})],now,60,[]),now,{width:900,height:600});
    const all = [sky.you,...sky.bodies], home = () => agentFrame(all,.35,.5,sky.W,sky.H), near = (a,b,why) => assert.ok(Math.abs(a-b)<1e-6,why+' '+a+' '+b);
    const b = sky.bodies.at(-1), p = agentProject(home(),b.x,b.y,b.z);
    let lens = null, cam = home();
    for(let i=0;i<5;i++){
        lens = agentZoom(lens,cam,home(),p.x+3,p.y-2,1.3,p.near);cam = agentHold(home(),lens);
        const q = agentProject(cam,...lens.at);
        near(q.x,p.x+3,'x');near(q.y,p.y-2,'y');
    }
    near(cam.zoom,home().zoom*1.3**5,'zoom');
    const seen = agentProject(cam,b.x,b.y,b.z);
    assert.ok(Math.hypot(seen.x-p.x,seen.y-p.y)<15,'the body stays by the pointer');
    // Turning goes round the point that is held.
    const turned = agentHold(agentFrame(all,1.4,.5,sky.W,sky.H),lens);
    near(agentProject(turned,...lens.at).x,lens.x,'turned');
    // Out again with the pointer somewhere else: no jump at the end.
    let left = 1e9;
    while(lens){
        const s = agentProject(cam,0,0,0), h = agentProject(home(),0,0,0);
        left = Math.hypot(s.x-h.x,s.y-h.y);
        lens = agentZoom(lens,cam,home(),700,80,.9,0);cam = agentHold(home(),lens);
    }
    assert.ok(left<60,'the last step moves the centre by '+left);
    assert.equal(agentZoom({k:8,x:0,y:0,at:[0,0,0]},home(),home(),10,10,2,0).k,8);
});

test('turning the map to a project sets its stops apart and closes in on them', () => {
    const known = tags('app');
    const ev = ['one','two','three','four','five','six'].map((device,i)=>event(3000-i*400,'write',{id:20+i,seq:i+1,agent:'claude',device,summary:i<3?'App step':'Step',topic:i<3?'app':''}));
    const sky = agentSky(agentModel(ev,now,60,[],new Map(),[],[],[],known),now,{width:900});
    const stops = agentRelated(sky,{family:'app'}), all = [sky.you,...sky.bodies];
    assert.deepEqual(plain(stops.map(b=>b.name)).sort(),['one','three','two']);
    const gap = c => {
        const at = stops.map(b=>agentProject(c,b.x,b.y,b.z));
        return Math.min(...at.flatMap((p,i)=>at.slice(0,i).map(q=>Math.hypot(p.x-q.x,p.y-q.y))));
    };
    const c = agentAim(stops,all,{yaw:0,pitch:.5},sky.W,sky.H,{most:2.4});
    assert.ok(gap(c)>120,'stops are '+gap(c)+' apart');
    assert.ok(c.zoom>=agentFrame(all,c.yaw,.5,sky.W,sky.H).zoom);
    // A computer brings along whatever its routes lead to, and one with none at least shows you.
    assert.ok(agentRelated(sky,{body:'two'}).length===3);
    assert.deepEqual(plain(agentRelated(sky,{body:'six'}).map(b=>b.name)).sort(),['You','six']);
});

test('a to-do ticked in a page does not put its last editor on the map', () => {
    const m = agentModel([event(5,'done',{id:7,seq:1,agent:'codex',device:'proxy',topic:'app',summary:'Fix it'})],now,60,[]);
    assert.equal(m.fleet.length,0);
    assert.equal(m.tasks.length,0);
});

test('a time says only as much as its age makes useful', () => {
    const s = 1000, m = 60*s, h = 60*m, d = 24*h;
    for(const [ms,text] of [[0,'0ms'],[999,'999ms'],[8*s,'8s'],[2*m+5*s,'2m 5s'],[4*m+59*s,'4m 59s'],[5*m+40*s,'5m'],[59*m+59*s,'59m'],
        [h,'1h'],[h+4*m,'1h 4m'],[4*h+59*m,'4h 59m'],[5*h+59*m,'5h'],[23*h+59*m,'23h'],[d+20*h,'1d'],[400*d,'400d']])assert.equal(agentDuration(ms),text);
    assert.equal(agentAge(now,now-90*s),'1m 30s ago');
    assert.equal(agentAge(now,now),'now');
});

test('a jot in a list is a short title with its dates apart', () => {
    const at = new Date('2026-05-04T10:00').getTime();
    const brief = (text,project) => {const {title,chips} = agentBrief(text,project,at);return [title,...chips];};
    assert.deepEqual(plain(brief('app: pick a name (merged, not pushed)','app')),['Pick a name']);
    assert.deepEqual(plain(brief('App','app')),['App']);
    assert.deepEqual(plain(brief('application form','app')),['Application form']);
    assert.deepEqual(plain(brief('photoTool keeps its capitals','app')),['photoTool keeps its capitals']);
    assert.deepEqual(plain(brief('Send the form by May 9th; the old one expired')),['Send the form','May 9']);
    assert.deepEqual(plain(brief('Review from 2025-12-02')),['Review','Dec 2, 2025']);
    assert.ok(brief('word '.repeat(60))[0].length<=73);
    assert.equal(agentBrief('a  long\ntitle').full,'a long title');
    const due = (...tags) => {const x = agentDue(tags,at);return x&&[x.text,x.late];};
    assert.equal(due('todo'),null);
    assert.equal(due('due:nonsense'),null);
    assert.deepEqual(plain([due('due:2026-05-04'),due('due:2026-05-04t15:30'),due('due:2026-05-01'),due('due:2026-05-10')]),
        [['Due today',true],['Due in 5h',true],['Overdue 2d',true],['Due in 6d',false]]);
    assert.deepEqual(plain([due('due:2026-08-15'),due('due:2027-08-15t09:00')]),[['Due Aug 15',false],['Due Aug 15, 2027',false]]);
});

test('decisions for you are grouped by project, each with its icon', () => {
    const jot = (id,summary,...more) => ({id,tags:['todo','for:human',...more],summary});
    const owed = [jot(1,'Pick a name','app'),jot(2,'Pick a size','app'),jot(3,'Which one?')];
    const ev = [event(20,'write',{id:12,seq:2,agent:'claude',device:'laptop',summary:'Site is up',topic:'site'})];
    const model = agentModel(ev,now,60,[],new Map(),[],[],[],tags('app','site'),owed);
    assert.deepEqual(plain(model.piles.map(g=>[g.name,g.list.length,g.look.icon in agentTaskIcons])),[['App',2,true],['Other',1,true]]);
    assert.equal(model.piles[1].look.icon,'ask');
    const rows = agentFleet(model.tasks,model.piles);
    assert.deepEqual(plain(rows.map(r=>[r.name,r.lines.map(l=>l.text),r.rank===4])),[['Site',[],false],['App',['2 decisions'],true],['Other',['1 decision'],true]]);
    const sky = agentSky(model,now,{width:900,height:600});
    assert.deepEqual(plain(sky.hits.filter(h=>h.kind==='pile').map(h=>agentDescribe(h,now,model.inbox,model.decisions).state)),
        ['2 decisions when you have time','1 decision when you have time']);
    // They stand apart from each other and from the phone.
    const at = [...sky.piles.map(g=>g.at),[sky.bodies[0].x,sky.bodies[0].y,sky.bodies[0].z]];
    at.forEach((p,i)=>at.slice(0,i).forEach(q=>assert.ok(Math.hypot(p[0]-q[0],p[2]-q[2])>30)));
});

test('zooming out goes past the natural view until everything is small, and back without a jump', () => {
    const sky = agentSky(agentModel([event(20,'start',{agent:'claude',device:'pc',task:'t',summary:'Busy'})],now,60,[]),now,{width:900,height:600});
    const all = [sky.you,...sky.bodies], home = agentFrame(all,.35,.5,sky.W,sky.H), far = agentFar(sky,home,{right:0});
    assert.ok(far.k<=.5&&far.k>.1);
    let lens = null, cam = home;
    const step = by => {
        const a = agentProject(cam,0,0,0);
        lens = agentZoom(lens,cam,home,700,80,by,0,far);cam = lens?agentHold(home,lens):home;
        const b = agentProject(cam,0,0,0);
        assert.ok(Math.hypot(a.x-b.x,a.y-b.y)<60);
    };
    for(let i=0;i<20;i++)step(.9);
    assert.equal(lens.k,far.k);
    for(const b of all){const p = agentProject(cam,b.x,b.y,b.z);assert.ok(p.x>0&&p.x<sky.W&&p.y>0&&p.y<sky.H);}
    for(let i=0;i<20&&lens;i++)step(1.1);
    assert.equal(lens,null);
});

test('the network view hangs everything on the router, with speeds from the feed or the inventory', () => {
    const inventory = '| Host | IP | Role |\n|---|---|---|\n| **gate** | .1 | Router |\n| **pc** | .2 | Desktop. 10 GbE |\n| **box** | .3 | Linux server, 2x1 GbE |\n'+
        '| **book** | .4 | Laptop |\n| **mesh** | .5 | Mesh satellite |\n| **far mesh** | .6 | Mesh satellite, 2.5 GbE |\n| **thing** | .7 | Gadget |';
    const names = [...agentHosts(inventory,'http://10.0.0.9:1','box',[]).values()];
    const feed = {checks:[],network:{internet:{down:1234,up:56,ping:7.6,at:now/1000-3600}},hosts:{box:{link:{mbps:2500,wired:true}}}};
    const sky = net => agentSky(agentModel([event(20,'start',{agent:'claude',device:'pc',task:'t',summary:'Busy'})],now,60,[]),now,{width:1200,height:800,kinds:agentKinds(inventory),names,net});
    const s = sky(agentNetwork(feed,inventory,now)), link = name => s.links.find(l=>l.b.name===name);
    assert.equal(s.you.name,'gate');
    assert.deepEqual([s.you.x,s.you.y,s.you.z],[0,0,0]);
    assert.ok(s.links.every(l=>l.a===s.you)&&!s.tokens.length&&!s.piles.length);
    assert.deepEqual(plain(['pc','box','book','mesh','far mesh','thing'].map(n=>[link(n).wired,link(n).lines.join()])),
        [[true,'10 Gb/s'],[true,'2.5 Gb/s'],[false,'Wi-Fi'],[false,'mesh'],[true,'2.5 Gb/s'],[null,'']]);
    assert.deepEqual(plain(link('The internet').lines),['1.2 Gb/s down','56 Mb/s up','8 ms']);
    assert.match(agentDescribe({kind:'station',item:link('The internet').b},now,[]).state,/measured 1h ago/);
    // Without a feed nothing is made up.
    const blank = sky(agentNetwork(null,inventory,now)).links;
    assert.deepEqual(plain(blank.find(l=>l.b.kind==='internet').lines),['not measured yet']);
    assert.equal(blank.find(l=>l.b.name==='box').lines[0],'2 x 1 Gb/s');
    assert.ok(!sky(null).links.length&&sky(null).you.you);
});
