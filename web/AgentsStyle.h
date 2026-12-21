R"AGENTS(
/* Open space, so the agents' light reads: computers as stations round you, agents docked to them, projects as ships between. */
#list:has(.ag){background:radial-gradient(ellipse at 50% 0,#1a1f4a,transparent 60%),#070b18;padding:20px 24px 48px}
#side{overflow-y:auto}
.ag{--edge:#26335a;--muted:#9daec7;--mint:#58f2c8;--gold:#ffc575;--cyan:#6adfff;
  font:14px/1.45 Geist,var(--sans);color:#f2f6ff;container-type:inline-size;
  --fixed:"Geist Mono",var(--mono);font-variant-numeric:tabular-nums}
.ag *{box-sizing:border-box}
.ag [hidden]{display:none!important}
.ag button{appearance:none;border:1px solid var(--edge);background:#121c36;
  color:#c7d6ec;border-radius:7px;padding:7px 11px;font:500 12px Geist,var(--sans);
  cursor:pointer;display:inline-flex;gap:7px;align-items:center;text-align:left;min-width:0}
.ag button:hover,.ag button[aria-pressed=true]{background:#1c2a4c;color:white;border-color:#5468a0}
.ag button:disabled{opacity:.5;cursor:default}
.ag :focus-visible{outline:2px solid var(--cyan);outline-offset:2px}
.ag svg{width:16px;height:16px;flex:none}
.ag .row-a{display:flex;align-items:center;gap:10px;min-width:0}
.ag .grow-a{flex:1;min-width:0}
.ag .cut-a{overflow:hidden;white-space:nowrap;text-overflow:ellipsis;min-width:0}
.ag .mono-a{font:11px var(--fixed);color:var(--muted)}
.ag .error-a{color:var(--gold);margin-bottom:10px}
@keyframes a-breathe{50%{opacity:.4}}
@keyframes a-spin{to{transform:rotate(360deg)}}
@keyframes a-flow{to{stroke-dashoffset:-11}}
@keyframes a-burn{from{transform:scaleX(.82)}}
@keyframes a-glow{50%{opacity:.55}}
@keyframes a-ring{50%{transform:scale(1.13);stroke-opacity:.3}}
@keyframes a-in{from{opacity:0;transform:translateX(14px)}}
@keyframes a-up{from{opacity:0;transform:translateY(18px)}}

/* The bar: only icons. */
.ag .bar-a{margin:0 0 12px;gap:6px}
.ag .mode-a{display:flex;align-items:center;gap:7px;font:500 11px var(--fixed);color:var(--mint);
  text-transform:uppercase;letter-spacing:.09em}
.ag .mode-a.warn-a{color:var(--gold)}
.ag .dot-a,.ag .mode-a:before{content:"";display:inline-block;flex:none;width:6px;height:6px;border-radius:50%;
  background:currentColor;box-shadow:0 0 9px currentColor}
.ag .mode-a:before{animation:a-breathe 2.4s ease-in-out infinite}
.ag .icon-a{padding:8px;border-radius:50%;background:#ffffff0a;border-color:transparent;color:#c2d0ea}
.ag .icon-a:hover{background:#ffffff1c;border-color:transparent}
.ag .icon-a[aria-pressed=true]{background:#5b6cff33;color:white;border-color:transparent}
.ag .go-a,.ag .go-a:hover{background:linear-gradient(135deg,#7d5cff,#2fb8ff);color:white}

/* What the pointer is on. Its height never changes, so the map below it never moves. */
.ag .info-a{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);gap:1px 18px;align-content:center;height:68px;
  margin-bottom:12px;padding:0 18px;border-radius:14px;border:1px solid #33459077;background:linear-gradient(110deg,#20196b,#0b3a63)}
.ag .info-a b{font-size:14.5px;font-weight:600;color:#fff}
.ag .info-a span{overflow:hidden;white-space:nowrap;text-overflow:ellipsis;font-size:12.5px;color:#c6d3ee}
.ag .info-a .state-a{text-align:right;color:#dfe8fb}
.ag .info-a .act-a{text-align:right;color:#a9e9d6}
.ag .info-a.need-a .act-a{color:var(--gold);font-weight:600}
/* The map key: a small card of symbols beside the map. Pointing at one shows its meaning. */
.ag .view-a{display:flex;align-items:flex-start;gap:12px}
.ag .legend-a{flex:none;position:relative;z-index:6;padding:4px 8px;border-radius:14px;border:1px solid #33459077;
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
  /* The lit edge of a planet far below, stars in tiles that never line up, and haze. */
  background:radial-gradient(circle 900px at 88% calc(100% + 670px),#050818 calc(100% - 130px),#17508f calc(100% - 118px),#2b7fd866 calc(100% - 96px),transparent),
    radial-gradient(1.3px 1.3px at 41px 67px,#fff,transparent) 0 0/331px 283px,
    radial-gradient(1px 1px at 203px 151px,#cfe0ffcc,transparent) 0 0/331px 283px,
    radial-gradient(1.6px 1.6px at 187px 31px,#a9d4ff,transparent) 0 0/439px 367px,
    radial-gradient(.9px .9px at 23px 117px,#ffffffa6,transparent) 0 0/167px 149px,
    radial-gradient(.8px .8px at 97px 43px,#ffffff8c,transparent) 0 0/113px 131px,
    radial-gradient(ellipse 50% 46% at 50% 50%,#4a2fb24d,transparent 70%),
    radial-gradient(ellipse 60% 50% at 8% 4%,#0d7fa440,transparent 70%),
    radial-gradient(ellipse 40% 60% at 92% 20%,#a11d8a33,transparent 70%),
    linear-gradient(135deg,#060a20,#0d0827 55%,#020f1e);
  box-shadow:0 24px 70px #01030c99,inset 0 1px #ffffff12}
.ag .sky-a{display:block;width:100%;height:auto;overflow:visible;user-select:none}
.ag .sky-a text{font-family:Geist,var(--sans);text-anchor:middle;paint-order:stroke;stroke:#0a0c26;
  stroke-width:5px;stroke-linejoin:round}
.ag .sky-a [data-k]{cursor:pointer;outline:none}
.ag .name-a{font-size:15px;font-weight:600;fill:#f2f5ff;letter-spacing:.01em}
.ag .doing-a{font-size:12.5px}
.ag .hush-a{font-size:13px;fill:var(--muted)}

/* Computers. */
.ag .aura-a{pointer-events:none;transition:opacity .6s}
.ag .base-a{fill:color-mix(in srgb,var(--c) 20%,#0b1032);stroke:var(--c);stroke-width:1.6;transition:stroke-width .2s}
.ag .orbit-a{fill:none;stroke:var(--c);stroke-opacity:.45;stroke-width:1.6;transform-box:fill-box;transform-origin:center}
.ag .rim-a{stroke-width:1.2}
.ag .cabins-a{stroke-width:6;stroke-dasharray:16 25.89}
.ag .glyph-a{fill:none;stroke:var(--c);stroke-width:1.6;stroke-linecap:round;stroke-linejoin:round}
.ag .dock-a:hover .base-a,.ag .dock-a:focus-visible .base-a{stroke-width:3}
.ag .station-a.live-a .orbit-a{stroke-opacity:.85;animation:a-spin 40s linear infinite}
.ag .station-a.live-a .aura-a{animation:a-glow 3.4s ease-in-out infinite}
.ag .station-a.warm-a .aura-a{opacity:.6}
.ag .station-a.dormant-a .aura-a{opacity:.18}
.ag .station-a.dormant-a .dock-a{opacity:.5;filter:saturate(.35)}
.ag .station-a.wait-a .orbit-a{stroke:var(--gold);stroke-opacity:.9;animation:a-spin 40s linear infinite}

/* Agents. */
.ag .disc-a{fill:color-mix(in srgb,var(--g) 24%,#0a0e2c);stroke:var(--g);stroke-width:1.5}
.ag .sign-a{fill:none;stroke:var(--g);stroke-width:2.8;stroke-linecap:round;stroke-linejoin:round}
.ag .sky-a .letter-a{font-size:13px;font-weight:700;fill:var(--g);stroke:none}
.ag .spin-a{fill:none;stroke:var(--g);stroke-width:1.8;stroke-dasharray:7 6;opacity:0;
  transform-box:fill-box;transform-origin:center}
.ag .agent-a{transition:opacity .5s}
.ag .agent-a:hover .disc-a,.ag .agent-a:focus-visible .disc-a{stroke-width:3}
.ag .agent-a.live-a .spin-a{opacity:.95;animation:a-spin 2.6s linear infinite}
.ag .agent-a.live-a .disc-a{filter:drop-shadow(0 0 7px var(--g))}
.ag .agent-a.warm-a{opacity:.82}
.ag .agent-a.dormant-a{opacity:.36;filter:grayscale(.75)}
.ag .agent-a.wait-a{opacity:1;filter:none}
.ag .agent-a.wait-a .spin-a{opacity:1;stroke:var(--gold);stroke-dasharray:none;animation:a-ring 1.8s ease-in-out infinite}

/* Courses: a line of moving lights through open space, in the project's color. */
.ag .flow-a{fill:none;stroke-width:3.2;stroke-dasharray:.1 10.9;stroke-linecap:round;opacity:.85;animation:a-flow 1.2s linear infinite}
.ag .flow-a.faint-a{stroke-width:2.4;opacity:.4}
.ag .path-a{fill:none;stroke-width:1.2;stroke-opacity:.4;stroke-dasharray:1 7;stroke-linecap:round}
/* A line is too thin to point at, so each has a wide unseen twin. */
.ag .reach-a{fill:none;stroke:transparent;stroke-width:18;pointer-events:stroke;cursor:pointer}

/* Ships: the disc is the project, the ring round it is how the project is doing. */
.ag .hull-a,.ag .fin-a,.ag .bell-a{stroke:color-mix(in srgb,var(--p) 65%,#fff);stroke-width:1.3;stroke-linejoin:round}
.ag .hull-a{fill:color-mix(in srgb,var(--p) 24%,#2b3566)}
.ag .fin-a{fill:color-mix(in srgb,var(--p) 45%,#131a40)}
.ag .bell-a{fill:#0c1236}
.ag .glass-a{fill:none;stroke:#eaf4ff;stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round}
.ag .plume-a{pointer-events:none;transform-box:fill-box;transform-origin:100% 50%;animation:a-burn .42s ease-in-out infinite alternate}
.ag .core-a{fill:#fff;opacity:.85;animation-duration:.27s}
.ag .grab-a{fill:transparent}
.ag .face-a{fill:var(--p);stroke:#ffffffb0;stroke-width:1.2;filter:drop-shadow(0 0 9px color-mix(in srgb,var(--p) 70%,transparent))}
.ag .task-icon-a{fill:none;stroke:#0a0e2c;stroke-width:2.1;stroke-linecap:round;stroke-linejoin:round}
.ag .state-ring-a{fill:#0a0e2c;stroke:var(--s);stroke-width:2.2;transform-box:fill-box;transform-origin:center}
.ag .task-a.live-a .state-ring-a{stroke-dasharray:12 9.5;animation:a-spin 3.2s linear infinite}
.ag .task-a.wait-a .state-ring-a{stroke-width:2.8;animation:a-ring 2s ease-in-out infinite}
.ag .task-a.stuck-a .state-ring-a{stroke:#ff6b81;stroke-width:2.8;animation:a-ring 1.3s ease-in-out infinite}
.ag .task-a{transition:opacity .25s}
.ag .task-a.rest-a{opacity:.8}
.ag .spot-a .task-a:not(.lit-a){opacity:.15}
.ag .task-a:hover,.ag .task-a:focus-visible,.ag .task-a.lit-a{opacity:1}
.ag .task-a:hover .face-a,.ag .task-a:focus-visible .face-a,.ag .task-a.lit-a .face-a{stroke:#fff;stroke-width:3}
.ag .flag-a circle{fill:var(--s);stroke:#0a0e2c;stroke-width:1.5}
.ag .stuck-a .flag-a circle{fill:#ff6b81}
.ag .sky-a .flag-a text{font-size:13.5px;font-weight:800;fill:#0a0e2c;stroke:none}
.ag .sky-a [style*=text-anchor] text,.ag .sky-a text[style*=text-anchor]{text-anchor:inherit}
.ag .sky-a .task-name-a{font-size:13.5px;font-weight:600;fill:color-mix(in srgb,var(--p) 60%,#fff)}
.ag .sky-a .task-status-a{font-size:12px;fill:var(--s)}
.ag .sky-a .stuck-a .task-status-a{fill:#ff6b81}

/* The projects beside the map. */
.ag .fleet-a{flex:none;width:204px;padding:10px 6px;border-radius:14px;border:1px solid #33459077;background:linear-gradient(200deg,#0b3a63,#20196b)}
.ag .fleet-a h2{padding:2px 8px 8px;font-size:13px}
.ag .ship-row-a{width:100%;gap:10px;align-items:flex-start;padding:7px 8px;background:none;border-color:transparent;border-radius:11px}
.ag .ship-row-a:hover,.ag .ship-row-a:focus-visible{background:#ffffff1a;border-color:transparent}
.ag .ship-row-a b{display:block;font-size:13.5px;font-weight:600;color:#fff}
.ag .ship-row-a .sub-a{line-height:1.35}
.ag .ship-row-a.rest-a{opacity:.7}

/* The hover card beside a ship. */
.ag .peek-a{position:absolute;z-index:5;width:min(330px,calc(100% - 16px));max-height:calc(100% - 16px);overflow:auto;padding:12px;
  border-radius:16px;scrollbar-width:thin;scrollbar-color:#3b4d8a transparent;background:linear-gradient(160deg,#241c66fa,#0b1c48fa);
  border:1px solid #6478c8;box-shadow:0 18px 50px #01030cb3}
.ag .task-badge-a{background:var(--g);color:#0a0e2c;border-color:#ffffffb0}
.ag .task-badge-a svg{stroke-width:2.1}
.ag .task-state-a{font-size:13px;color:#dfe8fb}
.ag .task-state-a b{display:block;font-weight:550}
.ag .task-state-a span{color:var(--muted)}
.ag .task-state-a.need-a b{color:var(--gold)}
.ag .jots-a{margin-top:10px;border-top:1px solid #ffffff1c}
.ag .jots-head-a{margin:9px 0 3px;font-size:11.5px;color:var(--muted)}
.ag .jot-row-a{width:100%;padding:6px 8px;background:none;border-color:transparent;font-size:12.5px;color:#dbe4f7}
.ag .jot-row-a svg{width:13px;height:13px;opacity:.6}

/* You. */
.ag .ring-a{fill:none;stroke:#8fb2ff;stroke-opacity:.35;stroke-width:1.2;transform-box:fill-box;transform-origin:center}
.ag .you-a.wait-a .ring-a{stroke:var(--gold);stroke-opacity:1;stroke-width:2.6;animation:a-ring 2.2s ease-in-out infinite}
.ag .weave-a{animation:a-spin 48s linear infinite;transform-box:fill-box;transform-origin:center}
.ag .weave-a ellipse{fill:none;stroke:#fff;stroke-opacity:.36;stroke-width:1}
.ag .sky-a .count-a{font-size:28px;font-weight:700;fill:#fff;stroke:none}
.ag .sky-a .you-label-a{font:600 11px var(--fixed);letter-spacing:.24em;fill:#fff;stroke:none;text-transform:uppercase}
.ag .pip-a{fill:#a8dcff;opacity:.85}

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
.ag .who-a.dormant-a{opacity:.5}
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
.ag .step-a{flex:none;font-size:11px;font-weight:600}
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
.ag.inbox-only-a .preview-a,.ag.inbox-only-a .audio-a,.ag.inbox-only-a .past-a,.ag.inbox-only-a .history-a{display:none}
.ag.inbox-only-a textarea{font-size:16px}
@container(max-width:850px){
  .ag .board-a{grid-template-columns:minmax(0,1fr)}
  .ag .view-a{flex-wrap:wrap}
  .ag .fleet-a{width:100%;display:grid;grid-template-columns:repeat(auto-fill,minmax(150px,1fr))}
  .ag .fleet-a h2{grid-column:1/-1}
  .ag .reply-a textarea{font-size:16px}
}
@container(max-width:570px){
  .ag .stage-a{border-radius:18px}
  .ag .view-a{flex-flow:column;align-items:stretch}
  .ag .stage-a{flex:none}
  .ag .legend-a{display:flex;flex-wrap:wrap;justify-content:center}
  .ag .legend-a>div{display:contents}
  .ag .key-item-a{position:static}
  .ag .key-item-a:hover::after,.ag .key-item-a:focus-visible::after{left:8px;right:8px;top:calc(100% + 6px);transform:none;width:auto;max-width:none}
  .ag .info-a{grid-template-columns:minmax(0,1fr);height:112px;padding:0 14px}
  .ag .info-a .state-a,.ag .info-a .act-a{text-align:left}
  .ag .info-a .act-a{order:1}
  .ag .info-a .what-a{white-space:normal;display:-webkit-box;-webkit-box-orient:vertical;-webkit-line-clamp:2}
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
@media(prefers-reduced-motion:reduce){.ag *{animation:none!important}}
)AGENTS"
