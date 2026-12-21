R"AGENTS(
/* Keep the map on a dark ground across palettes so additive light stays legible. */
#list:has(.ag){background:#080d18;padding:20px 24px 48px}
#side{overflow-y:auto}
.ag{--edge:#243148;--muted:#9daec7;--mint:#58f2c8;--gold:#ffc575;--cyan:#6adfff;
  font:14px/1.45 Geist,var(--sans);color:#f2f6ff;container-type:inline-size;
  --fixed:"Geist Mono",var(--mono);font-variant-numeric:tabular-nums}
.ag *{box-sizing:border-box}
.ag [hidden]{display:none!important}
.ag button,.ag select{appearance:none;border:1px solid var(--edge);background:#121c2e;
  color:#c7d6ec;border-radius:7px;padding:7px 11px;font:500 12px Geist,var(--sans);
  cursor:pointer;display:inline-flex;gap:7px;align-items:center;text-align:left;min-width:0}
.ag button:hover,.ag select:hover,.ag button[aria-pressed=true]{background:#1c2a42;color:white;border-color:#516888}
.ag :focus-visible{outline:2px solid var(--cyan);outline-offset:2px}
.ag svg{width:16px;height:16px;flex:none}
.ag .row-a{display:flex;align-items:center;gap:10px;min-width:0}
.ag .grow-a{flex:1;min-width:0}
.ag .cut-a{overflow:hidden;white-space:nowrap;text-overflow:ellipsis;min-width:0}
.ag .mono-a{font:11px var(--fixed);color:var(--muted)}
.ag .bar-a{margin:0 0 17px;flex-wrap:wrap;gap:8px}
.ag h1,.ag h2{color:inherit;margin:0;letter-spacing:-.035em;line-height:1.2}
.ag h1{font-size:25px;font-weight:600;margin-right:6px}
.ag h2{font-size:15px;font-weight:600;letter-spacing:-.01em}
.ag .mode-a{display:flex;align-items:center;gap:7px;font:500 11px var(--fixed);color:var(--mint);
  text-transform:uppercase;letter-spacing:.09em}
.ag .mode-a.warn-a{color:var(--gold)}
.ag .dot-a,.ag .mode-a:before{content:"";display:inline-block;flex:none;width:6px;height:6px;border-radius:50%;
  background:currentColor;box-shadow:0 0 9px currentColor}
.ag .board-a{display:grid;grid-template-columns:minmax(0,1fr) clamp(302px,32%,470px);gap:14px}
.ag .box-a{background:#0e1626;border:1px solid var(--edge);border-radius:14px;overflow:hidden;min-width:0}
.ag .cap-a{padding:15px 17px;flex-wrap:wrap;min-height:48px}
.ag .cap-a>svg{color:#91b4e6}
.ag .map-a{position:relative;display:flex;flex-direction:column;min-height:448px;height:clamp(492px,56vh,640px);
  background:radial-gradient(ellipse at center,#14274c55,transparent 72%),radial-gradient(#668ed21e .85px,transparent 1px) 0 0/16px 16px,#0b1323}
.ag .space-a{flex:1;position:relative;min-height:0}
.ag canvas{position:absolute;inset:0;height:100%;width:100%;pointer-events:none}
.ag .hub-a{position:absolute;left:50%;top:50%;transform:translate(-50%,-50%);text-align:center;
  font:600 clamp(11px,1.25cqw,17px) var(--fixed);letter-spacing:.18em;padding-left:.18em;
  text-shadow:0 0 8px #5edbff;pointer-events:none}
.ag .stack-a{position:absolute;top:0;bottom:0;width:31%;display:flex;flex-direction:column;gap:14px;justify-content:space-evenly}
.ag .left-a{left:2.4%}
.ag .right-a{right:2.4%}
.ag .node-a{min-height:0;overflow:auto;scrollbar-width:thin;scrollbar-color:#384e70 transparent;
  background:linear-gradient(115deg,color-mix(in srgb,var(--c) 8%,#10192b),#0f192b);
  border:1px solid color-mix(in srgb,var(--c) 32%,#18263c);border-radius:11px;box-shadow:0 6px 19px #02081760}
.ag .node-a .row-a{gap:7px}
.ag .machine-a{padding:10px 12px;font-size:16px;line-height:1.2;color:#f1f7ff}
.ag .machine-a svg{color:var(--c);height:18px;width:18px}
.ag .worker-a{display:block;border:none;border-radius:0;background:#050e1d45;border-top:1px solid #ffffff13;
  width:100%;padding:10px 12px 9px;color:#d9e4f2;position:relative}
.ag .worker-a:hover,.ag .worker-a[aria-pressed=true]{background:#ffffff0b;box-shadow:inset 3px 0 var(--c)}
.ag .worker-title-a{color:var(--c);font-size:13px}
.ag .worker-title-a b{font-weight:600}
.ag .worker-title-a .age-a{color:#b2c3db;font:10px var(--fixed)}
.ag .device-a{font:11px var(--fixed);margin-top:1px;color:#adbed7;display:block}
.ag .task-a{display:block;font-size:12px;line-height:1.5;margin-top:5px}
.ag .project-a{color:var(--c)}
.ag .state-a{display:block;font:10px var(--fixed);color:#aebed3;margin-top:5px}
.ag .running-a .state-a{color:var(--mint)}
.ag .running-a .dot-a{animation:a-breathe 2.2s ease-in-out infinite}
.ag .running-a:after{content:"";position:absolute;bottom:0;left:13%;right:13%;height:1px;
  background:linear-gradient(90deg,transparent,var(--c),transparent);box-shadow:0 0 10px var(--c)}
@keyframes a-breathe{50%{opacity:.4;box-shadow:0 0 2px}}
.ag .foot-a{padding:11px 16px;flex-wrap:wrap;min-height:48px;border-top:1px solid #24314899;background:#0e162680}
.ag .foot-a b{color:#eef6ff;font-weight:500}
.ag .foot-a select{max-width:48%;padding:5px 9px;appearance:auto}
.ag .history-a{margin-top:14px}
.ag .inbox-a{display:flex;flex-direction:column;min-height:0;height:clamp(492px,56vh,640px);
  background:linear-gradient(148deg,#211e28,#111a2c 62%);border-color:#4a3b37}
.ag .inbox-a .cap-a{border-bottom:1px solid #ffc57527;padding:17px}
.ag .inbox-a h2{font-size:19px}
.ag .inbox-a .cap-a>svg,.ag .inbox-a .count-a{color:var(--gold)}
.ag .inbox-a .count-a{background:#ffb74c19}
.ag .reply-status-a:not(:empty){padding:8px 15px;color:var(--mint);font-size:13px}
.ag .request-a{padding:16px 17px;border-bottom:1px solid #ffffff14;overflow-wrap:anywhere}
.ag .request-a b{color:var(--gold);font-size:13px;font-weight:550}
.ag .request-a .question-a{font-size:15px;margin:6px 0 8px;color:#fff;white-space:pre-line}
.ag .request-a .mono-a{line-height:1.5}
.ag .actions-a,.ag .composer-a{margin-top:10px}
.ag .request-a button{padding:6px 12px;background:transparent;border-color:#67769477}
.ag .request-a button:hover{background:#28374e}
.ag .request-a .answer-a{background:#ffc886;color:#211b17;font-weight:600;border-color:transparent}
.ag .request-a .answer-a:hover{background:#ffdbad}
.ag .request-a button:disabled{opacity:.5;cursor:default}
.ag .composer-a textarea{resize:vertical;background:#080e1c;color:white;border-radius:8px;
  font:14px/1.4 Geist,var(--sans);padding:9px 11px;border:1px solid #475675;width:100%}
.ag .composer-a .mono-a{margin:4px 0 11px}
.ag .inbox-a .empty-a{padding:20px}
.ag .fyi-head-a{padding:12px 17px 6px;color:var(--muted);font-size:12px;letter-spacing:.04em;
  border-bottom:1px solid #ffffff14}
.ag .request-a.fyi-a b{color:var(--muted)}
.ag .request-a.fyi-a .question-a{color:#c9d2e3;font-size:14px}
.ag .tasks-a{margin-top:14px;background:linear-gradient(150deg,#1a1730,#0f1a2c 60%)}
.ag .tasks-a .cap-a{border-bottom:1px solid #b497ff2a}
.ag .tasks-a .cap-a>svg{color:var(--violet,#b497ff)}
.ag .tasks-a .list-a{display:grid;grid-template-columns:repeat(auto-fill,minmax(310px,1fr));gap:10px;padding:12px}
.ag .tasks-a .empty-a{padding:8px}
.ag .task-a{padding:12px 14px;border:1px solid #2c3a55;border-radius:10px;background:#0b1222b3;overflow-wrap:anywhere}
.ag .task-a b{font-size:14px;font-weight:550;color:#eef3ff}
.ag .task-a>button{margin-top:9px;padding:5px 11px;background:transparent;border-color:#67769477}
.ag .task-a.closed-a{opacity:.55}
.ag .stuck-a{box-shadow:inset 3px 0 0 #ff6b81}
.ag .stage-a{flex:none;font-size:11px;padding:2px 7px;border-radius:5px;background:#ffffff12;color:#cfd8ea}
.ag .stage-running-a,.ag .stage-handoff-a{background:#50e6b222;color:var(--mint,#50e6b2)}
.ag .stage-queued-a,.ag .stage-passed-a{background:#7eabff22;color:#9cc0ff}
.ag .stage-yours-a,.ag .stage-read-a{background:#ffb74c22;color:var(--gold)}
.ag .stage-saved-a,.ag .stage-stalled-a,.ag .stage-failed-a{background:#ff6b8126;color:#ff9aaa}
.ag .said-a{font-size:13px;color:#c9d2e3;margin-top:5px}
.ag .reason-a{font-size:13px;color:#ffb3bf;margin-top:6px}
.ag .trail-a{font-size:11.5px;color:var(--muted);margin-top:7px}
.ag.inbox-only-a .tasks-a .list-a{grid-template-columns:1fr;padding:10px}
.ag.inbox-only-a .bar-a,.ag.inbox-only-a .map-a,.ag.inbox-only-a .history-a,.ag.inbox-only-a .hint-a{display:none}
.ag.inbox-only-a .board-a{grid-template-columns:1fr}
.ag.inbox-only-a .inbox-a{height:auto}
.ag.inbox-only-a textarea{font-size:16px}
.ag .count-a{font:12px var(--fixed);border-radius:5px;padding:2px 7px;background:#ffffff0b}
.ag .stream-a{height:332px;display:flex;flex-direction:column}
.ag .scroll-a{overflow:auto;scrollbar-width:thin;scrollbar-color:#31405c transparent}
.ag .event-a{width:100%;display:block;background:none;border:0;border-radius:0;border-top:1px solid #202d43;
  padding:11px 15px;color:#e4ebf8;font-size:12px}
.ag .event-a:hover{background:#172239}
.ag .event-a .row-a{gap:7px}
.ag .event-a .dot-a{color:var(--c)}
.ag .age-a{flex:none}
.ag .event-a strong{color:var(--c);font-weight:550}
.ag .event-a .summary-a{display:block;color:#d2def0;margin:5px 0;line-height:1.4}
.ag .empty-a{color:var(--muted);font-size:13px;padding:4px 17px 18px;line-height:1.6}
.ag .no-a{position:absolute;top:80%;width:100%;text-align:center;color:var(--muted);padding:0 12px}
.ag .detail-a{padding:13px 16px;margin-top:14px;border-left:3px solid var(--c);flex-wrap:wrap}
.ag .detail-a .grow-a{min-width:190px;overflow-wrap:anywhere}
.ag .detail-a .mono-a{margin-top:4px;line-height:1.6}
.ag .time-a{padding-bottom:12px}
.ag .ranges-a{display:flex;gap:3px}
.ag .ranges-a button{padding:4px 9px;background:none;border-color:transparent;color:var(--muted)}
.ag .ranges-a button[aria-pressed=true]{color:#abebff;background:#143149;border-color:#265473}
.ag .lanes-a{padding:0 26px 0 17px;max-height:290px;overflow:auto;scrollbar-width:thin}
.ag .lane-a{display:grid;grid-template-columns:clamp(128px,16cqw,215px) minmax(0,1fr);align-items:center}
.ag .lane-a>button{border:none;padding:6px 10px 6px 0;background:none;color:#e4edff}
.ag .lane-a>button:hover{color:var(--c)}
.ag .lane-a .plot-a{position:relative;height:100%;min-height:33px;background:linear-gradient(90deg,#27344d 1px,transparent 1px) 0 0/16.66667% 100%;
  border-bottom:1px solid #1b283d;border-right:1px solid #6aeedf}
.ag .plot-a .mark-a{position:absolute;top:50%;transform:translate(-50%,-50%);padding:0;border:0;
  background:var(--c);width:5px;height:12px;border-radius:3px;box-shadow:0 0 7px color-mix(in srgb,var(--c) 38%,transparent)}
.ag .plot-a .mark-a:hover,.ag .plot-a .mark-a:focus{height:22px;z-index:2;background:white}
.ag .plot-a .band-a{position:absolute;top:calc(50% - 4px);height:8px;background:var(--c);opacity:.4;border-radius:4px}
.ag .ruler-a{display:flex;justify-content:space-between;margin-bottom:7px}
.ag .ruler-a span{width:0;display:flex;justify-content:center}
.ag .ruler-a span:last-child{color:var(--mint)}
.ag .hint-a{margin-top:11px;color:var(--muted);font-size:12px}
.ag .hint-a summary{cursor:pointer}
.ag .hint-a p{max-width:95ch}
.ag .error-a{color:var(--gold);margin-bottom:10px}
@container(max-width:1060px){
  .ag .worker-a,.ag .machine-a{padding:8px}
  .ag .machine-a{font-size:14px}
  .ag .node-a .row-a{gap:5px}
  .ag .device-a,.ag .state-a{font-size:10px}
  .ag .cap-a{padding:12px}
  .ag .lane-a{grid-template-columns:118px minmax(0,1fr)}
  .ag .ruler-a span:nth-child(even){display:none}
}
@container(max-width:850px){
  .ag .board-a{grid-template-columns:minmax(0,1fr)}
  .ag .inbox-a{height:auto;max-height:500px;order:-1}
  .ag.inbox-only-a .inbox-a{max-height:none}
  .ag .clock-a{display:none}
  .ag .composer-a textarea{font-size:16px}
}
@container(max-width:570px){
  .ag .stream-a{height:325px}
  .ag .map-a{height:605px}
  .ag .stack-a{width:36%;gap:8px}
  .ag .machine-a svg,.ag .worker-a .dot-a{display:none}
  .ag .worker-title-a{display:block}
  .ag .worker-title-a b,.ag .worker-title-a .age-a{display:block}
  .ag .task-a{white-space:normal;display:-webkit-box;-webkit-line-clamp:2;-webkit-box-orient:vertical;overflow-wrap:anywhere}
  .ag .hub-a{font-size:2.7cqw}
  .ag .foot-a select{max-width:64%}
  .ag .bar-a button{padding:7px 8px}
  .ag .lane-a{grid-template-columns:83px minmax(0,1fr)}
  .ag .lane-a>button{gap:4px}
  .ag .bar-a .grow-a{flex-basis:100%}
  .ag h1{font-size:21px}
  .ag .ranges-a{width:100%}
}
@media(max-width:760px){
  #shell:has(.ag) #side{width:50px;padding:12px 4px}
  #shell:has(.ag) #side>:not(nav){display:none}
  #shell:has(.ag) nav button{font-size:0;gap:0;justify-content:center}
  #shell:has(.ag) nav .pill,#shell:has(.ag) #topbar .stats,#shell:has(.ag) #agent-btn{display:none}
  #shell #list:has(.ag){padding:14px 9px}
}
@media(prefers-reduced-motion:reduce){.ag *{animation:none!important}}
)AGENTS"
