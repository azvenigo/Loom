R"AGENTS(
/* A map: your computers as wireframes round you, and the routes projects take between them. */
#list:has(.ag){background:radial-gradient(ellipse at 50% 0,#1a1f4a,transparent 60%),#070b18;padding:18px 24px 20px;display:flex;flex-direction:column}
/* The page's wrapper is centered and capped. Here it spans the window and hands its height on. */
#list>.contentwrap:has(>.ag){flex:1 0 auto;width:100%;max-width:none;display:flex;flex-direction:column}
#side{overflow-y:auto}
/* The map and its key are always night. What surrounds them follows the theme, see the end. */
.ag,.ag .stage-a,.ag .legend-a{--edge:#26335a;--muted:#9daec7;--mint:#58f2c8;--gold:#ffc575;--cyan:#6adfff;--rose:#ff8da0;
  --key:#121c36;--key-ink:#c7d6ec;--key-up:#1c2a4c;--key-up-ink:#fff;--key-line:#5468a0;--round:#ffffff0a;--round-up:#ffffff1c;--round-ink:#c2d0ea;
  --card:linear-gradient(110deg,#20196b,#0b3a63);--card-line:#33459077;--strong:#fff;--soft:#c6d3ee;--done:#a9e9d6;color:#f2f6ff}
.ag{flex:1 0 auto;min-width:0;display:flex;flex-direction:column;
  font:14px/1.45 Geist,var(--sans);container-type:inline-size;
  --fixed:"Geist Mono",var(--mono);font-variant-numeric:tabular-nums}
.ag *{box-sizing:border-box}
.ag [hidden]{display:none!important}
.ag button{appearance:none;border:1px solid var(--edge);background:var(--key);
  color:var(--key-ink);border-radius:7px;padding:7px 11px;font:500 12px Geist,var(--sans);
  cursor:pointer;display:inline-flex;gap:7px;align-items:center;text-align:left;min-width:0}
.ag button:hover,.ag button[aria-pressed=true]{background:var(--key-up);color:var(--key-up-ink);border-color:var(--key-line)}
.ag button:disabled{opacity:.5;cursor:default}
.ag :focus-visible{outline:2px solid var(--cyan);outline-offset:2px}
.ag svg{width:16px;height:16px;flex:none}
.ag .row-a{display:flex;align-items:center;gap:10px;min-width:0}
.ag .grow-a{flex:1;min-width:0}
.ag .cut-a{overflow:hidden;white-space:nowrap;text-overflow:ellipsis;min-width:0}
.ag .mono-a{font:11px var(--fixed);color:var(--muted)}
.ag .error-a{color:var(--gold);margin-bottom:10px}
@keyframes a-breathe{50%{opacity:.4}}
@keyframes a-turn{to{transform:rotate(1turn)}}
@keyframes a-in{from{opacity:0;transform:translateX(14px)}}
@keyframes a-up{from{opacity:0;transform:translateY(18px)}}

/* The bar: the name, then what waits, then icons. */
.ag .word-a{width:182px;height:26px;margin:0 14px 0 2px;overflow:visible;filter:drop-shadow(0 0 7px #6f7dff99)}
.ag .w1-a{stop-color:#b18cff}
.ag .w2-a{stop-color:#7fe3ff}
.ag .w3-a{stop-color:#7dffd9}
.ag .spark-a{fill:#fff;transform-box:fill-box;transform-origin:center;animation:a-spark 5s ease-in-out infinite}
@keyframes a-spark{50%{transform:scale(1.35) rotate(45deg)}}
.ag .bar-a{margin:0 0 12px;gap:6px;flex-wrap:wrap}
.ag .ask-a{font-size:13px;font-weight:600;padding:8px 14px}
.ag .gear-a{font-size:13px;padding:8px 14px}
.ag .gear-a.bad-a,.ag .sub-a.bad-a{color:var(--rose)}
.ag .bar-a .mode-a{margin-left:8px}
.ag .mode-a{display:flex;align-items:center;gap:7px;font:500 11px var(--fixed);color:var(--mint);
  text-transform:uppercase;letter-spacing:.09em}
.ag .mode-a.warn-a{color:var(--gold)}
.ag .dot-a,.ag .mode-a:before{content:"";display:inline-block;flex:none;width:6px;height:6px;border-radius:50%;
  background:currentColor;box-shadow:0 0 9px currentColor}
.ag .mode-a:before{animation:a-breathe 2.4s ease-in-out infinite}
.ag .icon-a{padding:8px;border-radius:50%;background:var(--round);border-color:transparent;color:var(--round-ink)}
.ag .icon-a:hover{background:var(--round-up);border-color:transparent}
.ag .icon-a[aria-pressed=true]{background:#5b6cff33;color:var(--strong);border-color:transparent}
.ag .go-a,.ag .go-a:hover{background:linear-gradient(135deg,#7d5cff,#2fb8ff);color:white}

/* The map key: a small card of symbols beside the map. Pointing at one shows its meaning. */
/* The map takes all the room that is left, and never less than it needs. */
.ag .view-a{flex:1 0 420px;min-height:0;display:flex;gap:12px}
.ag:has(.history-a:not([hidden])) .view-a{flex-basis:max(420px,62vh)}
.ag .legend-a{flex:none;align-self:flex-start;position:relative;z-index:6;padding:4px 8px;border-radius:14px;border:1px solid #33459077;
  background:linear-gradient(160deg,#20196b,#0b3a63)}
.ag .legend-a>div{display:grid;grid-template-columns:repeat(2,34px);padding:6px 0}
.ag .legend-a>div+div{border-top:1px solid #ffffff1c}
.ag .key-item-a{position:relative;display:grid;place-items:center;width:34px;height:34px;border-radius:8px;cursor:help;outline:none}
.ag .key-item-a:hover,.ag .key-item-a:focus-visible{background:#ffffff1f}
.ag .key-item-a svg{width:24px;height:24px}
.ag .key-item-a:hover::after,.ag .key-item-a:focus-visible::after{content:attr(aria-label);position:absolute;left:calc(100% + 8px);top:50%;
  transform:translateY(-50%);width:max-content;max-width:250px;padding:7px 12px;border-radius:10px;border:1px solid #6478c8;
  background:#141a45;color:#fff;font-size:12.5px;line-height:1.35;box-shadow:0 8px 24px #0009;pointer-events:none}
.ag .key-letter-a{flex:none;width:19px;height:19px;border-radius:50%;display:grid;place-items:center;border:1.5px solid #b9c6ff;
  color:#b9c6ff;font-size:10.5px;font-weight:700}
.ag .key-you-a{border:0;color:#fff;background:linear-gradient(135deg,#8b5cff,#19b3ff)}

/* The stage. */
.ag .stage-a{flex:1;min-width:0;position:relative;border-radius:22px;overflow:hidden;border:1px solid #33459055;
  background:radial-gradient(ellipse 50% 46% at 50% 50%,#4a2fb24d,transparent 70%),
    radial-gradient(ellipse 60% 50% at 8% 4%,#0d7fa440,transparent 70%),
    radial-gradient(ellipse 40% 60% at 92% 20%,#a11d8a33,transparent 70%),
    linear-gradient(135deg,#060a20,#0d0827 55%,#020f1e);
  box-shadow:0 24px 70px #01030c99,inset 0 1px #ffffff12}
/* The map is a canvas. Over each thing on it lies an unseen button, moved along with it. */
.ag .space-a{position:absolute;inset:0;overflow:hidden;overflow:clip;cursor:grab;touch-action:pan-y;user-select:none;-webkit-user-select:none}
.ag .space-a.on-a{cursor:pointer}
.ag .space-a.turn-a,.ag .space-a.turn-a .hit-a{cursor:grabbing}
.ag .sky-a{display:block;width:100%;height:100%}
.ag .hits-a{position:absolute;inset:0;isolation:isolate}
.ag .hit-a,.ag .hit-a:hover{position:absolute;left:0;top:0;padding:0;border:0;border-radius:50%;background:none;touch-action:pan-y}
.ag .hit-a.task-a:hover,.ag .hit-a.agent-a:hover{box-shadow:0 0 0 2px #fff}
.ag .reset-a{position:absolute;left:12px;bottom:12px;background:#141a45cc;z-index:1}

/* The projects beside the map. */
.ag .fleet-a{flex:none;width:204px;padding:10px 6px;border-radius:14px;border:1px solid var(--card-line);background:var(--card);
  overflow:auto;contain:size;scrollbar-width:thin;scrollbar-color:#6478c8 transparent}
.ag .fleet-a h2{padding:2px 8px 8px;font-size:13px}
.ag .project-a{width:100%;gap:10px;align-items:flex-start;padding:7px 8px;background:none;border-color:transparent;border-radius:11px}
.ag .project-a:hover,.ag .project-a:focus-visible{background:var(--round-up);border-color:transparent}
.ag .project-a b{display:block;font-size:13.5px;font-weight:600;color:var(--strong)}
.ag .project-a .grow-a{display:flex;flex-wrap:wrap;align-items:center;gap:3px 6px}
.ag .project-a b{flex:1 1 auto;max-width:100%}
.ag .fleet-a h2.later-a{margin-top:8px;padding:10px 8px 6px;border-top:1px solid var(--card-line)}
.ag .chips-a{flex:none;display:flex;flex-wrap:wrap;gap:4px;justify-content:flex-end;max-width:46%}
.ag .chip-a,.ag .chip-a.age-a{flex:none;padding:1px 7px;border-radius:7px;font:500 11px/1.55 var(--fixed);white-space:nowrap;color:var(--c,var(--muted));
  background:color-mix(in srgb,var(--c,#9daec7) 15%,transparent)}
.ag .project-a.rest-a{opacity:.7}
.ag .project-a{align-items:center}
/* Two meshed gears: work going on. The small one has six teeth to the big one's nine, so it turns half as fast again. */
.ag .gears-a{display:block;width:26px;height:26px}
.ag .gears-a path{animation:a-turn 4.5s linear infinite}
.ag .gears-a .small-a{animation-duration:3s;animation-direction:reverse}

/* The hover card beside a marker. */
.ag .peek-a{position:absolute;z-index:5;width:min(330px,calc(100% - 16px));max-height:calc(100% - 16px);overflow:auto;padding:12px;
  border-radius:16px;scrollbar-width:thin;scrollbar-color:#3b4d8a transparent;background:linear-gradient(160deg,#241c66fa,#0b1c48fa);
  border:1px solid #6478c8;box-shadow:0 18px 50px #01030cb3}
.ag .peek-a.brief-a{width:max-content;max-width:min(300px,calc(100% - 16px));padding:9px 13px;pointer-events:none}
.ag .peek-a.brief-a b{color:var(--strong)}
.ag .peek-a .need-a{color:var(--gold)}
.ag .peek-a .bad-a{color:var(--rose)}
.ag .task-badge-a{background:var(--g);color:#0a0e2c;border-color:#ffffffb0}
.ag .task-badge-a svg{stroke-width:2.1}
.ag .task-state-a{font-size:13px;color:#dfe8fb}
.ag .task-state-a .chips-a{justify-content:flex-start;max-width:none}
.ag .task-state-a>span{display:block;margin-top:6px;color:var(--muted)}
.ag .small-a.badge-a{width:22px;height:22px}
.ag .small-a.badge-a svg{width:13px;height:13px}
.ag .pile-a{padding:6px 0 4px}
.ag .pile-a+.pile-a{border-top:1px solid #ffffff14}
.ag .pile-head-a{gap:8px;padding:2px 0;font-size:13px;color:#eef3ff}
.ag .pile-row-a{margin-top:5px;gap:8px;font-size:12.5px;color:#dbe4f7}
.ag .jots-a{margin-top:10px;border-top:1px solid #ffffff1c}
.ag .jots-head-a{margin:9px 0 3px;font-size:11.5px;color:var(--muted)}
.ag .jot-row-a{width:100%;padding:6px 8px;background:none;border-color:transparent;font-size:12.5px;color:#dbe4f7}
.ag .jot-row-a svg{width:13px;height:13px;opacity:.6}

/* A to-do for you, and how a computer is doing. */
.ag .due-a+.due-a{border-top:1px solid #ffffff12}
.ag .due-a .jot-row-a{font-size:13px;line-height:1.35}
.ag .due-body-a{padding:2px 8px 12px}
.ag .device-row-a{gap:6px}
.ag .device-row-a input{flex:none;width:17px;height:17px;margin:0;accent-color:#7d5cff;cursor:pointer}
.ag .health-a{margin:8px 0;display:grid;gap:5px}
.ag .health-a .reason-a{margin:0}
.ag .fact-a{display:grid;grid-template-columns:minmax(0,1fr) 84px auto;gap:10px;align-items:center;font-size:12.5px;color:#cfd8ec}
.ag .bar-of-a{height:6px;border-radius:3px;background:linear-gradient(90deg,#7d5cff,#2fb8ff) 0/var(--p) 100% no-repeat,#ffffff1c}
.ag .bar-of-a.full-a{background:linear-gradient(90deg,#ff5f9e,#ff6b81) 0/var(--p) 100% no-repeat,#ffffff1c}
.ag .links-a{display:flex;flex-wrap:wrap;gap:4px 14px;margin-top:4px;font-size:12.5px}
.ag .links-a a{color:#9fdcff}
.ag .links-a a.down-a{color:#ff8da0}

/* The sheet: details for whatever was tapped. */
.ag .sheet-a{position:absolute;top:14px;right:14px;width:min(380px,calc(100% - 28px));max-height:calc(100% - 28px);
  overflow:auto;padding:14px;border-radius:18px;scrollbar-width:thin;scrollbar-color:#3b4d8a transparent;
  background:linear-gradient(160deg,#1b2458f0,#0c1236f2);backdrop-filter:blur(14px);
  border:1px solid #4a5ca066;box-shadow:0 18px 50px #01030cb3;animation:a-in .18s ease-out}
.ag .head-a{gap:11px;margin-bottom:6px}
.ag .head-a b{display:block;font-size:15px;font-weight:600}
.ag .badge-a{flex:none;width:34px;height:34px;border-radius:50%;display:grid;place-items:center;color:var(--g);
  background:color-mix(in srgb,var(--g) 20%,#0a0e2c);border:1.5px solid var(--g);
  box-shadow:0 0 16px color-mix(in srgb,var(--g) 40%,transparent)}
.ag .badge-a svg{width:18px;height:18px;fill:none;stroke:currentColor;stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round}
.ag .badge-a span{font-weight:700}
.ag .sub-a{display:block;font-size:12px;color:var(--muted)}
.ag .msg-a{margin-top:10px;padding:12px;border-radius:13px;background:#ffffff09;border:1px solid #ffffff12;overflow-wrap:anywhere}
.ag .msg-a.fyi-a{opacity:.8}
.ag .msg-a.stuck-a{border-color:#ff6b8155}
.ag .meta-a{gap:8px;font-size:11.5px;color:var(--muted)}
.ag .meta-a b{color:#eef3ff;font-size:13.5px;font-weight:550}
.ag .said-a{margin:6px 0 10px;font-size:14px;color:#f3f6ff;white-space:pre-line}
.ag .reply-a textarea{min-height:36px;background:#060a22;color:#fff;
  border:1px solid #3a4a80;border-radius:11px;padding:8px 11px;font:14px/1.4 Geist,var(--sans)}
.ag .reply-a textarea:focus{border-color:#8aa2ff;outline:none}
.ag .from-a{margin-top:3px;font-size:12.5px;color:#a8dcff}
.ag .msg-a a,.ag .back-a a{color:#9fdcff}
.ag .plan-a{color:var(--muted)}
.ag .plan-a.warn-a{color:var(--gold)}
.ag .connect-a input{background:#060a22;color:#fff;border:1px solid #3a4a80;border-radius:9px;font:13px var(--fixed)}
.ag .quiet-a{padding:5px 10px;background:#ffffff0d;border-color:#ffffff1f;color:#d5def2;font-size:12px}
.ag .link-a,.ag .link-a:hover{padding:0;background:none;border:0;color:#9fdcff;text-decoration:underline;font-size:inherit}
.ag .back-a{margin-top:12px;border-top:1px solid #ffffff1c}
.ag .back-a section{margin-top:12px}
.ag .back-a section>b{font-size:13px;color:#eef3ff}
.ag .back-text-a{margin-top:4px;font-size:13px;color:#cfd8ec;white-space:pre-line;overflow-wrap:anywhere}
.ag .back-a iframe{display:block;width:100%;height:min(62vh,560px);margin-top:10px;border:1px solid #4a5ca0;border-radius:10px;background:#fff}
.ag .sheet-a.wide-a{width:min(860px,calc(100% - 28px))}
/* The reply box is also used in the jot views, outside .ag, where the page styles its fields. */
.reply-a{display:flex;gap:8px;align-items:flex-end}
.reply-a textarea{flex:1;min-width:0;resize:none}
.reply-a textarea.f{min-height:0}
.reply-a .btn,.connect-a .btn{flex:none}
.plan-a{margin-top:8px;font-size:12.5px;line-height:1.45}
.connect-a{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin-top:8px}
.connect-a input{flex:1 1 180px;min-width:0;padding:8px 10px}
.link-a{padding:0;background:none;border:0;color:var(--accent);text-decoration:underline;font:inherit;cursor:pointer}
.ag .acts-a{margin-top:10px;gap:7px;flex-wrap:wrap}
.ag .who-a{width:100%;gap:11px;margin-top:2px;padding:8px;background:none;border:0;border-radius:11px}
.ag .who-a:hover{background:#ffffff0f}
.ag .who-a .badge-a{width:28px;height:28px}
.ag .who-a b{display:block;font-size:13.5px;color:#eef3ff}
.ag .state-line-a{display:flex;align-items:center;gap:7px;margin:4px 0 8px;font-size:12.5px;color:var(--muted)}
.ag .state-line-a.live-a{color:var(--mint)}
.ag .state-line-a.wait-a{color:var(--gold)}
.ag .state-line-a.warm-a{color:#a8dcff}
.ag .doing-line-a{font-size:14px;color:#eef3ff}
.ag .proj-a{margin-right:7px;padding:1px 7px;border-radius:6px;background:#6adfff1c;color:var(--cyan);font:11px var(--fixed)}
.ag .recent-a{margin-top:12px;padding-top:8px;border-top:1px solid #ffffff14;font-size:12px}
.ag .recent-a .row-a{gap:8px;padding:3px 0}
.ag .verb-a{flex:none;width:64px;font:10.5px var(--fixed);color:var(--muted)}
.ag .age-a{flex:none;font:10.5px var(--fixed);color:var(--muted)}
.ag .line-a{overflow-wrap:anywhere;display:-webkit-box;-webkit-box-orient:vertical;-webkit-line-clamp:4;overflow:hidden;
  margin-top:5px;font-size:12.5px;color:#c9d2e3}
.ag .reason-a{margin-top:6px;font-size:13px;color:#ffb3bf}
.ag .trail-a{display:flex;flex-wrap:wrap;align-items:center;gap:5px;margin-top:10px;font-size:11.5px}
.ag .trail-a span{padding:2px 9px;border-radius:999px;background:#ffffff10;color:#dbe4f7}
.ag .trail-a span:last-child{background:#2fb8ff2e;color:#fff}
.ag .trail-a i{width:12px;height:1.5px;background:linear-gradient(90deg,#7d5cff,#2fb8ff)}
.ag .note-a{position:absolute;left:50%;bottom:16px;transform:translate(-50%,10px);opacity:0;pointer-events:none;
  transition:.2s;white-space:nowrap;padding:7px 15px;border-radius:999px;font-size:12.5px;
  background:#0b1236ee;border:1px solid #4a5ca0}
.ag .note-a.show-a{opacity:1;transform:translate(-50%,0)}

/* History, on request. */
.ag .history-a{margin-top:14px}
.ag .board-a{display:grid;grid-template-columns:minmax(0,1fr) clamp(302px,32%,470px);gap:14px}
.ag .box-a{background:linear-gradient(150deg,#11183a,#0b1226);border:1px solid var(--edge);border-radius:14px;overflow:hidden;min-width:0}
.ag .cap-a{padding:13px 16px;flex-wrap:wrap;min-height:46px}
.ag .cap-a>svg{color:#91b4e6}
.ag h2{margin:0;font-size:15px;font-weight:600;letter-spacing:-.01em;line-height:1.2}
.ag .count-a{font:12px var(--fixed);border-radius:5px;padding:2px 7px;background:#ffffff0b}
.ag .stream-a{height:332px;display:flex;flex-direction:column}
.ag .scroll-a{overflow:auto;scrollbar-width:thin;scrollbar-color:#31405c transparent}
.ag .event-a{width:100%;display:block;background:none;border:0;border-radius:0;border-top:1px solid #202d4c;
  padding:11px 15px;color:#e4ebf8;font-size:12px}
.ag .event-a:hover{background:#172242}
.ag .event-a .row-a{gap:7px}
.ag .event-a .dot-a{color:var(--c)}
.ag .event-a strong{color:var(--c);font-weight:550}
.ag .event-a .summary-a{display:block;color:#d2def0;margin:5px 0;line-height:1.4}
.ag .device-a{font:11px var(--fixed);color:#adbed7;display:block}
.ag .empty-a{color:var(--muted);font-size:13px;padding:4px 17px 18px;line-height:1.6}
.ag .detail-a{padding:13px 16px;margin-bottom:14px;border-left:3px solid var(--c);flex-wrap:wrap}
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

/* The phone's Waiting view: the sky and replies, nothing else. */
.ag.inbox-only-a .word-a,.ag.inbox-only-a .past-a,.ag.inbox-only-a .history-a{display:none}
.ag.inbox-only-a textarea{font-size:16px}
@container(max-width:850px){
  .ag .board-a{grid-template-columns:minmax(0,1fr)}
  .ag .view-a{flex:none;flex-wrap:wrap}
  .ag .stage-a{height:max(420px,calc(100dvh - 170px))}
  .ag .fleet-a{width:100%;contain:none;display:grid;grid-template-columns:repeat(auto-fill,minmax(150px,1fr))}
  .ag .fleet-a h2{grid-column:1/-1}
  .ag .project-a{gap:6px;padding:7px 5px}
  .ag .project-a .chip-a{max-width:100%;padding-inline:5px;overflow:hidden;text-overflow:ellipsis}
  .ag .reply-a textarea{font-size:16px}
}
@container(max-width:570px){
  .ag .stage-a{border-radius:18px;height:max(520px,calc(100dvh - 170px))}
  .ag .bar-a .word-a{width:154px;height:22px}
  .ag .view-a{flex-flow:column;align-items:stretch}
  .ag .stage-a{flex:none}
  .ag .legend-a{display:flex;flex-wrap:wrap;justify-content:center}
  .ag .legend-a>div{display:contents}
  .ag .key-item-a{position:static}
  .ag .key-item-a:hover::after,.ag .key-item-a:focus-visible::after{left:8px;right:8px;top:calc(100% + 6px);transform:none;width:auto;max-width:none}
  .ag .sheet-a.wide-a{width:auto;max-height:92%}
  .ag .sheet-a{top:auto;left:8px;right:8px;bottom:8px;width:auto;max-height:74%;animation-name:a-up}
  .ag .stream-a{height:325px}
  .ag .lane-a{grid-template-columns:83px minmax(0,1fr)}
  .ag .ranges-a{width:100%}
}
@media(max-width:760px){
  #shell:has(.ag) #side{width:50px;padding:12px 4px}
  #shell:has(.ag) #side>:not(nav){display:none}
  #shell:has(.ag) nav button{font-size:0;gap:0;justify-content:center}
  #shell:has(.ag) nav .pill,#shell:has(.ag) #topbar .stats,#shell:has(.ag) #agent-btn{display:none}
  #shell #list:has(.ag){padding:14px 9px}
}
/* The light Synapse theme: daylight round the map. */
:root[data-palette="synapse"] #list:has(.ag){background:radial-gradient(ellipse at 88% 0,#d3f1fb,transparent 55%),radial-gradient(ellipse at 10% 0,#dcd6ff,transparent 55%),#e9eefb}
:root[data-palette="synapse"] .ag{--edge:#bcc7ea;--muted:#55618c;--mint:#0a7560;--gold:#8f5200;--cyan:#0a6f9e;--rose:#b8264a;
  --key:#fff;--key-ink:#2b3566;--key-up:#e4e2ff;--key-up-ink:#1a1458;--key-line:#8f86e8;--round:#5b4be014;--round-up:#5b4be026;--round-ink:#3d477c;
  --card:linear-gradient(110deg,#e3dcff,#d2f0fb);--card-line:#b4bcec;--strong:#11163f;--soft:#39436f;--done:#0a6b58;color:#11163f}
:root[data-palette="synapse"] .ag .w1-a{stop-color:#6a2fe0}
:root[data-palette="synapse"] .ag .w2-a{stop-color:#0f6fd6}
:root[data-palette="synapse"] .ag .w3-a{stop-color:#0a9a9a}
:root[data-palette="synapse"] .ag .spark-a{fill:#c02a9a}
:root[data-palette="synapse"] .ag .word-a{filter:drop-shadow(0 2px 5px #6a5cf055)}
:root[data-palette="synapse"] .ag .stage-a{box-shadow:0 22px 50px -18px #2a2a7a80,inset 0 1px #ffffff12}
/* Project and agent colors are made for the night, so by day they are mixed with ink. */
:root[data-palette="synapse"] .ag .project-a .chip-a,:root[data-palette="synapse"] .ag .event-a strong{color:color-mix(in srgb,var(--c,#55618c) 38%,#11163f)}
:root[data-palette="synapse"] .ag .box-a{background:linear-gradient(150deg,#fff,#f2f6ff)}
:root[data-palette="synapse"] .ag .cap-a>svg{color:#5b4be0}
:root[data-palette="synapse"] .ag .count-a{background:#5b4be018}
:root[data-palette="synapse"] .ag .event-a{color:#2b3566;border-top-color:#d9e0f6}
:root[data-palette="synapse"] .ag .event-a:hover{background:#eceaff}
:root[data-palette="synapse"] .ag .event-a .summary-a{color:#39436f}
:root[data-palette="synapse"] .ag .device-a{color:#55618c}
:root[data-palette="synapse"] .ag .ranges-a button[aria-pressed=true]{color:#1a1458;background:#e4e2ff;border-color:#8f86e8}
:root[data-palette="synapse"] .ag .lane-a>button{color:#2b3566}
:root[data-palette="synapse"] .ag .lane-a>button:hover{color:#5b4be0}
:root[data-palette="synapse"] .ag .lane-a .plot-a{background:linear-gradient(90deg,#d5dcf4 1px,transparent 1px) 0 0/16.66667% 100%;border-bottom-color:#e0e6f8;border-right-color:#0a9a9a}
:root[data-palette="synapse"] .ag .plot-a .mark-a:hover,:root[data-palette="synapse"] .ag .plot-a .mark-a:focus{background:#11163f}
@media(prefers-reduced-motion:reduce){.ag *{animation:none!important}}
)AGENTS"
