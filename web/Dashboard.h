#pragma once
// Copyright (c) 2026 Alexander Zvenigorodsky. MIT License. See LICENSE.

//////////////////////////////////////////////////////////////////////////////////////////////////
// Dashboard - the operator UI, embedded in the binary and served at "/".
//
// EMBEDDED rather than read from disk: Loom is meant to be one file you drop on the Linux box and
// run under systemd. An asset directory is one more thing to get wrong in a unit file, and a
// dashboard that 404s because the working directory moved is worse than no dashboard.
//
// SERVED BY LOOM rather than opened from disk: same origin means the page calls the API with no
// CORS preflight and no configuration. It also means this cannot be a hosted page - a sandboxed
// remote page cannot reach 127.0.0.1.
//
// Vanilla everything. No framework, no build step, no CDN - consistent with a project that vendors
// its dependencies, and it keeps this file editable in place.
//
//------------------------------------------------------------------------------------------------
// DESIGN NOTES, because the reasoning is not recoverable from the CSS:
//
//   RANKING IS THE POINT, SO IT IS VISIBLE. Every result carries a left accent rail whose opacity
//   scales with its score relative to the best hit, and matched terms are marked in the text. The
//   question this tool exists to answer is "is Loom's ranking good enough to replace the
//   hand-maintained cluster index files", and that is unanswerable from a list that hides why
//   things ranked where they did.
//
//   EVERYTHING IS A JOT. A name (slug) just makes one addressable by [[link]] and mergeable by
//   upsert - it is not a separate tier of record, and the UI does not call it one out.
//
//   TIME IS SHOWN LOCALLY. Ids are UTC microseconds, but the imported entries were written in local
//   wall-clock time. Formatting happens in the browser from the id, so an entry written at 13:09
//   reads 13:09 rather than the 20:09 a raw UTC field shows. Recent groups by day, which is what
//   makes two years of imported history legible instead of one flat scroll.
//
//   CHROME RECEDES. Metadata is small, monospaced and faint; content is the only thing carrying
//   full contrast.
//////////////////////////////////////////////////////////////////////////////////////////////////

inline const char* LoomDashboardHtml()
{
    return
R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Loom</title>
<link rel="icon" type="image/png" href="/icon.png">
<style>
/* Declared for everyone, downloaded only by a palette that names the family (Obsidian). */
@font-face{font-family:"Geist";src:url(/fonts/geist.woff2) format("woff2");font-weight:100 900;
  font-display:swap}
@font-face{font-family:"Geist Mono";src:url(/fonts/geist-mono.woff2) format("woff2");
  font-weight:100 900;font-display:swap}
:root{
  /* Contrast raised 2026-09-16: the ground now separates from the white panels, borders read as
     borders, and --faint clears 4:1 on white instead of the 2.6:1 it used to. These values were
     the "Paper" palette (cream ground, berry accent), retired 2026-10-05; they stay as the base
     every palette overrides. */
  --bg:#f1ece2; --panel:#fff; --sunk:#e9e2d5;
  --ink:#12100d; --body:#2b2823; --dim:#58534b; --faint:#7a7368;
  --line:#d6cdbd; --line-soft:#e5ded1;
  --accent:#a8326a; --accent-ink:#8a2254; --accent-wash:#f8e6ee;
  --warn:#8f5507; --warn-wash:#fcf3e6; --warn-line:#e2bf8c;
  --bad:#a32c22; --bad-wash:#fcecea; --bad-line:#e2a9a2;
  --good:#24613d; --good-wash:#eaf5ee; --good-line:#9ccbb1;
  --mark:#fdf0a8;
  /* THE ONE FIXED COLOUR IN HERE, AND ON PURPOSE. Ground for the help dialog's artwork, which is
     antialiased against a dark background - drop it on a light palette's --panel and every edge
     fringes. Nothing in the token set can do this job: every surface token flips with the palette,
     so there is no always-dark one to borrow. Declared once in :root and deliberately NOT
     redefined by any palette below, and used by exactly one rule (.abouthero). */
  --figure-ground:#15131c;
  /* SECOND GRADIENT STOP for each filled color. Every palette declares these three and the button
     rules build the ramp from them - see the "filled controls" block. They are plain hex on
     purpose rather than a color-mix() off the base: a var() that fails to substitute inside
     `background` does NOT fall back to the previous declaration, it unsets the property, and an
     unstyled Save button on an old browser is a worse trade than three extra lines per palette.
     RULE FOR PICKING ONE: filled controls print --panel on top of this ramp, so BOTH stops have to
     stay far from --panel in luminance. On a dark palette that means the second stop can be much
     brighter than the base and the contrast only improves. On a LIGHT one it must not be - a
     lightened stop is exactly where white-on-color falls apart, so light palettes shift HUE at
     roughly equal lightness instead (violet into magenta, ochre into rust) and let the inset
     highlight, not the ramp, do the lit-from-above work. Measured: every stop here clears 3.2:1
     against its own --panel. */
  --accent2:#7b4fd6; --good2:#2f7d5c; --warn2:#b0561a;
  /* Second stop for the one destructive filled control. Defaults to --bad, i.e. a flat
     fill, so a palette that has not thought about it looks exactly as it did. */
  --bad2:var(--bad);
  /* The blue that means "normal" - a priority level, not a state. Every other semantic colour
     here already existed; there was no neutral-informational hue to code Normal with. */
  --info:#3b6fd4; --info-wash:#e8eefb; --info-line:#b9cdf0;
  /* The editor's text boxes. On a light palette this is just white; on a dark one it's a LIGHT
     TINT OF THE PALETTE'S OWN HUE rather than pure white, which at ~72% of white's luminance
     stops the field being a floodlight in a dark room while keeping ink contrast above 10:1. */
  --field-bg:#ffffff; --field-ink:#12100d; --field-dim:#58534b;
  /* TODO panel ground - see .ov-todo. Two identical stops means a flat fill, which is what the
     quiet palettes have always had. */
  --todo-top:var(--warn-wash); --todo-bot:var(--warn-wash);
  --todo-edge:var(--warn-line); --todo-bar:var(--warn); --todo-glow:var(--warn);
  /* HIGHLIGHT CARD ground - see .ov-card.hi. Same trick as --todo-*: two identical stops is a
     flat fill, so every palette that doesn't override these renders exactly the plain
     background:var(--accent) the card had before. */
  --hi-a:var(--accent); --hi-b:var(--accent); --hi-ang:110deg;
  /* THE ONE CALL TO ACTION - see button.warnfill. Split out of --warn2/--warn because the button
     and the semantic warning color don't have to be the same thing. --warn still has to work as
     the TODO panel's bar, its badge and Normal-priority ink, and a two-hue ramp picked to make a
     button pop reads as mud in all three. Defaults reproduce the old --warn2 -> --warn ramp. */
  --cta-a:var(--warn2); --cta-b:var(--warn); --cta-edge:var(--warn); --cta-ang:170deg;
  /* Tag pills, defaulting to the sunk/dim pair they used to name directly. Separate because a
     pill wants MORE saturation than --dim (which is running body text) once the ground is a tint
     rather than a neutral. */
  --tag-bg:var(--sunk); --tag-ink:var(--dim);
  /* Section kickers - DISTRIBUTION, ACTIVITY, TAGS IN USE. See the .eyebrow rule. */
  --eyebrow-ink:var(--faint);
  /* ================================ ELEVATION ================================
     ONE HEIGHT AXIS FOR THE WHOLE DASHBOARD, added 2026-09-19. Depth used to be hardcoded per
     rule - a shadow on .dsect, a different pair on the filled buttons, none at all on .mcard -
     so it never read as a system. There are five rungs now and each one MEANS something. If two
     things sit at the same height they are the same kind of thing:

       --sunk-shadow   below the ground   fields, the search well, a completed TODO
       --e1            at rest            every jot card, every Normal/Low TODO
       --e2            under the cursor   hover, and a jot touched in the last few hours
       --e3            wants you          the selected card, a High-priority TODO
       --e4            urgent             an overdue TODO - which also tints its own shadow
       --e5            above everything   dialogs

     THE RECIPE IS "CONTACT": a short, relatively dark shadow directly under the edge plus a wide
     soft one further out. The tight one is what makes a card read as an object resting ON the
     page rather than a glowing rectangle, and it is why these numbers look front-loaded next to
     the usual single blurry drop.

     THERE IS ONE LAMP AND IT IS AT 11 O'CLOCK, so every shadow in the dashboard falls toward 5.
     That fixes the x offset instead of leaving it to taste: 5 o'clock is 150 degrees round the
     dial from 12, so x = y * tan(30) = 0.577 * y, rounded to a whole pixel. Every pair below
     holds that ratio - 3/5, 5/9, 9/16, 16/28 - and the inset well runs the same lamp backwards,
     shading its TOP-LEFT inner edges (positive inset offsets draw inward from the left and top),
     which is what makes a field read as cut into the page rather than lit from underneath it.
     If you retune one number here, move its partner or the whole page picks up a second light.

     TWO TOKENS PER PALETTE DO ALL THE TUNING and the ramp itself is never repeated:
       --sh    the shadow COLOUR as an rgb triplet, and never black. Pure black over Paper's
               cream ground reads as dirt; each palette darkens toward its own hue instead.
       --sh-k  a strength multiplier. A drop shadow works by darkening the ground, so over a
               near-black ground it barely registers and has to be pushed several times harder.

     A SHADOW CANNOT CARRY A DARK PALETTE ON ITS OWN - there is nothing left to darken, and seven
     of the twelve palettes are dark or medium. Those raise a SURFACE instead: --panel-2/3/4 step
     the panel lighter and slightly more saturated as it climbs, and --rim lights a 1px line along
     the top edge the way a real lit surface catches its leading edge. On a light palette all
     three steps ARE --panel and --rim-a is 0, so the mechanism costs those palettes nothing and
     the shadows do the work alone. That is why an elevated rule sets two properties, background
     and box-shadow, rather than one.

     Space-separated rgb() with calc() in the alpha is the one modern colour syntax in here. A
     browser without it drops the shadow and keeps everything else - the same trade the
     color-mix() button glow already makes, and the reason the ramp is not built out of
     color-mix() itself. */
  --sh:28 26 34; --sh-k:1;
  --rim:255 255 255; --rim-a:0;
  --panel-2:var(--panel); --panel-3:var(--panel); --panel-4:var(--panel);
  /* A CLIMBED SURFACE COSTS THE QUIET MONO LINE ITS CONTRAST. Raising a dark panel by the
     1.20 luminance step above takes --faint from ~3.1:1 down to ~2.6:1, and --faint is
     exactly what the small print is set in - the card foot, the TODO slug. So on a palette
     that climbs, that line steps up one stop of the text ramp and lands near 4.4:1 instead.
     A raised card therefore has BETTER small print than a resting one, which is the right way
     round: it is the one asking to be read. On a light palette nothing climbs, so this is
     --faint and the resting look is untouched. */
  --faint-up:var(--faint);
  --e1:inset 0 1px 0 rgb(var(--rim) / var(--rim-a)),
    1px 2px 3px rgb(var(--sh) / calc(.18*var(--sh-k))), 3px 5px 12px -2px rgb(var(--sh) / calc(.12*var(--sh-k)));
  --e2:inset 0 1px 0 rgb(var(--rim) / var(--rim-a)),
    2px 3px 4px rgb(var(--sh) / calc(.24*var(--sh-k))), 5px 9px 20px -3px rgb(var(--sh) / calc(.16*var(--sh-k)));
  --e3:inset 0 1px 0 rgb(var(--rim) / var(--rim-a)),
    3px 5px 6px rgb(var(--sh) / calc(.30*var(--sh-k))), 9px 16px 32px -5px rgb(var(--sh) / calc(.21*var(--sh-k)));
  --e4:inset 0 1px 0 rgb(var(--rim) / var(--rim-a)),
    5px 8px 9px rgb(var(--sh) / calc(.36*var(--sh-k))), 16px 28px 52px -8px rgb(var(--sh) / calc(.28*var(--sh-k)));
  --e5:inset 0 1px 0 rgb(var(--rim) / var(--rim-a)),
    7px 12px 14px rgb(var(--sh) / calc(.40*var(--sh-k))), 27px 46px 84px -14px rgb(var(--sh) / calc(.36*var(--sh-k)));
  /* Pressed in rather than raised. One rung, not a ramp - nothing needs to be sunk by degrees.
     Same lamp, so the shading sits on the top-left inner edges: see the 11 o'clock note above. */
  --sunk-shadow:inset 2px 3px 5px rgb(var(--sh) / calc(.16*var(--sh-k)));
  --mono:ui-monospace,SFMono-Regular,"SF Mono",Menlo,Consolas,monospace;
  --sans:system-ui,-apple-system,"Segoe UI",Roboto,"Helvetica Neue",sans-serif;
  --r:7px;
}
/* :root above is the old "Paper" palette. It is no longer offered (2026-10-05, along with
   Midnight, Nebula and Heather) but stays as the base every palette below overrides - and the
   look of the brief moment before the script applies the saved choice.
   Nord and Twilight are light/dark pairs adapted from the terminal color tables in
   ZLibraries/Common/zhelpers/FormatHelpers.cpp (Style::GetSchemes) and re-tuned for web contrast.
   2026-09-16: Earth/Earth Dark, Synthwave and Sorbet were dropped; Paper, Nord and Twilight
   (light) got a contrast pass - darker ink down the whole text ramp, borders that read, and a
   ground that separates from the white panels; Slate and Lagoon joined the light set and a new
   Medium group sits between the light and dark ones. */
:root[data-palette="nord"]{
  --bg:#e3e8ef; --panel:#ffffff; --sunk:#dce2ea;
  --ink:#1b212c; --body:#2b3240; --dim:#4a5467; --faint:#687287;
  --line:#c3cbd8; --line-soft:#d6dce6;
  --accent:#46689a; --accent-ink:#325480; --accent-wash:#dae4f1;
  --warn:#86600f; --warn-wash:#f6ecd4; --warn-line:#d9c07f;
  --bad:#a73f49; --bad-wash:#f8e1e3; --bad-line:#e0a8ae;
  --good:#3d6a2f; --good-wash:#e2eddb; --good-line:#a6c795;
  --mark:#f0d88c;
  --accent2:#5a5fa8; --good2:#2f6e4a; --warn2:#98561a;
  --info:#3e6d9c; --info-wash:#dce6f2; --info-line:#a9bfd9;
  --field-bg:#ffffff; --field-ink:#1b212c; --field-dim:#4a5467;
  --tag-bg:#dfe6f0; --tag-ink:#3a5b88; --eyebrow-ink:#46689a;
}
:root[data-palette="nord-dark"]{
  /* A step deeper than Nord's own polar night, and ramps spent on Nord's aurora colors (frost
     into purple, orange into yellow), so it no longer reads as a twin of Storm. */
  --bg:#252a34; --panel:#313845; --sunk:#2a303b;
  --ink:#eceff4; --body:#d8dee9; --dim:#a3adbf; --faint:#8490a6;
  --line:#4a5468; --line-soft:#3d4557;
  --accent:#88c0d0; --accent-ink:#a9d4e0; --accent-wash:#2a3a41;
  --warn:#ebcb8b; --warn-wash:#3d3624; --warn-line:#5c5334;
  --bad:#e0949b; --bad-wash:#3a2429; --bad-line:#5c3840;
  --good:#a3be8c; --good-wash:#2c3826; --good-line:#455339;
  --mark:#4a4020;
  --accent2:#c3a3d6; --good2:#8fcfc8; --warn2:#e09a80;
  --hi-a:#88c0d0; --hi-b:#b48ead;
  --cta-a:#e0967c; --cta-b:#ebcb8b; --cta-edge:#d9b36e; --cta-ang:100deg;
  --tag-bg:#3a4556; --tag-ink:#a9d4e0; --eyebrow-ink:#88c0d0;
  --info:#81a1c1; --info-wash:#26303d; --info-line:#3f5062;
  --field-bg:#d8e0ec; --field-ink:#232a36; --field-dim:#5b6577;
  /* Nord is the coolest palette here and the default warn-wash ground was the most obviously wrong
     on it - a khaki slab in the middle of a blue-grey page. Same recipe as the vivid set: the
     palette's own accent washed into --sunk. */
  --todo-top:#2f4a5a; --todo-bot:#2a2440;
  --todo-edge:#4a5468; --todo-bar:#88c0d0; --todo-glow:#b48ead;
  /* Elevation: see the ladder in :root. */
  --sh:10 13 20; --sh-k:2.2; --rim:169 212 224; --rim-a:.11;
  --panel-2:#343d49; --panel-3:#38414d; --panel-4:#3b4551; --faint-up:var(--dim);
}
/* Twilight is no longer "the purple one" - it's the specific soft-indigo look Alex picked out of
   a reference screenshot, and it's the only palette that spends all five of the new token groups
   at once. Four things carry that look, and none of them are the base --accent:
     1. a near-white lavender ground (--bg) under white panels, with borders so light they read as
        separations rather than as lines;
     2. ONE two-hue call to action - burnt orange into plum, left to right (--cta-*). It is the
        only left-to-right ramp in the file, which is exactly why it reads as the button;
     3. the highlight card as indigo into teal (--hi-*) rather than a flat fill, so the one card
        that isn't white isn't just a colored rectangle either;
     4. saturated ink on the quiet things - kickers at --eyebrow-ink and tag pills at --tag-ink,
        both real indigo instead of a gray. Small type is where a pastel palette usually goes
        limp; these are the two places it doesn't get to.
   Every color that prints --panel on top was checked against it: the CTA's orange stop is the
   tight one at 4.5:1, which is why it's a burnt orange and not the reference's brighter one -
   at #f97316 white on it lands near 2.5:1 and the label stops being readable over the left third
   of the button. The teal end of the highlight card is 3.4:1 and carries no body text by
   layout - the number and the caption both sit over the indigo half. */
:root[data-palette="twilight"]{
  --bg:#efedfc; --panel:#ffffff; --sunk:#e7e4fa;
  --ink:#141030; --body:#2d2856; --dim:#534d7e; --faint:#6c6594;
  --line:#d8d4ef; --line-soft:#e5e2f6;
  --accent:#5040dc; --accent-ink:#392cb6; --accent-wash:#e9e7fe;
  --warn:#9c6208; --warn-wash:#fdf4e4; --warn-line:#e8c98f;
  --bad:#c42c46; --bad-wash:#fdecef; --bad-line:#f5bcc6;
  --good:#0b7a63; --good-wash:#e7f8f3; --good-line:#a9e2d3;
  --mark:#ffe9a3;
  --accent2:#7d4ae8; --good2:#177a4a; --warn2:#c98a1a; --bad2:#e04a86;
  --info:#3f6fe0; --info-wash:#eaf0fe; --info-line:#c2cef6;
  --field-bg:#ffffff; --field-ink:#141030; --field-dim:#534d7e;
  --hi-a:#5b53ea; --hi-b:#0f9d8e; --hi-ang:105deg;
  --cta-a:#cf4a15; --cta-b:#6a2c74; --cta-edge:#6a2c74; --cta-ang:100deg;
  --tag-bg:#e9e6fd; --tag-ink:#4236aa;
  --eyebrow-ink:#5040dc;
  /* Warm, but a wash rather than the slab it was: cream at the top of the panel fading to the
     same white as every other card by the bottom. The old flat --warn-wash over a panel this
     tall was the one thing on the page reading as tan. */
  --todo-top:#fdf5e9; --todo-bot:#ffffff;
  --todo-edge:#ead8bb; --todo-bar:#e89a2c; --todo-glow:#e8a54a;
}
:root[data-palette="twilight-dark"]{
  --bg:#13111f; --panel:#1c1930; --sunk:#171429;
  --ink:#ede8f5; --body:#c4beda; --dim:#8f88ac; --faint:#615a80;
  --line:#3e2f63; --line-soft:#332852;
  --accent:#b39ddb; --accent-ink:#cbb8e8; --accent-wash:#332852;
  --warn:#e8b968; --warn-wash:#3d3018; --warn-line:#5c4a28;
  --bad:#e0697a; --bad-wash:#3a2028; --bad-line:#5c3440;
  --good:#8fd9a8; --good-wash:#1e3428; --good-line:#325240;
  --mark:#4a3c1c;
  --accent2:#d2bdf0; --good2:#b0ecc4; --warn2:#f5d492;
  --info:#8fa8e8; --info-wash:#1e2440; --info-line:#34406b;
  --field-bg:#e0d9f0; --field-ink:#1b1730; --field-dim:#6d6490;
  /* The light Twilight above got its warm wash deliberately - cream over white still reads as
     paper. Inverted it does not: the same rule on this ground painted an olive-brown slab under
     violet cards, the one thing the vivid set was fixed away from. Indigo washing into --sunk,
     the recipe the vivid palettes use. */
  --todo-top:#2a2348; --todo-bot:#171429;
  --todo-edge:#3e2f63; --todo-bar:#b39ddb; --todo-glow:#b39ddb;
  /* Elevation: see the ladder in :root. */
  --sh:5 3 14; --sh-k:3.2; --rim:203 184 232; --rim-a:.13;
  --panel-2:#221e36; --panel-3:#27233c; --panel-4:#2c2841; --faint-up:var(--dim);
}
/* ---- the vivid set ----------------------------------------------------------------------------
   The quiet schemes above are ones where the second gradient stop is just a lighter shade of the
   first, so their buttons gain depth without changing hue. These spend that second stop on a
   DIFFERENT HUE instead - violet into magenta, cyan into mint - which is what turns a filled button from "a colored rectangle" into something with a
   ramp across it. They are dark because that's where a two-hue ramp has room to read.
   They also redefine the --todo-* ground (see .ov-todo): the default "tint the panel with the
   warning color" rule paints a large olive slab on a saturated dark palette, so these carry their
   own ground instead - a wash of the palette's OWN accent at the top fading into --sunk, which
   puts the panel in the same color family as the cards sitting on it.
   Everything else about them is a normal palette. If one is the keeper, the ramp is three
   tokens - it can be lifted into any of the others by editing --accent2/--good2/--warn2 alone. */
/* Aurora replaces an earlier warm "Ember" - a brown-grounded dark theme, which turns out to be the
   one thing a large tinted surface cannot survive: every wash on it reads as mud rather than as a
   color. So the vivid slot goes somewhere cold instead: deep slate-teal ground, cyan into
   mint. */
:root[data-palette="aurora"]{
  --bg:#071619; --panel:#0f2630; --sunk:#0b1e26;
  --ink:#e8f6f7; --body:#b6d4d9; --dim:#7fa3ab; --faint:#557880;
  --line:#1b3f4a; --line-soft:#16333c;
  --accent:#0e9fb8; --accent-ink:#5fd6e8; --accent-wash:#0f3340;
  --warn:#e0a02a; --warn-wash:#33280e; --warn-line:#574618;
  --bad:#f2556a; --bad-wash:#351520; --bad-line:#5c2636;
  --good:#3fbf6f; --good-wash:#0c2e22; --good-line:#1c5740;
  --mark:#16404a;
  --accent2:#4fd9c4; --good2:#74e39a; --warn2:#f2c661;
  --todo-top:#123c48; --todo-bot:#0b1e26;
  --todo-edge:#1b3f4a; --todo-bar:#0e9fb8; --todo-glow:#0e9fb8;
  --info:#3fa9d9; --info-wash:#0e2c3d; --info-line:#1c4358;
  --field-bg:#d3e6ea; --field-ink:#08222b; --field-dim:#4a6a72;
  /* Elevation: see the ladder in :root. */
  --sh:1 8 11; --sh-k:3.2; --rim:95 214 232; --rim-a:.12;
  --panel-2:#112b35; --panel-3:#14303b; --panel-4:#16353f; --faint-up:var(--dim);
}
/* ---- the added set, 2026-09-16 ------------------------------------------------------------------
   Built to sit beside Twilight rather than compete with it: clean near-neutral grounds, a text
   ramp that stays readable all the way down to --faint, and a two-HUE ramp on the filled controls
   so they keep the pop the rest of the file is built around. Light pair: Slate (blue into cyan)
   and Lagoon (teal into blue). Medium: Storm - mid-tone grounds lighter than any
   dark palette, so the page is soft rather than a dark room, with light ink and light accents.
   Filled controls print --panel, so on the medium pair the button is light and its label is the
   mid-tone ground, same as the dark palettes. */
:root[data-palette="slate"]{
  --bg:#dfe4ec; --panel:#ffffff; --sunk:#d7dde7;
  --ink:#0f172a; --body:#253247; --dim:#45526a; --faint:#626e85;
  --line:#c2cad8; --line-soft:#d6dce6;
  --accent:#2f5bd8; --accent-ink:#1f44b3; --accent-wash:#e5ecfd;
  --warn:#9a5806; --warn-wash:#fcf2e2; --warn-line:#ebcd9b;
  --bad:#c12a3b; --bad-wash:#fde9eb; --bad-line:#f0b8bf;
  --good:#12765a; --good-wash:#e3f4ed; --good-line:#a2d9c3;
  --mark:#fde68a;
  --accent2:#0b7894; --good2:#0e7569; --warn2:#b0470f; --bad2:#cc3468;
  --info:#2d6cb4; --info-wash:#e4edf8; --info-line:#b5cce8;
  --field-bg:#ffffff; --field-ink:#0f172a; --field-dim:#58647a;
  --hi-a:#2f5bd8; --hi-b:#0b9ab8;
  --tag-bg:#e2eafa; --tag-ink:#2849ae; --eyebrow-ink:#2f5bd8;
  /* Blue, not the cream every other light palette uses - a solid tint top to bottom so the white
     cards stand off it, and the one place Slate's identity is a whole surface rather than a line. */
  --todo-top:#cfdcf5; --todo-bot:#d9e2f0;
  --todo-edge:#a9bde3; --todo-bar:#2f5bd8; --todo-glow:#2f5bd8;
}
:root[data-palette="lagoon"]{
  --bg:#ebf4f5; --panel:#ffffff; --sunk:#e0eef0;
  --ink:#0a1e25; --body:#1f3d47; --dim:#41606a; --faint:#617d86;
  --line:#c5dbe0; --line-soft:#d9e9ec;
  --accent:#0a6f82; --accent-ink:#075465; --accent-wash:#ddf1f4;
  --warn:#955805; --warn-wash:#fbf2e1; --warn-line:#e8cc9c;
  --bad:#bd2e3e; --bad-wash:#fce9eb; --bad-line:#eeb9c0;
  --good:#1a7443; --good-wash:#e2f3e8; --good-line:#a5d6b8;
  --mark:#fbe38e;
  --accent2:#2a5cc6; --good2:#0f7064; --warn2:#ab4812; --bad2:#c83a66;
  --info:#2b69ad; --info-wash:#e4edf8; --info-line:#b5cbe7;
  --field-bg:#ffffff; --field-ink:#0a1e25; --field-dim:#526f78;
  --hi-a:#0a6f82; --hi-b:#2a5cc6;
  --tag-bg:#dcf0f3; --tag-ink:#085f70; --eyebrow-ink:#0a6f82;
  --todo-top:#fcf4e7; --todo-bot:#ffffff;
  --todo-edge:#ecd9b8; --todo-bar:#d9861a; --todo-glow:#e39a35;
}
:root[data-palette="storm"]{
  --bg:#2f3746; --panel:#3b4456; --sunk:#343d4d;
  --ink:#f4f7fc; --body:#d8dfea; --dim:#b1bbcb; --faint:#95a0b3;
  --line:#536077; --line-soft:#475369;
  --accent:#86baf6; --accent-ink:#abd0fa; --accent-wash:#405372;
  --warn:#f0c26c; --warn-wash:#4a4533; --warn-line:#6d6446;
  --bad:#f7a3a8; --bad-wash:#533d48; --bad-line:#795562;
  --good:#8edbad; --good-wash:#35514b; --good-line:#517266;
  --mark:#645a2c;
  --accent2:#86e3e8; --good2:#aeebc6; --warn2:#f7d893; --bad2:#f9b9c6;
  --info:#97b9ee; --info-wash:#394962; --info-line:#566a86;
  --field-bg:#dfe6f0; --field-ink:#1b2230; --field-dim:#586377;
  --hi-a:#86baf6; --hi-b:#6fd6dc;
  --tag-bg:#48566e; --tag-ink:#c0dafa; --eyebrow-ink:#a3c8f7;
  --todo-top:#43587a; --todo-bot:#343d4d;
  --todo-edge:#536077; --todo-bar:#86baf6; --todo-glow:#86baf6;
  /* Elevation: see the ladder in :root. */
  --sh:12 16 24; --sh-k:2.2; --rim:171 208 250; --rim-a:.10;
  --panel-2:#3e485a; --panel-3:#414c60; --panel-4:#445064; --faint-up:var(--dim);
}
/* Obsidian Razor (2026-10-04) and Obsidian Medium (2026-10-05): graphite, near-neutral, one blue
   accent. The colour blocks make each a normal palette; what makes them RAZOR - gradient hairline
   edges, the specular streak, sunk wells, Geist - is the "razor finish" block at the end of the
   stylesheet. It matches [data-palette^="obsidian"], so any palette named obsidian-* wears the
   finish, and the --razor-* tokens are all a new one has to supply. Every other palette renders
   exactly as before. */
:root[data-palette^="obsidian"]{
  /* Geist, served by Loom itself (web/FontAssets.h); the system stacks stay behind it. */
  --sans:"Geist",system-ui,-apple-system,"Segoe UI",Roboto,"Helvetica Neue",sans-serif;
  --mono:"Geist Mono",ui-monospace,SFMono-Regular,"SF Mono",Menlo,Consolas,monospace;
  /* The hairlines are white/black over whatever fill sits under them, so they are shared. */
  --razor-edge:linear-gradient(180deg,rgba(255,255,255,.22),rgba(255,255,255,.05) 28%,
    rgba(255,255,255,.02) 72%,rgba(255,255,255,.07));
  --razor-edge-hi:linear-gradient(180deg,rgba(255,255,255,.32),rgba(255,255,255,.08) 28%,
    rgba(255,255,255,.03) 72%,rgba(255,255,255,.10));
  --razor-key-edge:linear-gradient(180deg,rgba(255,255,255,.30),rgba(255,255,255,.05) 50%,rgba(0,0,0,.5));
  --razor-lit-edge:linear-gradient(180deg,rgba(255,255,255,.65),rgba(255,255,255,.10) 45%,rgba(0,0,0,.40));
  --razor-fill:linear-gradient(180deg,#4c83ee,#2454b3);
  /* Text on graphite keys, pills and wells. Resolved here, at :root, so a surface that ever
     re-inks its own contents (dark text on a light card) does not drag the keys on it along. */
  --razor-key-ink:var(--body); --razor-key-ink-hi:var(--ink); --razor-well-ink:var(--ink);
  /* Jot cards and TODO rows. Plain surface by default; a palette can swap in a texture. Every
     layer but the last carries its own padding-box, so nothing paints over the hairline edge. */
  --razor-card:var(--razor-surface); --razor-card-up:var(--razor-surface-up);
}
:root[data-palette="obsidian"]{
  --bg:#101216; --panel:#1a1d22; --sunk:#0e1013;
  --ink:#f2f4f7; --body:#e6e9ee; --dim:#a0a7b2; --faint:#8a919d;
  --line:#2a2f37; --line-soft:#0c0e11;
  --accent:#2f6feb; --accent-ink:#8fb4ff; --accent-wash:#172440;
  --warn:#e0a458; --warn-wash:#262016; --warn-line:#56432a;
  --bad:#ff8080; --bad-wash:#2a1819; --bad-line:#5e2f2f;
  --good:#3ddc84; --good-wash:#13251b; --good-line:#245238;
  --mark:#4a4220;
  --accent2:#4c83ee; --good2:#8fe8b4; --warn2:#f0c288; --bad2:#ffa0a0;
  --info:#7fa2f0; --info-wash:#172238; --info-line:#2c3c5e;
  --field-bg:#dfe3ea; --field-ink:#14171b; --field-dim:#5d6470;
  --tag-bg:#22262d; --tag-ink:#c4cad3; --eyebrow-ink:#8a919d;
  --todo-top:#1b2333; --todo-bot:#15181d;
  --todo-edge:#2a2f37; --todo-bar:#2f6feb; --todo-glow:#2f6feb;
  /* Elevation: see the ladder in :root. The well is the razor one - a dark inset plus a 1px
     catch-light under the lip - and it is a ladder token, so pressed buttons sink the same way. */
  --sh:0 0 0; --sh-k:3.2; --rim:255 255 255; --rim-a:.06;
  --panel-2:#1f2329; --panel-3:#23272e; --panel-4:#272c33; --faint-up:var(--dim);
  --sunk-shadow:inset 0 2px 4px rgba(0,0,0,.55),0 1px 0 rgba(255,255,255,.07);
  --razor-ground:radial-gradient(120% 75% at 50% -12%,#1e232b,#101216 55%,#0b0c0f);
  --razor-side:linear-gradient(180deg,#171a1f,#111317);
  --razor-top:linear-gradient(180deg,#1b1f25,#15181c);
  --razor-surface:linear-gradient(180deg,#1e2228,#15181d);
  --razor-surface-up:linear-gradient(180deg,#232830,#191c22);
  --razor-dialog:linear-gradient(180deg,#14171b,#0f1115);
  --razor-well:linear-gradient(180deg,#0a0c0f,#121519);
  --razor-key:linear-gradient(180deg,#2a2f37,#1b1f25);
  --razor-key-hover:linear-gradient(180deg,#30363f,#20242b);
  --razor-raised:linear-gradient(180deg,#2d323b,#1f2329);
  --razor-pill:linear-gradient(180deg,#1c2026,#14171b);
  --razor-knob:linear-gradient(180deg,#3b414a,#252a31);
  --razor-lift:inset 0 1px 0 rgba(255,255,255,.05),0 1px 0 rgba(0,0,0,.6),
    0 10px 20px -10px rgba(0,0,0,.6),0 30px 60px -24px rgba(0,0,0,.8);
  --razor-key-lift:inset 0 1px 0 rgba(255,255,255,.08),0 1px 1px rgba(0,0,0,.6),0 8px 18px -8px rgba(0,0,0,.8);
  --razor-glow:rgba(47,111,235,.55); --razor-ring:rgba(47,111,235,.22);
}
/* The same graphite lifted to Storm's lightness: a soft room rather than a dark one. The shadows
   ease off with it - over a mid-tone ground the dark palette's black would read as soot. */
:root[data-palette="obsidian-medium"]{
  --bg:#30343b; --panel:#4a5059; --sunk:#2a2e34;
  --ink:#f6f8fa; --body:#e8ebf0; --dim:#cdd2da; --faint:#b8bfc9;
  --line:#626873; --line-soft:#24272c;
  --accent:#6f9df3; --accent-ink:#c3d7fd; --accent-wash:#455673;
  --warn:#f0c26c; --warn-wash:#4a4533; --warn-line:#6d6446;
  --bad:#f7a3a8; --bad-wash:#533d48; --bad-line:#795562;
  --good:#8edbad; --good-wash:#35514b; --good-line:#517266;
  --mark:#645a2c;
  --accent2:#9dbff8; --good2:#aeebc6; --warn2:#f7d893; --bad2:#f9b9c6;
  --info:#97b9ee; --info-wash:#394962; --info-line:#566a86;
  --field-bg:#a9acb0; --field-ink:#16191f; --field-dim:#40464f;
  --tag-bg:#5a606b; --tag-ink:#dde2e9; --eyebrow-ink:#b9c0ca;
  --todo-top:#4b5159; --todo-bot:#454b53;
  --todo-edge:#626873; --todo-bar:#6f9df3; --todo-glow:transparent;
  /* Elevation: see the ladder in :root. */
  --sh:10 12 16; --sh-k:2.2; --rim:255 255 255; --rim-a:.08;
  --panel-2:#4f555e; --panel-3:#535963; --panel-4:#575e68; --faint-up:var(--dim);
  --sunk-shadow:inset 0 2px 4px rgba(0,0,0,.4),0 1px 0 rgba(255,255,255,.08);
  --razor-ground:radial-gradient(120% 75% at 50% -12%,#42474f,#2e3238 55%,#282b31);
  --razor-side:linear-gradient(180deg,#3e434b,#3a3f46);
  --razor-top:linear-gradient(180deg,#41464e,#3c4148);
  --razor-surface:linear-gradient(180deg,#4b5159,#454b53);
  --razor-surface-up:linear-gradient(180deg,#555b65,#4a5059);
  --razor-dialog:linear-gradient(180deg,#464a52,#3b3f46);
  --razor-well:linear-gradient(180deg,#2e3238,#33373e);
  --razor-key:linear-gradient(180deg,#5d646f,#4c525c);
  --razor-key-hover:linear-gradient(180deg,#656c78,#525963);
  --razor-raised:linear-gradient(180deg,#606773,#50565f);
  --razor-pill:linear-gradient(180deg,#575d67,#4a5059);
  --razor-knob:linear-gradient(180deg,#6f7782,#575e68);
  --razor-lift:inset 0 1px 0 rgba(255,255,255,.06),0 1px 0 rgba(0,0,0,.35),
    0 10px 20px -10px rgba(0,0,0,.4),0 30px 60px -24px rgba(0,0,0,.5);
  --razor-key-lift:inset 0 1px 0 rgba(255,255,255,.10),0 1px 1px rgba(0,0,0,.4),0 8px 18px -8px rgba(0,0,0,.55);
  --razor-glow:rgba(76,131,238,.5); --razor-ring:rgba(111,157,243,.28);
  /* BRUSHED GRAPHITE, cards only, on a plain ground: the cards read as metal plates. Three
     layers over a card ramp a step brighter than the panels: grain - fractal noise stretched
     about 250:1 along x, which is what turns noise into the long fine scratches of a brushed
     finish - then an off-axis sheen band, the anisotropic highlight brushed metal throws, then
     the ramp. The grain is a grey wash at 16%, so it shades both ways around the base rather
     than lightening it. */
  --razor-grain:url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' width='640' height='320'%3E%3Cfilter id='b'%3E%3CfeTurbulence type='fractalNoise' baseFrequency='0.0035 0.9' numOctaves='3' seed='11' stitchTiles='stitch'/%3E%3CfeColorMatrix values='1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 0 0 0 0 .16'/%3E%3C/filter%3E%3Crect width='100%25' height='100%25' filter='url(%23b)'/%3E%3C/svg%3E") 0 0/640px 320px;
  --razor-card:var(--razor-grain) padding-box,
    linear-gradient(100deg,rgba(255,255,255,0) 18%,rgba(255,255,255,.07) 42%,rgba(255,255,255,0) 66%) padding-box,
    linear-gradient(180deg,#60656d,#4d5259);
  --razor-card-up:var(--razor-grain) padding-box,
    linear-gradient(100deg,rgba(255,255,255,0) 18%,rgba(255,255,255,.10) 42%,rgba(255,255,255,0) 66%) padding-box,
    linear-gradient(180deg,#666b74,#52575f);
}
/* Synapse, light and dark (2026-12-22): the look of the Synapse map for the whole page. Violet into
   cyan on the filled controls, magenta into violet on the one call to action, and mint, gold and rose
   for the states, as on the map. The light one keeps the rail at night, so it borrows the dark tokens
   there: that is what makes the two a pair, and what sets it apart from Twilight. Their gradient
   grounds are the "synapse grounds" block near the end of the stylesheet. */
:root[data-palette^="synapse"]{
  --sans:"Geist",system-ui,-apple-system,"Segoe UI",Roboto,"Helvetica Neue",sans-serif;
  --mono:"Geist Mono",ui-monospace,SFMono-Regular,"SF Mono",Menlo,Consolas,monospace;
  --r:11px;
}
:root[data-palette="synapse"]{
  --bg:#e9eefb; --panel:#ffffff; --sunk:#dfe6f8;
  --ink:#0d1240; --body:#262e5c; --dim:#4a5583; --faint:#626d99;
  --line:#c3cdec; --line-soft:#d8dff4;
  --accent:#5a3fe0; --accent-ink:#4329bd; --accent-wash:#e6e2ff;
  --warn:#935400; --warn-wash:#fdf1dc; --warn-line:#eac98f;
  --bad:#c02450; --bad-wash:#fde8ee; --bad-line:#f2b5c6;
  --good:#0a7560; --good-wash:#dff7f0; --good-line:#97dcca;
  --mark:#ffe59a;
  --accent2:#0a70b8; --good2:#0a6c8c; --warn2:#b0470f; --bad2:#a3218f;
  --info:#1b67c4; --info-wash:#e0edfd; --info-line:#aecbf0;
  --field-bg:#ffffff; --field-ink:#0d1240; --field-dim:#4a5583;
  --hi-a:#6a3dff; --hi-b:#0b9ac8;
  --cta-a:#b3208a; --cta-b:#5a3fe0; --cta-edge:#5a3fe0; --cta-ang:100deg;
  --tag-bg:#dff1fb; --tag-ink:#0b5a8e; --eyebrow-ink:#5a3fe0;
  --todo-top:#d9d3ff; --todo-bot:#c9ebf8;
  --todo-edge:#b0b6ee; --todo-bar:#5a3fe0; --todo-glow:#5a3fe0;
  --sh:22 24 84; --sh-k:1.1;
}
:root[data-palette="synapse-dark"],:root[data-palette="synapse"] #side{
  --bg:#070b1c; --panel:#121739; --sunk:#0c102b;
  --ink:#f2f6ff; --body:#cdd8f0; --dim:#9daed2; --faint:#7e8dba;
  --line:#2f3b70; --line-soft:#222c58;
  --accent:#a78bff; --accent-ink:#c4b3ff; --accent-wash:#272065;
  --warn:#ffc575; --warn-wash:#33264a; --warn-line:#63506f;
  --bad:#ff8da0; --bad-wash:#3a1a42; --bad-line:#6b3260;
  --good:#58f2c8; --good-wash:#0d3444; --good-line:#1e5f66;
  --mark:#4a3a86;
  --accent2:#62d0ff; --good2:#8ff0ff; --warn2:#ffdba6; --bad2:#ff9ad8;
  --info:#7cc0ff; --info-wash:#13285a; --info-line:#2b4a8a;
  --field-bg:#d9e0f7; --field-ink:#0d1240; --field-dim:#4a5583;
  --hi-a:#8b5cff; --hi-b:#19b3ff;
  --cta-a:#ff8fd2; --cta-b:#a78bff; --cta-edge:#a78bff; --cta-ang:100deg;
  --tag-bg:#1b2a5e; --tag-ink:#a5defc; --eyebrow-ink:#8fdcff;
  --todo-top:#2a2078; --todo-bot:#0c2f56;
  --todo-edge:#3d4a8c; --todo-bar:#8b5cff; --todo-glow:#6f6bff;
  --sh:1 3 14; --sh-k:3.2; --rim:170 200 255; --rim-a:.13;
  --panel-2:#171d45; --panel-3:#1b224f; --panel-4:#202859; --faint-up:var(--dim);
}
*{box-sizing:border-box}
/* THE SHELL IS A SIDEBAR + A COLUMN. #shell owns the viewport as a flex ROW: a fixed-width rail
   on the left, and everything else in a column beside it. Inside that column the topbar is a
   fixed-size flex item and main is the one flexible item that soaks up whatever's left, which
   makes #list's height exact and self-adjusting - no magic "100vh minus header" number to keep in
   sync by hand, and no ambiguity between the document and #list about which one actually scrolls
   (that ambiguity is what made the wheel randomly do nothing depending on which element the
   browser picked).

   Why a rail and not the tab strip this had before: the tabs were four items that never grow,
   parked in a full-width bar that spent the other 80% of its pixels on nothing. Vertically they
   cost no horizontal room worth having on a wide screen, they can carry an icon and a count
   without crowding, and the rail gives the persistent chrome (identity at the top, the two create
   actions, connection state and theme at the very bottom) somewhere to live that isn't competing
   with the content column for the top edge. */
html,body{height:100%;overflow:hidden}
body{margin:0;background:var(--bg);color:var(--body);font:14px/1.55 var(--sans);
  -webkit-font-smoothing:antialiased}
#shell{display:flex;height:100%}
#mainwrap{flex:1;min-width:0;display:flex;flex-direction:column}
::selection{background:var(--accent-wash)}

/* ---------- sidebar ---------- */
#side{width:236px;flex:none;background:var(--panel);border-right:1px solid var(--line);
  display:flex;flex-direction:column;padding:16px 12px 12px;z-index:30}
.brand{font-size:16px;font-weight:600;letter-spacing:-.01em;color:var(--ink);
  display:flex;align-items:center;gap:10px;padding:0 6px;margin-bottom:22px}
.brand img{width:38px;height:38px;border-radius:10px;display:block;flex:none}
.brand button{background:none;border:0;padding:0;margin-left:auto;cursor:pointer;
  color:var(--faint);display:flex;align-items:center;border-radius:5px}
.brand button:hover{color:var(--dim);background:var(--sunk)}
.brand button svg{width:15px;height:15px}

/* The two ways to add something, kept side by side so neither reads as the "real" one - a memory
   and a TODO are both just a jot, so creating either is one click away from anywhere, not buried
   a tab down in Search's filter bar. Full-width in the rail: these are the only saturated fills
   on the page, which is the whole point - the eye should land on them first. */
.side-cta{display:flex;flex-direction:column;gap:7px;margin:4px 0 0;padding:0 2px}
/* .btn in the selector on purpose - a bare `.side-cta button` ties with `button.btn{width:auto}`
   on specificity and loses on source order, which is exactly how these ended up auto-width. */
.side-cta button.btn{width:100%;justify-content:center;padding:9px 12px;font-size:13px}

/* Connection state and theme, pinned to the floor of the rail. Both are things you check or
   change rarely and want out of the reading path entirely - the old header put them in the same
   band as the content headings, where they read as content. */
.side-foot{margin-top:auto;padding:12px 6px 2px;border-top:1px solid var(--line-soft);
  display:flex;flex-direction:column;gap:10px}
#palette-select{width:100%;font:11px var(--mono);color:var(--dim);background:var(--panel);
  border:1px solid var(--line);border-radius:6px;padding:6px 7px;cursor:pointer}

/* ---------- about / help ---------- */
/* Rung 5. A dialog is the one thing above EVERYTHING, and this is the only place in the file
   where that is stated once for all of them rather than per id.
   A DIALOG DOES NOT CLIMB THE SURFACE the way a raised card does, even on a dark palette. It
   opens over a dimmed backdrop, which already separates it from the whole page far harder
   than a lighter panel could - and it holds the largest block of small print in the app, so
   the climb would be paying contrast for separation that is already bought. */
dialog{box-shadow:var(--e5)}
dialog#about,dialog#agent-dialog{border:1px solid var(--line);border-radius:var(--r);padding:0;
  width:min(420px,90vw);background:var(--panel);color:var(--body);overflow:hidden}
dialog#about::backdrop,dialog#agent-dialog::backdrop{background:rgba(0,0,0,.45)}
/* The artwork gets a frame instead of being the dialog's full-bleed lid. width:100% stretched a
   fixed-aspect asset to whatever the dialog happened to be - and widening the help made it worse -
   so it now sits at its natural size, shrinking on a narrow window but never scaling up past it. */
.abouthero{background:var(--figure-ground);padding:20px;display:flex;justify-content:center}
dialog#about .abouthero img{display:block;width:auto;height:auto;max-width:100%}
dialog#about .body,dialog#agent-dialog .body{padding:18px 20px 20px}
dialog#about h2,dialog#agent-dialog h2{font:600 16px var(--sans);color:var(--ink);margin:0 0 6px}
dialog#about p,dialog#agent-dialog p{margin:0 0 14px;color:var(--dim);font-size:13.5px;
  line-height:1.55}
dialog#about button.btn{width:100%}
/* Expanded from a short blurb into a real help doc - wider, and everything (the full image, not
   just a cropped strip, plus all the text) scrolls together as one document rather than the image
   being pinned as a separate banner. The dialog itself is the one scroll container.
   IMPORTANT: never put `display:` on a bare `dialog#about{...}` rule - an id selector beats the
   UA stylesheet's own `dialog:not([open]){display:none}` on specificity, which keeps the dialog
   rendered (and blocking the page) even while closed. That exact bug shipped once already. */
dialog#about{width:min(800px,94vw);max-height:84vh;overflow-y:auto}
/* This is a document, not a tooltip: a 560px column of 13.5px/1.55 text with 20px of side padding
   read as a wall. Wider measure, more air around it, and looser leading - the shared
   about/agent-dialog rules above stay where they are so widening the help doesn't quietly
   restyle the agent brief, which is a fixed-width code block and wants none of this. */
dialog#about .body{padding:26px 32px 30px}
dialog#about .body:focus{outline:0}
dialog#about p{font-size:14px;line-height:1.72;margin:0 0 18px}
dialog#about h3{font:600 12px var(--sans);text-transform:uppercase;letter-spacing:.05em;
  color:var(--dim);margin:26px 0 8px}
dialog#about h3:first-of-type{margin-top:4px}
dialog#about b{color:var(--ink);font-weight:600}
dialog#about code{font:11.5px var(--mono);background:var(--sunk);color:var(--accent-ink);
  padding:1px 5px;border-radius:4px}
dialog#agent-dialog{width:min(640px,92vw)}
dialog#attention-dialog{border:1px solid var(--line);border-radius:var(--r);padding:0;
  width:min(640px,92vw);max-height:86vh;background:var(--panel);color:var(--body);overflow-y:auto}
dialog#attention-dialog::backdrop{background:rgba(0,0,0,.45)}
dialog#attention-dialog .body{padding:18px 20px 20px}
dialog#attention-dialog h2{font:600 16px var(--sans);color:var(--ink);margin:0 0 6px}
dialog#attention-dialog p{margin:0 0 14px;color:var(--dim);font-size:13.5px;line-height:1.55}
dialog#attention-dialog .promptbox{max-height:min(40vh,340px);overflow-y:auto}
#attention-list, #attention-files{max-height:min(30vh,260px);overflow-y:auto;
  border:1px solid var(--line);border-radius:8px;padding:2px 12px;margin-bottom:14px;
  background:var(--sunk)}
#attention-files:empty{display:none}
#attention-list .ov-arow, #attention-files .ov-arow{padding:8px 0}
#attention-list .ov-arow:last-child, #attention-files .ov-arow:last-child{border-bottom:0}
.attn-dismiss{flex:none;background:none;border:1px solid var(--line);border-radius:6px;
  color:var(--faint);font-size:11px;padding:3px 8px;cursor:pointer}
.attn-dismiss:hover{color:var(--bad);border-color:var(--bad-line)}
/* Ingest is the affirmative action a pending file gets, so it earns the accent rather than the
   neutral-until-hovered treatment Dismiss uses - there is no "harmless default" reading of this
   one the way there is for dropping a triage flag. */
.attn-ingest{flex:none;background:none;border:1px solid var(--accent-line,var(--line));
  color:var(--accent-ink);font-size:11px;padding:3px 8px;border-radius:6px;cursor:pointer;
  font-weight:600}
.attn-ingest:hover{background:var(--accent-wash)}
.attn-ingest:disabled{opacity:.5;cursor:default}

/* ---------- history ----------
   A change is a row, not a card: you scan history looking for one moment, so the shape that helps
   is a dense uniform list with the verb and the time in fixed columns. The jot cards are for
   deciding what to read; this is for deciding what to put back. */
.hrow{display:flex;align-items:center;gap:11px;padding:9px 11px;border:1px solid var(--line);
  border-radius:8px;margin-bottom:6px;background:var(--panel)}
.hrow:hover{border-color:var(--dim)}
.hrow.sel{border-color:var(--bad);background:var(--bad-wash)}
.hop{flex:none;width:62px;font:9.5px var(--mono);text-transform:uppercase;letter-spacing:.06em;
  font-weight:700;text-align:center;padding:3px 0;border-radius:4px}
.hop.put{background:var(--accent-wash);color:var(--accent-ink)}
.hop.new{background:var(--good-wash);color:var(--good)}
.hop.del{background:var(--bad-wash);color:var(--bad)}
/* One act that rewrote many jots - a tag merge. It gets its own color because the thing you can do
   with it is different: undo the OPERATION, not this one version of one record. */
.hop.txn{background:var(--warn-wash);color:var(--warn)}
.hrow.txnrow{border-color:var(--warn-line)}
.htxn-toggle{flex:none;background:none;border:0;color:var(--faint);cursor:pointer;font:11px var(--mono);
  padding:2px 4px}
.htxn-toggle:hover{color:var(--ink)}
/* The members of a group, indented under it and quieter than it - the group is the act, these are
   just what it touched. */
.htxn-members{margin:-2px 0 8px 34px;border-left:2px solid var(--line);padding-left:10px}
.htxn-members .hrow{margin-bottom:4px;background:var(--sunk)}
.horigin{opacity:.75}
.hmain{flex:1;min-width:0}
.hname{font-size:13px;font-weight:600;color:var(--ink);overflow:hidden;text-overflow:ellipsis;
  white-space:nowrap}
.hname.gone{color:var(--faint);text-decoration:line-through}
.hsum{font-size:11.5px;color:var(--faint);overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.hmeta{flex:none;font:10.5px var(--mono);color:var(--faint);text-align:right;min-width:104px}
.hmeta b{display:block;color:var(--dim);font-weight:400}
/* Sits where the Restore button would be, on the one row per jot where clicking it would write
   back exactly what's already there. */
.hcurrent{font:11px var(--sans);color:var(--faint);font-style:italic;padding:5px 2px}
.hacts{flex:none;display:flex;align-items:center;gap:6px}
.hacts input[type=checkbox]{width:auto;margin:0}
.hseq{font:10px var(--mono);color:var(--faint);flex:none;min-width:34px;text-align:right}
/* The purge banner is the one thing on this page that must not be mistaken for chrome. */
.purgebanner{border:1px solid var(--bad-line);background:var(--bad-wash);border-radius:var(--r);
  padding:14px 16px;margin-bottom:16px}
.purgebanner h3{margin:0 0 6px;font-size:14px;color:var(--bad)}
.purgebanner p{margin:0 0 10px;font-size:12.5px;color:var(--body);line-height:1.5}
.purgebar{position:sticky;bottom:0;display:flex;align-items:center;gap:10px;padding:11px 14px;
  border:1px solid var(--bad-line);background:var(--bad-wash);border-radius:var(--r);
  margin-top:12px;font-size:12.5px;color:var(--body)}
.purgebar button{margin-left:auto}
dialog#purge-dialog{border:1px solid var(--line);border-radius:var(--r);padding:0;
  width:min(680px,94vw);max-height:86vh;background:var(--panel);color:var(--body);overflow-y:auto}
dialog#purge-dialog::backdrop{background:rgba(0,0,0,.5)}
dialog#purge-dialog .body{padding:18px 20px 20px}
dialog#purge-dialog h2{font:600 16px var(--sans);color:var(--ink);margin:0 0 6px}
dialog#purge-dialog p{margin:0 0 12px;color:var(--dim);font-size:13.5px;line-height:1.55}
.purgesteps{background:var(--sunk);border:1px solid var(--line);border-radius:8px;padding:12px 14px;
  font:11.5px/1.6 var(--mono);color:var(--body);white-space:pre-wrap;max-height:38vh;
  overflow-y:auto;margin-bottom:12px}

/* ---------- access list ---------- */
/* watch-dialog (edit the watched-paths list) shares every one of these base rules - same sizing,
   same chrome - rather than repeating them for a dialog that's really the same shape. */
dialog#acl-dialog, dialog#watch-dialog{border:1px solid var(--line);border-radius:var(--r);padding:0;
  width:min(560px,92vw);background:var(--panel);color:var(--body);overflow:hidden}
dialog#acl-dialog::backdrop, dialog#watch-dialog::backdrop{background:rgba(0,0,0,.45)}
dialog#acl-dialog .body, dialog#watch-dialog .body{padding:18px 20px 20px}
dialog#acl-dialog h2, dialog#watch-dialog h2{font:600 16px var(--sans);color:var(--ink);margin:0 0 6px}
dialog#acl-dialog p, dialog#watch-dialog p{margin:0 0 14px;color:var(--dim);font-size:13.5px;line-height:1.55}
.aclswitch{display:flex;align-items:center;gap:10px;padding:11px 13px;border-radius:8px;
  background:var(--sunk);margin-bottom:14px}
.aclswitch input{width:auto;margin:0;flex:none}
/* The bare `label` rule is a 10px mono all-caps field caption for the editor. This one is a
   sentence you read, so it opts out of every part of that. */
.aclswitch label{display:inline;font:600 13.5px var(--sans);color:var(--ink);cursor:pointer;
  text-transform:none;letter-spacing:normal}
.aclswitch .sub{margin-left:auto;font:11px var(--mono);color:var(--faint)}
.aclrules{display:flex;flex-direction:column;gap:6px;margin-bottom:12px;max-height:34vh;
  overflow-y:auto}
.aclrule{display:flex;align-items:center;gap:9px;padding:7px 9px;border:1px solid var(--line);
  border-radius:7px}
.aclrule .r{font:12px var(--mono);color:var(--ink);flex:none}
.aclrule .n{font-size:12px;color:var(--faint);flex:1;min-width:0;overflow:hidden;
  text-overflow:ellipsis;white-space:nowrap}
/* The rule covering the caller is marked, because "am I about to lock myself out" is the only
   question anybody actually has while looking at this list. */
.aclrule.self{border-color:var(--good-line);background:var(--good-wash)}
.aclrule .me{font:9.5px var(--mono);text-transform:uppercase;letter-spacing:.06em;
  color:var(--good);font-weight:700;flex:none}
.aclrule button{flex:none;background:none;border:0;color:var(--faint);cursor:pointer;
  font-size:15px;line-height:1;padding:0 2px}
.aclrule button:hover{color:var(--bad)}
/* Copy isn't a destructive action like the × next to it, so it gets its own hover color rather
   than inheriting the remove button's red - turning red on hover would read as a warning. */
.aclrule button.copy{font-size:11px;color:var(--faint)}
.aclrule button.copy:hover{color:var(--accent-ink)}
.aclempty{color:var(--faint);font-size:12.5px;padding:10px 2px}
.aclcaller{display:flex;align-items:center;gap:8px;margin-bottom:12px;font-size:12.5px;
  color:var(--dim)}
.aclcaller b{font:12px var(--mono);color:var(--ink);font-weight:600}
.aclcaller button{margin-left:auto}
.aclerr{background:var(--bad-wash);border:1px solid var(--bad-line);color:var(--bad);
  border-radius:7px;padding:9px 11px;font-size:12.5px;line-height:1.5;margin-bottom:12px}
.aclerr .row{margin-top:9px}
.aclnote{font-size:12px;color:var(--faint);line-height:1.5;margin:0 0 14px}
dialog#agent-dialog .promptbox{max-height:min(50vh,460px);overflow-y:auto}
dialog#agent-dialog .row button{flex:1}

/* Sized for the minimal view (summary + priority/due) that's on screen by default - the full
   editor still fits fine at this width once "More fields" is open, it just isn't the width the
   dialog is optimized to look tight and clean at. */
/* The dialog element itself defaults to overflow:auto in the UA stylesheet, so with #detail
   ALSO scrolling (.pane, overflow-y:auto) the same overflowing content had two independent
   scrollbars fighting over it. overflow:hidden here leaves #detail as the one scroll container. */
/* THE DIALOG HAD NO BACKGROUND AT ALL. dialog#about sets one; this one never did, so it fell
   through to the UA stylesheet's Canvas - stark white in all twelve palettes, including the dark
   ones where it framed dark cards in a hard white border. It now takes --bg, the same ground the
   Overview panels sit on, so the dialog reads as a surface of the theme rather than a hole
   punched through it. Cards (.dsect) sit on --panel above it; the text boxes are white islands
   with dark ink, which is the one place a light surface belongs in a dark theme - a field you
   type into should look like paper whatever the app around it is doing. */
dialog#detail-dialog{border:1px solid var(--line);border-radius:var(--r);padding:0;overflow:hidden;
  width:min(640px,94vw);max-height:88vh;position:relative;
  background:var(--bg);color:var(--body);transition:width .18s ease}
/* Opening "More details" widens the dialog by half. The body of a jot is usually the longest text
   in it, and 640px was a column sized for a summary and a due date - fine until the details field
   is on screen, at which point every line wraps early. 96vw rather than 94 so the wide state can
   actually use a narrow screen instead of being clamped back to the same width. */
dialog#detail-dialog.wide{width:min(960px,96vw)}
@media(prefers-reduced-motion:reduce){dialog#detail-dialog{transition:none}
  /* The lift still happens, it just arrives instantly. */
  .mcard,.ov-trow{transition:none}}
dialog#detail-dialog::backdrop{background:rgba(0,0,0,.45)}
dialog#detail-dialog #detail{max-height:88vh;padding-right:56px}
/* right:24px, not 12: when the dialog does scroll, its bar runs down the right edge under the X,
   and a classic 15px scrollbar sat three pixels under the button. 24 clears it. */
dialog#detail-dialog .dclose{position:absolute;top:12px;right:24px;width:28px;height:28px;
  border-radius:8px;border:1px solid transparent;background:none;color:var(--dim);cursor:pointer;
  display:flex;align-items:center;justify-content:center;z-index:1}
dialog#detail-dialog .dclose svg{width:13px;height:13px}
dialog#detail-dialog .dclose:hover{background:var(--sunk);color:var(--ink)}
.brand .mk{width:15px;height:15px;flex:none;opacity:.9}
.live{display:flex;align-items:center;gap:7px;font-size:11.5px;color:var(--dim)}
.dot{width:7px;height:7px;border-radius:50%;background:var(--good);flex:none}
.dot.off{background:var(--bad)}
/* Connection state and the access list share a row at the floor of the rail. They belong together:
   both answer "can I talk to this thing, and who else can" - and the shield only means anything
   next to something that says the service is up. */
.footrow{display:flex;align-items:center;gap:8px}
.footrow #live-slot{flex:1;min-width:0}
.shieldbtn{flex:none;width:26px;height:26px;border-radius:7px;border:1px solid transparent;
  background:none;color:var(--faint);cursor:pointer;display:flex;align-items:center;
  justify-content:center;padding:0}
.shieldbtn svg{width:14px;height:14px}
.shieldbtn:hover{background:var(--sunk);color:var(--ink);border-color:var(--line)}
/* On is not a colour change alone - the icon swaps to a closed shackle. A colour-only state is one
   a colour-blind reader has to take on trust, and this is the control that decides who can reach
   the service. */
.shieldbtn.on{color:var(--good);background:var(--good-wash);border-color:var(--good-line)}

/* ---------- topbar ----------
   Deliberately thin and mostly empty. The search field is the only thing here that's used every
   session, so it gets the left edge and real width; the corpus counters sit right, quiet and
   monospaced, as a readout rather than a headline. */
#topbar{display:flex;align-items:center;gap:16px;padding:0 26px;height:60px;flex:none;
  border-bottom:1px solid var(--line);background:var(--panel);z-index:20}
.stats{margin-left:auto;display:flex;gap:18px;align-items:center}
.stat{display:flex;align-items:baseline;gap:5px}
.stat b{font:12px/1.2 var(--mono);color:var(--ink);font-weight:600}
.stat span{font-size:9.5px;text-transform:uppercase;letter-spacing:.09em;color:var(--faint)}

/* ---------- nav (vertical, in the rail) ---------- */
nav{display:flex;flex-direction:column;gap:2px;flex:none}
nav button{background:none;border:0;padding:0 10px;height:36px;cursor:pointer;width:100%;
  font:13.5px var(--sans);color:var(--dim);display:flex;align-items:center;gap:10px;
  border-radius:7px;text-align:left}
nav button .nvi{width:16px;height:16px;flex:none;display:flex;align-items:center;
  justify-content:center;color:var(--faint)}
nav button .nvi svg{width:15px;height:15px}
nav button:hover{color:var(--ink);background:var(--sunk)}
nav button.on{color:var(--accent-ink);font-weight:600;background:var(--accent-wash)}
nav button.on .nvi{color:var(--accent)}
nav .pill{margin-left:auto;font:10px var(--mono);background:var(--sunk);color:var(--dim);
  padding:1px 6px;border-radius:20px}
nav button.on .pill{background:color-mix(in srgb,var(--accent) 18%,transparent);
  color:var(--accent-ink)}

/* search lives in the topbar on every view - it stays put across tab switches */
.navsearch{position:relative;display:flex;align-items:center;flex:1;max-width:460px}
.navsearch svg{position:absolute;left:11px;width:13px;height:13px;color:var(--faint)}
.navsearch input{width:100%;font:13px var(--sans);color:var(--ink);background:var(--sunk);
  border:1px solid var(--line);border-radius:8px;height:34px;padding:0 30px}
.navsearch input::placeholder{color:var(--faint)}
.navsearch input:focus{outline:0;border-color:var(--accent);background:var(--panel);
  box-shadow:0 0 0 3px var(--accent-wash)}
.navsearch .kbd{position:absolute;right:9px;font:9.5px var(--mono);color:var(--faint);
  border:1px solid var(--line);border-radius:4px;padding:0 4px;background:var(--panel);
  pointer-events:none}
/* Options that ride beside the search field. flex:none so they never take width from the field,
   and gone entirely on a narrow window - the field and Clear are the two things that have to
   survive there, and a checkbox label wrapping under them is worse than not offering it.
   The [hidden] rule is not redundant: display:flex on the class beats the UA sheet's own
   [hidden]{display:none}, so without it the JS toggle would do nothing at all. */
/* margin:0 because the bare `label{}` rule further down - the editor's field captions - also
   matches this one and hands it margin:14px 0 5px. #topbar centres the MARGIN box, so an
   asymmetric top/bottom margin drops the control (14-5)/2 = 4.5px below every sibling in the
   bar. Measured, not guessed: it sat at y-mid 34 against 29.5 for Clear, the stats and Brief. */
.topopt{display:flex;align-items:center;gap:6px;flex:none;cursor:pointer;user-select:none;
  margin:0;font:12px var(--sans);color:var(--dim);white-space:nowrap}
.topopt:hover{color:var(--ink)}
.topopt input{accent-color:var(--accent);width:13px;height:13px;cursor:pointer;margin:0;flex:none}
.topopt[hidden]{display:none}
@media(max-width:860px){.topopt{display:none}}

/* ---------- layout ---------- */
main{flex:1;min-height:0;overflow:hidden}
#list{height:100%}
.pane{overflow-y:auto;overscroll-behavior:contain}
#list{padding:22px 26px 64px}
/* WIDE SCREENS GET A COLUMN, NOT A STRETCH. #list stays full-bleed so the scrollbar sits at the
   window edge where it belongs, and everything inside it is capped and centered instead. Past
   ~1500px the panels stop growing: a 12-column dashboard read at 2560px wide is a row of very
   long lines and a lot of travel between related numbers, not more information. Every view builds
   into this wrapper (see render()), so no view has to remember to do it. */
.contentwrap{max-width:1500px;margin:0 auto}
/* The editor lives in dialog#detail-dialog now, not a rail that eats screen width whether or
   not anything is selected, and not a jarring reflow of the list when it opens. It always gets
   roomy space - there's no narrow-vs-editing distinction to make in a dialog. */
#detail{padding:22px 30px 40px}
.dwrap{max-width:900px}
.fld{min-width:0}
/* Priority leads the dialog: it's the field changed most often on a TODO and the one that moves
   a card between columns, so it reads as a row of visible choices rather than a menu to open.
   "Clear" is the fourth choice rather than a separate button - unset is just another state, and
   picking it deselects the other three the same way picking High does. */
/* PRIORITY IS A ROW OF TAG-SHAPED RADIOS. The native radio is still there and still does all the
   work - arrow keys walk the group, one-of-N is enforced by the browser - but it's absolutely
   positioned at zero opacity behind its own chip. That's what removes the big square focus ring
   the browser draws around a visible radio; the ring is re-attached to the chip through
   :focus-visible on the input, so keyboard focus is MORE visible than before, not less.
   Colour appears only on the chip that is set. An unselected row stays neutral grey, which means
   the single hue on screen is always the current priority - the same red/blue/grey the cards and
   column headers use, so the control and its consequence match. */
/* align-items:center so Complete, which rides the right end of this row, lines up on the chips'
   centre line rather than stretching to the row's full height. */
.prio{display:flex;align-items:center;gap:7px;flex-wrap:wrap}
.prchip{position:relative;display:inline-flex;margin:0}
.prchip input{position:absolute;inset:0;width:100%;height:100%;opacity:0;margin:0;cursor:pointer}
.prchip span{font:10.5px var(--mono);text-transform:uppercase;letter-spacing:.07em;font-weight:600;
  display:inline-flex;align-items:center;height:26px;box-sizing:border-box;padding:0 12px;border-radius:6px;border:1px solid var(--line);background:var(--sunk);
  color:var(--dim);user-select:none}
.prchip:hover span{color:var(--ink);border-color:var(--dim)}
.prchip input:focus-visible+span{outline:2px solid var(--accent);outline-offset:2px}
.prchip input:checked+span{color:var(--panel);border-color:transparent;
  box-shadow:inset 0 1px 0 rgba(255,255,255,.22)}
.prchip.p-high input:checked+span{background:var(--bad)}
.prchip.p-normal input:checked+span{background:var(--info)}
.prchip.p-low input:checked+span{background:var(--dim)}
/* "Clear" is the absence of a priority, so it gets no hue - just an outline saying it's the one
   that's set. A colour here would imply it were a fourth priority level. */
.prchip.p-none input:checked+span{background:none;color:var(--ink);border-color:var(--dim);
  box-shadow:none}

/* SECTIONS ARE ENCLOSURES, not just gaps. The dialog grew past the point where whitespace alone
   said which fields belong together, so each group is a bordered box with a legend and the
   collapse control sits in the bottom-right of the box it belongs to. */
/* The card is --panel lifted by a flat 8% white wash. On a light palette --panel is already white
   so the wash does nothing and the separation comes from the tinted ground underneath; on a dark
   one, where --bg and --panel are only a shade apart, it's what makes the card actually read as a
   card. One declaration that does the right thing at both ends. */
.dsect{border:1px solid var(--line);border-radius:9px;padding:12px 15px 14px;margin-bottom:13px;
  background:linear-gradient(rgba(255,255,255,.08),rgba(255,255,255,.08)),var(--panel);
  box-shadow:var(--e1)}
/* Legends name the sections, so they have to survive a dark palette. At 10px in --faint they did
   not - --faint is the tone for things you are meant to skip past. Bigger, bolder, and in --body,
   which is the same tone the prose uses. Not scoped to .dsect: priority has no box any more and
   still needs its heading. */
.dlegend{font:11.5px var(--mono);text-transform:uppercase;letter-spacing:.09em;font-weight:700;
  color:var(--body);margin-bottom:11px}
/* The field labels a level below the legends had the same problem for the same reason: --faint
   measured 1.55:1 on a Nord Dark card. --dim keeps them clearly subordinate to a legend while
   staying legible. Scoped to the dialog - elsewhere --faint labels sit on different grounds. */
#detail label{color:var(--dim)}
/* Priority is a row of chips that already read as a group - a box around them was one enclosure
   too many, and the chips are self-labelling in a way a form field is not. */
.dbare{margin-bottom:15px}
/* Labels inside a section carry no top margin - the section legend and the row spacing below
   provide it. Leaving the global 14px on meant the two halves of a .frow started at different
   heights whenever only one of them was the row's first child. */
.dsect .fld>label:first-child{margin-top:0}
.dsect .frow{margin-top:15px}
.dsect .frow:first-of-type{margin-top:0}
.dsect textarea,.dsect input{width:100%}
.dsectfoot{display:flex;justify-content:flex-end;margin-top:10px}
.dmktodo{margin-bottom:13px}
/* A class that sets `display` outsmarts the UA rule for the hidden attribute, which is how the
   collapsed dialog kept showing the toggle it had just hidden. */
[hidden]{display:none!important}
/* The selected priority fills with the same accent ramp the primary button uses - a TODO's
   priority is the thing that colors its whole card, so the control that sets it should look
   like a decision, not like a checkbox that happens to be ticked. */
/* Due and its snooze buttons are a subsection of their own now that priority has left the row -
   scheduling is a separate decision from how much the thing matters. */
.dsect input.dueinput{max-width:260px}
.frow{display:grid;grid-template-columns:1fr 1fr;gap:0 18px}
@media(max-width:640px){.frow{grid-template-columns:1fr}}
#detail textarea[data-k=text]{min-height:120px}
#detail textarea[data-k=summary]{resize:none;overflow:hidden}
/* Details has two faces: the raw textarea (Edit) and the text rendered as markdown (Read). The
   Read view is prose on the section card, not a well - nothing to type into, so it shouldn't
   look like a field. Sizes stay small: this is a dialog, not a document. */
.dlegend.dmode{display:flex;align-items:center;justify-content:space-between}
.dlegend .viewtoggle button{font:11px var(--sans);text-transform:none;letter-spacing:0;padding:3px 10px}
.md{font:14px/1.6 var(--sans);color:var(--body);overflow-wrap:anywhere}
/* A long Read view scrolls INSIDE its section instead of stretching the dialog past the screen:
   the summary, priority and the buttons under it stay put while you read. The cap matches the
   Edit textarea's own scale, so flipping Read/Edit doesn't make the box jump far. The padding
   keeps text clear of the inner scrollbar. */
#detail .md{max-height:min(48vh,520px);overflow-y:auto;overscroll-behavior:contain;padding-right:6px}
.md>:first-child{margin-top:0}.md>:last-child{margin-bottom:0}
.md p,.md ul,.md ol,.md pre,.md table,.md blockquote{margin:0 0 10px}
.md h1,.md h2,.md h3,.md h4,.md h5,.md h6{color:var(--ink);margin:16px 0 6px;line-height:1.3}
.md h1{font-size:18px}.md h2{font-size:16px}.md h3{font-size:14.5px}
.md h4,.md h5,.md h6{font-size:13px;color:var(--dim);text-transform:uppercase;letter-spacing:.04em}
.md ul,.md ol{padding-left:22px}.md li{margin:2px 0}.md li>ul,.md li>ol{margin:2px 0 0}
.md strong{color:var(--ink)}
.md code{font:12.5px var(--mono);background:var(--sunk);border:1px solid var(--line-soft);
  border-radius:4px;padding:0 4px}
.md pre{background:var(--sunk);border:1px solid var(--line-soft);border-radius:6px;
  padding:9px 11px;overflow:auto}
.md pre code{background:none;border:0;padding:0;white-space:pre}
.md blockquote{border-left:3px solid var(--line);padding-left:11px;color:var(--dim)}
.md hr{border:0;border-top:1px solid var(--line);margin:14px 0}
.md table{border-collapse:collapse;font-size:13px;display:block;overflow:auto}
.md th,.md td{border:1px solid var(--line);padding:4px 8px;text-align:left;vertical-align:top}
.md th{background:var(--sunk);color:var(--ink)}
.md a{color:var(--accent-ink)}
.md a.wl{text-decoration:none;font:12.5px var(--mono);background:var(--accent-wash);
  border:1px solid var(--accent);border-radius:4px;padding:0 5px;white-space:nowrap}
.md a.wl:hover{color:var(--ink)}
.md a.wl.unres{background:none;border-style:dashed;color:var(--dim)}
.md .cb{font-family:var(--sans)}
.md .mdempty{color:var(--faint);font-style:italic}
.snbtns{display:flex;gap:6px;flex-wrap:wrap;margin:10px 0 16px}
.odlabel{font:700 11px var(--mono);letter-spacing:.09em;text-transform:uppercase;color:#fff;
  background:var(--overdue);border-radius:4px;padding:2px 8px}
.rpq{font:14px/1.5 var(--sans);color:var(--ink);margin-bottom:9px;white-space:pre-line;overflow-wrap:anywhere}

/* ---------- controls ---------- */
.search{position:relative;margin-bottom:12px}
.search input{width:100%;font:15px var(--sans);color:var(--ink);background:var(--panel);
  border:1px solid var(--line);border-radius:var(--r);padding:10px 12px 10px 34px;
  box-shadow:var(--sunk-shadow)}
.search svg{position:absolute;left:11px;top:11px;width:14px;height:14px;color:var(--faint)}
.search input:focus{outline:0;border-color:var(--accent);
  box-shadow:0 0 0 3px var(--accent-wash),var(--sunk-shadow)}
.search input::placeholder{color:var(--faint)}
.kbd{position:absolute;right:10px;top:9px;font:10px var(--mono);color:var(--faint);
  border:1px solid var(--line);border-radius:4px;padding:1px 5px;background:var(--sunk)}

/* ---------- filter bar (Search view: sort, time range) ---------- */
.filterbar{display:flex;align-items:center;gap:14px;flex-wrap:wrap;margin-bottom:12px}
.fgroup{display:flex;align-items:center;gap:7px}
.flabel{font:10px var(--mono);text-transform:uppercase;letter-spacing:.06em;color:var(--faint)}
.toggle{width:30px;height:17px;border-radius:20px;background:var(--sunk);border:1px solid var(--line);
  position:relative;flex:none;cursor:pointer}
.toggle i{position:absolute;top:1px;left:1px;width:13px;height:13px;border-radius:50%;
  background:var(--faint);transition:left .12s}
.toggle.on{background:var(--accent-wash);border-color:var(--accent)}
.toggle.on i{left:14px;background:var(--accent)}

/* A FIELD IS A WELL, NOT A PLATE. Raising the cards and leaving the inputs flat made them
   read as the same kind of object; sinking them is what keeps "read this" and "type here"
   apart now that everything else on the page has a height. */
input,select,textarea{font:14px var(--sans);color:var(--ink);background:var(--panel);
  border:1px solid var(--line);border-radius:6px;padding:7px 9px;width:100%;
  box-shadow:var(--sunk-shadow)}
textarea{resize:vertical;line-height:1.55}
input:focus,select:focus,textarea:focus{outline:0;border-color:var(--accent);
  box-shadow:0 0 0 3px var(--accent-wash),var(--sunk-shadow)}

/* Text boxes in the editor are paper in every palette: a light ground with dark ink, because a
   field you type into should look like something you type into whatever the app around it is
   doing. On a DARK palette that ground is a light tint of the theme's own hue, not pure white -
   white won the contrast argument and lost the comfort one, a floodlight in a dark room. The tint
   sits near 72% of white's luminance and still prints ink above 10:1.
   color-scheme:light rides along so the native parts a dark palette would otherwise render dark -
   the datetime picker's calendar button and its dropdown, the caret - come out matching the light
   field instead of the dark page. The radios are excluded: they're the invisible ones behind the
   priority chips, and a light fill on them would defeat the chip. */
#detail input:not([type=radio]),#detail textarea{
  background:var(--field-bg);color:var(--field-ink);color-scheme:light}
#detail input:not([type=radio])::placeholder,#detail textarea::placeholder{color:var(--field-dim)}

/* Even the plain button gets a ramp - panel at the top, sunk at the bottom. It's a two-value
   difference in every palette, so it costs nothing and stops a row of outline buttons from
   reading as flat rectangles next to the filled ones. */
button.btn{font:13px var(--sans);color:var(--ink);cursor:pointer;
  background:linear-gradient(180deg,var(--panel),var(--sunk));
  border:1px solid var(--line);border-radius:6px;padding:7px 12px;width:auto}
button.btn:hover{border-color:var(--dim);box-shadow:var(--e2)}
/* A press goes DOWN - the one place the ladder runs backwards, and the reason --sunk-shadow
   is a token rather than a one-off on the fields. */
button.btn:active{box-shadow:var(--sunk-shadow)}

/* ---------- FILLED CONTROLS ----------
   One recipe, shared by every filled control in the app: a two-stop ramp from the lighter second
   stop at the top to the base color at the bottom, a hairline inset highlight along that top edge
   so the surface reads as lit from above, and on hover a drop shadow carrying the control's OWN
   hue rather than generic black.
   Text is var(--panel), not #fff. On a dark palette the accent IS the light color, so white-on-
   accent was the low-contrast pairing; panel tracks the page background, which makes it dark text
   on a dark theme's bright button and white text on a light theme's deep one - right in both
   directions without a per-palette token to maintain.
   The hue-tinted glow is the only color-mix() in the file and it sits behind @supports on purpose:
   a browser without it loses the glow and keeps everything else. The gradients themselves stick to
   plain declared tokens, because a var() that fails to substitute inside `background` does not
   fall back to the previous declaration - it unsets the property, and an invisible Save button is
   a far worse failure than a missing shadow. */
button.primary,button.warnfill,button.badfill,.chip.on,.prio label.on{
  color:var(--panel);border-style:solid;border-width:1px;
  box-shadow:var(--e1),inset 0 1px 0 rgba(255,255,255,.22)}
button.primary:hover,button.warnfill:hover,button.badfill:hover{
  box-shadow:var(--e2),inset 0 1px 0 rgba(255,255,255,.3)}
button.primary:active,button.warnfill:active,button.badfill:active{
  filter:brightness(.96);box-shadow:var(--sunk-shadow)}

button.primary,.chip.on,.prio label.on{
  background:linear-gradient(170deg,var(--accent2),var(--accent));border-color:var(--accent)}
button.primary{font-weight:600}
button.primary:hover{filter:brightness(1.05) saturate(1.08);border-color:var(--accent)}
/* Same recipe tinted --warn instead of --accent - reuses the color the TODO panel already uses for
   "this needs action" rather than inventing a second accent. */
button.warnfill{background:linear-gradient(var(--cta-ang),var(--cta-a),var(--cta-b));
  border-color:var(--cta-edge);font-weight:600}
button.warnfill:hover{filter:brightness(1.05) saturate(1.08);border-color:var(--cta-edge)}
/* The same recipe again, tinted --bad. EXACTLY ONE control in the app wears this - the purge - and
   that is the point: an irreversible action should not be wearing the same clothes as Save. It is a
   class on the shared recipe rather than a rule on one id so the filled buttons stay siblings. */
button.badfill{background:linear-gradient(170deg,var(--bad2),var(--bad));
  border-color:var(--bad);font-weight:600}
button.badfill:hover{filter:brightness(1.05) saturate(1.08);border-color:var(--bad)}

@supports (color:color-mix(in srgb,red,blue)){
  button.primary:hover{box-shadow:var(--e2),0 3px 14px color-mix(in srgb,var(--accent) 45%,transparent),
    inset 0 1px 0 rgba(255,255,255,.3)}
  button.warnfill:hover{box-shadow:var(--e2),0 3px 14px color-mix(in srgb,var(--cta-b) 45%,transparent),
    inset 0 1px 0 rgba(255,255,255,.3)}
  button.badfill:hover{box-shadow:var(--e2),0 3px 14px color-mix(in srgb,var(--bad) 45%,transparent),
    inset 0 1px 0 rgba(255,255,255,.3)}
}

/* Ghost opts back OUT of all of it - it's the "this is not the action you came for" button. */
button.ghost{border-color:transparent;color:var(--dim);background:none;box-shadow:none}
button.ghost:hover{color:var(--ink);border-color:var(--line);background:var(--sunk);box-shadow:none}
button.danger{color:var(--bad);border-color:var(--bad)}
button.danger:hover{background:var(--bad-wash)}
button.tiny{font-size:12px;padding:4px 9px}
#notif-btn{display:flex;align-items:center;gap:6px}
#notif-btn svg{width:13px;height:13px;flex:none}
#notif-btn.on{color:var(--good);border-color:var(--good-line);background:var(--good-wash)}
#notif-btn.off{opacity:.6}
.row{display:flex;gap:8px;align-items:center;flex-wrap:wrap}

/* ---------- filter chips ---------- */
.chips{display:flex;gap:5px;flex-wrap:wrap;margin-bottom:14px}
.chip{border:1px solid var(--line);border-radius:20px;padding:3px 10px;font-size:12px;
  cursor:pointer;color:var(--dim);background:var(--panel);white-space:nowrap;user-select:none}
.chip:hover{border-color:var(--dim);color:var(--ink)}
.chip.on{font-weight:500}
.chip b{font:10px var(--mono);opacity:.65;margin-left:5px;font-weight:400}
/* The x is only drawn on an active chip, so it reads as "remove this filter" rather than as
   decoration on every tag in the row. */
.chip .x{font-style:normal;font-size:13px;line-height:1;margin-left:6px;opacity:.75}
/* No clear-all chip in the row any more - it lives next to the search field (see #cleartags-btn),
   where one obvious control beats a dashed chip that looked like just another tag. */
/* A zero-count chip STAYS a chip - clicking it is a legitimate way to find out there is nothing
   there, which is itself useful, so it isn't disabled. Muted instead, so the row still reads at a
   glance which chips are worth a click from here without removing the option outright. */
.chip.zero{opacity:.5}

/* ---------- result meta ---------- */
.rmeta{display:flex;align-items:baseline;gap:8px;margin:2px 0 12px;
  font:11px var(--mono);color:var(--faint);text-transform:uppercase;letter-spacing:.06em}
.rmeta em{font-style:normal;color:var(--dim)}
.daybar{position:sticky;top:0;z-index:5;background:var(--bg);padding:10px 0 6px;
  font:11px var(--mono);color:var(--faint);text-transform:uppercase;letter-spacing:.08em;
  border-bottom:1px solid var(--line-soft);margin-bottom:8px}

/* ---------- jot cards ----------
   Cards, not rows: ranking is still visible (the accent top-edge + score badge carry what the
   rail used to), but a jot no longer gets to sprawl into a wall of text - headline and preview
   both clamp to two lines. The top-edge color is the tag-derived "category" - see catColorOf(). */
mark{background:var(--mark);color:inherit;border-radius:2px;padding:0 1px}
.tag{background:var(--tag-bg);color:var(--tag-ink);border-radius:4px;padding:1px 6px;font-size:11px}
.tag.res{background:transparent;border:1px dashed var(--line);color:var(--faint)}
/* Action tags (todo/warning/error) get a fixed, non-hashed color - unlike catColorOf()'s
   category dot, these mean "you may need to act on this" regardless of topic, so they always
   read the same way. Reuses --bad, which CAT_VARS deliberately never hashes onto, so this can
   never collide with a category color. */
.tag.action{background:var(--bad-wash);color:var(--bad);border:1px solid var(--bad-line)}

/* Airy on purpose - fewer, bigger cards read faster than many cramped ones. Widened the column
   floor, and gave every gap and edge more room, rather than fitting more per row. */
.cardgrid{display:grid;grid-template-columns:repeat(auto-fill,minmax(260px,1fr));gap:14px}
.mcard{position:relative;background:var(--panel);border:1px solid var(--line);border-radius:var(--r);
  border-top:3px solid var(--cat,var(--accent));padding:16px 17px 14px;cursor:pointer;
  display:flex;flex-direction:column;gap:9px;min-height:200px;
  /* Rung 1 - the resting height of the whole grid. Everything else on a card is measured
     against this, which is why it is deliberately the quietest shadow in the file. */
  box-shadow:var(--e1);transition:box-shadow .18s ease,background .18s ease}
.mcard:hover{border-color:var(--dim);background:var(--panel-2);box-shadow:var(--e2)}
.mcard.sel{border-color:var(--accent);background:var(--panel-3);
  box-shadow:0 0 0 3px var(--accent-wash),var(--e3)}
/* "Touched in the last few hours" (see FRESH_MS). --accent is the token every palette already
   tunes for contrast against --panel, in both the light and the dark half, which is exactly the
   guarantee a raw hex would not have across twelve of them.
   outline, not border: the card would otherwise grow 2px and reflow the whole grid the moment a
   jot ages out on the 15s refresh. outline-offset pulls it inside the existing 1px edge so the
   card reads as thick-bordered rather than ringed, and the same one rule works in list mode,
   where .mcard's borders are rearranged entirely. */
.mcard.fresh{outline:2px solid var(--accent);outline-offset:-1px;
  background:var(--panel-2);box-shadow:var(--e2)}
.mcard.fresh.sel{outline-width:3px;background:var(--panel-3);
  box-shadow:0 0 0 3px var(--accent-wash),var(--e3)}
/* See --faint-up: on the rungs that climb, the foot line climbs with them. */
.mcard.sel .mfoot,.mcard.fresh .mfoot,.mcard:hover .mfoot{color:var(--faint-up)}
.cathead{display:flex;align-items:center;gap:7px;min-width:0}
/* A tinted chip, not a dot-plus-caption - the category has to read at a glance, the way the
   screenshot's scope badge does, not require parsing a line of small caps. color-mix keeps this
   working across every category (only 4 hues in CAT_VARS) and every palette without a matching
   --cat-wash variable for each. */
.catpill{flex:none;background:color-mix(in srgb,var(--cat,var(--accent)) 16%,transparent);
  color:var(--cat,var(--accent));font:10px var(--mono);text-transform:uppercase;
  letter-spacing:.05em;padding:2px 7px;border-radius:20px}
/* The slug is the fast-recognition handle for a named jot - short, stable, chosen on purpose - so
   it leads in the big type. Everything else is one quiet, single-clamped line underneath. */
.title{color:var(--ink);font-size:15.5px;font-weight:600;line-height:1.3;letter-spacing:-.005em;
  overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.headline{color:var(--dim);font-size:12.5px;line-height:1.5;
  display:-webkit-box;-webkit-line-clamp:7;-webkit-box-orient:vertical;overflow:hidden}
.mfoot{margin-top:auto;display:flex;align-items:center;gap:6px;flex-wrap:wrap;
  font:11px var(--mono);color:var(--faint)}
.mtrail{margin-left:auto;display:flex;gap:6px;align-items:center}
.scbadge{font:10.5px var(--mono);color:var(--accent-ink);font-weight:600}

/* view toggle - cards (the default grid above) vs. a dense wide list, same .mcard markup either
   way. List mode just reflows the card's own children into a row instead of adding new markup. */
.viewtoggle{display:flex;border:1px solid var(--line);border-radius:7px;overflow:hidden}
.viewtoggle button{background:var(--panel);border:0;padding:5px 8px;cursor:pointer;color:var(--dim);
  display:flex}
.viewtoggle button+button{border-left:1px solid var(--line)}
.viewtoggle button svg{width:13px;height:13px}
.viewtoggle button.on{background:var(--accent-wash);color:var(--accent-ink)}
.viewtoggle button:hover{color:var(--ink)}
.cardgrid.list{display:flex;flex-direction:column;gap:6px}
.cardgrid.list .mcard{flex-direction:row;align-items:center;gap:14px;min-height:auto;
  padding:9px 14px;border-top:1px solid var(--line);border-left:3px solid var(--cat,var(--accent))}
.cardgrid.list .cathead{flex:0 0 100px}
.cardgrid.list .title{flex:0 0 210px}
.cardgrid.list .headline{flex:1 1 auto;-webkit-line-clamp:1;white-space:nowrap;text-overflow:ellipsis}
.cardgrid.list .mfoot{margin-top:0;flex:0 0 auto;flex-wrap:nowrap}

/* ---------- dashboard: overview ----------
   Panels, then the activity card. Nothing here needs its own page: it's what you'd want visible
   before deciding where to dig in, which is also why the periodic refresh (see viewDashboard) keeps
   it live without a manual reload. */
/* The panel kickers (DISTRIBUTION, ACTIVITY, STORE HEALTH, TODOS & REMINDERS) all carry this. */
.eyebrow{font:10px var(--mono);text-transform:uppercase;letter-spacing:.07em;
  color:var(--eyebrow-ink)}

/* ---------- dashboard: activity card ----------
   YOU AND AGENTS ARE THE CARD'S TWO COLOURS, AND ONLY THOSE TWO. Indigo and teal, checked with the
   dataviz palette validator against white and against the Twilight Dark panel - both pairs pass the
   colour-blind separation and contrast checks - with a separate, lighter pair for dark grounds
   because the light pair sinks into them. They are fixed rather than taken from --accent because
   several palettes set --hi-a and --hi-b to the same colour, and a split bar whose halves match is
   no bar at all. The numbers and captions stay in ink; a swatch beside them carries the identity. */
:root{--act-you:#5b4ce6;--act-agent:#0f9d8e}
:root[data-palette="twilight-dark"],:root[data-palette="nord-dark"],:root[data-palette="aurora"],
:root[data-palette="storm"],:root[data-palette="synapse-dark"],:root[data-palette^="obsidian"]{--act-you:#8f74ee;--act-agent:#28a896}
.ov-act{position:relative;overflow:hidden;margin-bottom:20px}
/* The pop: the palette's own highlight gradient as a rule across the top, where it carries no data
   and so cannot be mistaken for the you/agent pair. */
.ov-act::before{content:"";position:absolute;left:0;right:0;top:0;height:3px;
  background:linear-gradient(90deg,var(--hi-a),var(--hi-b),var(--accent2))}
.ov-act .phead{align-items:center;gap:12px;flex-wrap:wrap}
.ov-actlegend{display:flex;gap:14px;font:10.5px var(--mono);color:var(--faint)}
.ov-actlegend span{display:flex;align-items:center;gap:5px}
.ov-actlegend i,.ov-tipline i{width:9px;height:9px;border-radius:2px;display:block;flex:none}
i.you{background:var(--act-you)}
i.agent{background:var(--act-agent)}
.ov-acttiles{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:10px;margin-bottom:20px}
@media(max-width:900px){.ov-acttiles{grid-template-columns:repeat(2,minmax(0,1fr))}}
.ov-acttile{border-radius:var(--r);padding:12px 14px 11px;display:flex;flex-direction:column;gap:7px;
  border:1px solid var(--line-soft);
  background:linear-gradient(155deg,color-mix(in srgb,var(--act-you) 7%,var(--panel)),
                             color-mix(in srgb,var(--act-agent) 6%,var(--sunk)))}
.ov-actlbl{font:10px var(--mono);text-transform:uppercase;letter-spacing:.07em;color:var(--dim)}
.ov-actnum{font-size:26px;font-weight:600;color:var(--ink);line-height:1;font-variant-numeric:tabular-nums}
.ov-actsplit{display:flex;gap:2px;height:6px;border-radius:3px;overflow:hidden;background:var(--line-soft)}
.ov-actsplit i{display:block;min-width:3px}
.ov-actcap{font-size:11.5px;color:var(--body)}
.ov-act30{font:10.5px var(--mono);color:var(--faint)}
.ov-actchead{display:flex;justify-content:space-between;align-items:baseline;font-size:12px;
  color:var(--dim);margin-bottom:6px}
.ov-actchead .n{font:10.5px var(--mono);color:var(--faint)}
/* 30 columns, each the full plot height so the hover target is the whole slot and not a sliver of
   bar. Stacked bottom-up with column-reverse; a 2px gap separates the two segments, and only the
   topmost segment gets the rounded data-end. */
.ov-actplot{position:relative;height:120px;display:flex;align-items:stretch;gap:3px;
  padding-top:16px;border-bottom:1px solid var(--line)}
.ov-actcol{flex:1;min-width:0;display:flex;flex-direction:column-reverse;gap:2px;border-radius:4px 4px 0 0}
.ov-actcol i{display:block;flex:none}
.ov-actcol i:last-child{border-radius:4px 4px 0 0}
.ov-actcol:hover{background:color-mix(in srgb,var(--ink) 6%,transparent)}
.ov-actcol.today{box-shadow:inset 0 -2px 0 var(--accent)}
.ov-actmax{position:absolute;left:0;right:0;top:16px;border-top:1px dashed var(--line);pointer-events:none}
.ov-actmax span{position:absolute;right:0;top:-14px;font:9.5px var(--mono);color:var(--faint)}
.ov-actx{display:flex;justify-content:space-between;font:9.5px var(--mono);color:var(--faint);margin-top:5px}
.ov-acttip{position:absolute;top:10px;z-index:5;pointer-events:none;white-space:nowrap;
  background:var(--ink);color:var(--bg);font-size:11px;line-height:1.45;padding:7px 10px;
  border-radius:6px;box-shadow:0 6px 18px -8px rgba(0,0,0,.45)}
.ov-tiphead{font-weight:600;margin-bottom:2px}
.ov-tipline{display:flex;align-items:center;gap:6px}
.ov-actfoot{display:flex;flex-wrap:wrap;gap:8px;margin-top:18px;padding-top:13px;
  border-top:1px solid var(--line-soft)}
.ov-actchip{font-size:11.5px;color:var(--dim);background:var(--sunk);border:1px solid var(--line-soft);
  border-radius:999px;padding:3px 10px}
.ov-actchip.warn{color:var(--warn);background:var(--warn-wash);border-color:var(--warn-line)}
.ov-actchip.click{cursor:pointer}
.ov-actchip.click:hover{border-color:var(--warn)}
.ov-actchip.click:focus-visible{outline:2px solid var(--accent);outline-offset:2px}

/* ---------- activity monitor (the Activity view) ----------
   A DIFFERENT KIND OF ACTIVITY FROM THE CARD ABOVE, and the two must not be confused. That card
   counts what the store has accumulated over months, from the history log. This counts what the
   PROCESS is handling, per second, since it started - see core/ActivityMeter.h. One is the
   library's catalogue, the other is the door being opened.

   COLOURS ARE BORROWED, NOT INVENTED. Agents are --act-agent, the same validated teal (and the
   same MEANING) the activity card already uses, so a reader who learned "teal is the agents"
   upstairs does not have to learn it twice. Other REST callers are a neutral: there are only two
   bands, and a second saturated hue would compete with the one the view is about. The operator's
   indigo is absent because the dashboard's own traffic is not counted at all. The bytes
   plots are one hue - they are two views of one measure, and giving them separate identities
   would invite reading them as two competing series. */
.am-tiles{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:10px;margin-bottom:14px}
@media(max-width:900px){.am-tiles{grid-template-columns:repeat(2,minmax(0,1fr))}}
.am-tile{border-radius:var(--r);padding:12px 14px 11px;display:flex;flex-direction:column;gap:7px;
  border:1px solid var(--line-soft);background:var(--panel)}
.am-lbl{font:10px var(--mono);text-transform:uppercase;letter-spacing:.07em;color:var(--dim)}
.am-num{font-size:26px;font-weight:600;color:var(--ink);line-height:1;font-variant-numeric:tabular-nums}
.am-num small{font-size:13px;font-weight:500;color:var(--dim);margin-left:3px}
.am-cap{font-size:11.5px;color:var(--body)}
.am-sub{font:10.5px var(--mono);color:var(--faint)}
.am-split{display:flex;gap:2px;height:6px;border-radius:3px;overflow:hidden;background:var(--line-soft)}
.am-split i{display:block;min-width:3px}
i.mcp{background:var(--act-agent)}
i.rest{background:var(--faint)}
i.bytes{background:var(--accent)}

.am-panel{position:relative;margin-bottom:20px}
.am-panel .phead{align-items:center;gap:12px;flex-wrap:wrap}
.am-range{display:flex;gap:2px;margin-left:auto}
.am-range button{font:10.5px var(--mono);background:var(--sunk);border:1px solid var(--line-soft);
  color:var(--dim);padding:3px 9px;border-radius:999px;cursor:pointer}
.am-range button.on{background:var(--accent-wash);border-color:var(--accent);color:var(--accent-ink)}
.am-range button:focus-visible{outline:2px solid var(--accent);outline-offset:2px}
.am-legend{display:flex;gap:14px;font:10.5px var(--mono);color:var(--faint)}
.am-legend span{display:flex;align-items:center;gap:5px}
.am-legend i{width:9px;height:9px;border-radius:2px;display:block;flex:none}

/* THREE PLOTS, ONE X AXIS. Transactions and bytes cannot share a y-scale - aligning two unrelated
   units on one axis invents a correlation out of the scaling factor - so they are stacked as small
   multiples over a single shared time axis instead, which is also how bytes-in and bytes-out stay
   readable when one of them is routinely a hundred times the other. Each row therefore prints its
   OWN peak at its own right edge; that label is what stops the rows being read against each other. */
.am-plots{position:relative}
.am-row{position:relative;margin-bottom:10px}
.am-rowhead{display:flex;justify-content:space-between;align-items:baseline;font-size:12px;
  color:var(--dim);margin-bottom:4px}
.am-rowhead .n{font:10.5px var(--mono);color:var(--faint)}
.am-plot{display:block;width:100%;height:74px;background:var(--sunk);border-radius:4px;
  border-bottom:1px solid var(--line)}
.am-plot .grid{stroke:var(--line);stroke-width:1;vector-effect:non-scaling-stroke;
  stroke-dasharray:3 3;opacity:.7}
/* SOLID FILLS, separated by a 2px stroke in the panel colour rather than by transparency. Stacked
   translucent bands mix into colours that are in neither the legend nor the palette, and the
   mixture is exactly where the colour-blind separation that was validated stops holding. */
.am-plot .seam{stroke:var(--panel);stroke-width:2;fill:none;vector-effect:non-scaling-stroke}
.am-fill-mcp{fill:var(--act-agent)}
.am-fill-rest{fill:var(--faint)}
.am-fill-bytes{fill:var(--accent)}
/* The newest bucket is the second still being filled, so it is drawn as provisional. Without this
   every refresh shows the live edge dipping and recovering, which reads as a stall that isn't
   there. */
.am-partial{fill:var(--panel);opacity:.55}
.am-cross{position:absolute;top:0;bottom:0;width:1px;background:var(--ink);opacity:.35;
  pointer-events:none}
.am-x{display:flex;justify-content:space-between;font:9.5px var(--mono);color:var(--faint);
  margin-top:2px}
.am-tip{position:absolute;z-index:5;pointer-events:none;white-space:nowrap;
  background:var(--ink);color:var(--bg);font-size:11px;line-height:1.5;padding:7px 10px;
  border-radius:6px;box-shadow:0 6px 18px -8px rgba(0,0,0,.45)}
.am-tip b{font-weight:600}
.am-tipgrid{display:grid;grid-template-columns:auto auto;gap:1px 10px;margin-top:3px}
.am-tipgrid span:nth-child(even){font:10.5px var(--mono);text-align:right}
.am-idle{text-align:center;color:var(--faint);font-size:12px;padding:6px 0 2px}

/* align-items:start so a panel is only as tall as its content - a 10-row distribution chart next
   to an 8-pill tag cloud was stretching the tag panel to match and leaving half of it blank. */
.ov-row{display:grid;grid-template-columns:1.7fr 1fr;gap:12px;margin-bottom:12px;align-items:start}
@media(max-width:900px){.ov-row{grid-template-columns:1fr}}
.ov-panel{background:var(--panel);border:1px solid var(--line);border-radius:var(--r);
  padding:16px 18px}
/* Panels that stand alone rather than inside an .ov-row have to space themselves - the row was
   carrying that gap for everything until activity and store health moved out of one. */
.contentwrap>.ov-panel{margin-bottom:12px}
.ov-panel .phead{display:flex;align-items:baseline;justify-content:space-between;margin-bottom:14px}
.ov-panel .phead h3{margin:2px 0 0;font-size:14px;font-weight:600;color:var(--ink)}
.ov-panel .phead a{font-size:12px;color:var(--accent-ink);cursor:pointer}
/* The TODO panel is the one thing on the dashboard meant to interrupt you, so it doesn't get to
   look like just another ov-panel - tinted ground, a bolder rule under the eyebrow, a visible
   accent bar down the left edge. Everything else on Overview is context; this is the thing to
   act on, and it should read that way before you've read a word of it.
   THE GROUND IS A TOKEN, not a hardcoded --warn-wash, because "tint the whole surface with the
   warning color" only works when the warning color is a pale cream. On a saturated dark palette
   that same rule paints a large olive-brown slab underneath violet cards, which is exactly as
   good as it sounds. The default below is a flat warn wash - a gradient between two identical
   stops, so every palette that doesn't override renders byte-identically to before - and the
   vivid palettes redefine the four tokens to get a different treatment entirely. */
.ov-todo{margin-bottom:20px;border-color:var(--todo-edge);
  background:linear-gradient(180deg,var(--todo-top),var(--todo-bot));
  border-left:4px solid var(--todo-bar);padding-left:17px;
  box-shadow:0 3px 16px -6px color-mix(in srgb,var(--todo-glow) 55%,transparent)}
/* margin-right:auto on the title block, not space-between on the parent - with three children
   (badge, titles, link) space-between stranded the heading floating in the middle of the panel
   instead of reading as a caption on the badge beside it. */
/* flex-end, not center. The title block here is TWO lines (eyebrow over heading) while the trailing
   link is one, so centering hung the link halfway between them - level with neither, and reading
   as if it had floated up off the heading it belongs to. Aligning the bottom edges puts the link
   on the heading's own line. The badge is the one child that isn't text, so it opts back out and
   stays centered against the pair, which is what made it read as a caption on the badge. */
.ov-todo .phead{align-items:flex-end;gap:12px}
.ov-todo .phead .ov-todobadge{align-self:center}
.phead .pheadmain{margin-right:auto}
.ov-todo .phead .eyebrow{color:var(--warn);font-weight:700}
.ov-todo .phead h3{font-size:17px}
.ov-todobadge{flex:none;width:34px;height:34px;border-radius:9px;background:var(--warn);color:#fff;
  display:flex;align-items:center;justify-content:center;box-shadow:0 2px 8px -2px color-mix(in srgb,var(--warn) 70%,transparent)}
.ov-todobadge svg{width:16px;height:16px}
/* Audience filter, in the TODO panel head. Segmented rather than three loose buttons, because
   these are three views of ONE set and exactly one is always active - the shared border says that
   in a way a row of independent pills does not. */
.audfilter{display:flex;margin-top:8px;border:1px solid var(--line);border-radius:6px;
  overflow:hidden;width:max-content;max-width:100%}
.audchip{font:11px var(--mono);color:var(--faint);background:var(--sunk);border:0;
  border-right:1px solid var(--line);padding:4px 10px;cursor:pointer;display:flex;
  align-items:center;gap:6px;white-space:nowrap}
.audchip:last-child{border-right:0}
.audchip:hover{color:var(--ink)}
.audchip.on{background:var(--accent-wash);color:var(--accent-ink);font-weight:600}
/* The count, dimmed - it qualifies the label rather than competing with it. */
.audchip b{font-weight:600;color:var(--dim)}
.audchip.on b{color:var(--accent-ink)}

/* The columns WRAP rather than snapping. This used to be three columns until a 760px viewport and
   one below it - but the viewport counts the rail, so the three got squeezed well past readable
   before the switch, and then jumped straight to one. Now a column holds at least 230px and the
   grid fits as many as the panel itself has room for: three, then Low wraps under High, then one.
   min(100%,...) keeps a single column from overflowing a panel narrower than the floor. */
.ov-todocols{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,230px),1fr));gap:18px}
.ov-todocolhead{display:flex;align-items:center;gap:7px;margin-bottom:9px;padding-bottom:7px;
  border-bottom:2px solid var(--line)}
.ov-todocol.pr-high .ov-todocolhead{border-bottom-color:var(--bad)}
.ov-todocol.pr-normal .ov-todocolhead{border-bottom-color:var(--warn)}
.ov-todocol.pr-low .ov-todocolhead{border-bottom-color:var(--line-soft)}
.ov-todocolhead .ptitle{font-size:11.5px;font-weight:700;color:var(--ink);text-transform:uppercase;
  letter-spacing:.06em}
.ov-todocol.pr-high .ptitle{color:var(--bad)}
.ov-todocol.pr-normal .ptitle{color:var(--warn)}
.ov-todocolhead .pcount{margin-left:auto;font:11px var(--mono);color:var(--faint)}
.ov-todobody{min-height:34px;border-radius:8px;transition:background .1s ease}
.ov-todobody.dragover{background:var(--sunk);outline:2px dashed var(--dim);outline-offset:-2px}
/* A TODO IS A CARD YOU CAN READ AT A GLANCE.
   The old row was a checkbox, one bold line and one faint line - to find out what a TODO actually
   was you had to open the dialog. The card states what you need to triage, in reading order:

     1. what kind of thing it is      - the tag chips across the top (TODO / priority / scope)
     2. what it is                    - the SUMMARY, in real type, up to three lines
     3. when it's due                 - its own line, red and bold once that time is past
     4. which jot it is               - the slug, quiet, at the foot

   The card carries NO buttons at all. Edit, Snooze and Complete all live in the dialog, which is
   one click away on the card itself - and dropping them buys the two lines of summary that
   actually tell you what the thing IS. A card with no controls on it is also an unambiguous drag
   handle, and dragging between columns is still how you reprioritize. */
.ov-trow{display:flex;flex-direction:column;gap:7px;background:var(--panel);
  border:1px solid var(--line);border-left:3px solid var(--dim);border-radius:8px;
  padding:11px 13px 10px;margin-bottom:9px;cursor:grab;
  box-shadow:var(--e1);transition:box-shadow .18s ease,background .18s ease}
.ov-trow:active{cursor:grabbing}
.ov-trow:hover{border-color:var(--dim);background:var(--panel-2);box-shadow:var(--e2)}
.ov-trow.dragging{opacity:.35}
/* Same treatment a completed card gets in the result grid - faded and struck through, so a shown
   completed TODO can never be mistaken for something still waiting. */
.ov-trow.done{opacity:.55}
/* Whole-row red, SOLID not a wash tint - this is the one state that must be impossible to miss
   scrolling past it, unlike priority (a left border) or overdue (a colored chip). The wash-tint
   version measured too subtle to notice against the other cards on the page - this is meant to
   look like a warning light, not a slightly-different-colored card. */
.ov-trow.needs-input{background:var(--bad);border-color:var(--bad);
  box-shadow:0 0 0 1px var(--bad),var(--e4)}
.ov-trow.needs-input .ov-atitle,.ov-trow.needs-input .ov-asub{color:#fff}
.ov-trow.needs-input .ov-tslug{color:rgba(255,255,255,.8)}
.ov-trow.needs-input:hover{filter:brightness(1.08)}
/* Overdue gets the same ring .mcard.fresh uses for a recent change - outline, not border, so the
   card doesn't grow 2px and reflow the column the moment something crosses its due date. Thick
   enough to read as an alarm from across the panel: the red due line alone was easy to scroll
   past once a column had a few cards in it.
   A literal bright red, NOT --bad: --bad is tuned per palette to stay readable as TEXT, which on
   the darker themes lands it several steps toward brown/maroon. This ring carries no text, so it
   wants the loudest red on the screen and nothing about legibility holds it back. */
:root{--overdue:#ff2323}
.ov-trow.over{outline:2px solid var(--overdue);outline-offset:-1px}
.ov-trow.done .ov-atitle{text-decoration:line-through;text-decoration-color:var(--faint)}
.ov-todocol.pr-high .ov-trow{border-left-color:var(--bad)}
.ov-todocol.pr-normal .ov-trow{border-left-color:var(--warn)}

/* PRIORITY IS HEIGHT.
   The three columns already say what priority a TODO is; what they could not say is which card in
   front of you is the one to deal with FIRST, because every card sat flat at the same level and
   the only difference was a 3px border colour you have to be looking at to see. Now the stack has
   a height to it and urgency is legible from across the panel, before you read a word:

     overdue   rung 4, and the only shadow in the dashboard that carries a COLOUR
     high      rung 3
     normal    rung 1 - the resting height, unchanged
     low       rung 1
     done      below the ground, pressed into the panel

   These rules are gathered here, AFTER the priority-column rules above, on purpose: a state
   (overdue, done) has to beat a column (.ov-todocol.pr-high .ov-trow, specificity 0-3-0) and the
   plain .ov-trow.done at 0-2-0 would quietly lose to it. Column first, then state, reading down.

   The overdue shadow is mixed from --bad rather than a fixed red so it re-tints itself per
   palette; unlike the .over outline below it carries no text, so nothing about legibility
   constrains it - it just has to look like something glowing on the desk. */
.ov-todocol.pr-high .ov-trow{background:var(--panel-3);box-shadow:var(--e3)}
.ov-todocol .ov-trow.over{background:var(--panel-4);
  box-shadow:var(--e4),9px 16px 30px -8px color-mix(in srgb,var(--bad) 55%,transparent)}
/* Finished work leaves the stack rather than just fading: sunk into the panel, on the ground
   colour, so a completed TODO can never read as one still waiting even at a glance. */
.ov-todocol .ov-trow.done{background:var(--sunk);border-color:var(--line);
  box-shadow:var(--sunk-shadow)}
.ov-todocol .ov-trow.done:hover{background:var(--sunk);box-shadow:var(--sunk-shadow)}
/* See --faint-up. The slug is the quietest line on the card and sits on the surface that
   climbed furthest, so it is the one that would have gone illegible. */
.ov-todocol.pr-high .ov-trow .ov-tslug,.ov-todocol.pr-high .ov-trow .ov-tid,
.ov-todocol .ov-trow.over .ov-tslug,.ov-todocol .ov-trow.over .ov-tid{color:var(--faint-up)}

/* chip row - the "what kind of thing is this" line the reference leads with */
.ov-tchips{display:flex;align-items:center;gap:5px;flex-wrap:wrap}
.ov-tchip{font:9.5px var(--mono);text-transform:uppercase;letter-spacing:.06em;font-weight:600;
  padding:2px 6px;border-radius:4px;background:var(--tag-bg);color:var(--tag-ink);flex:none}
.ov-tchip.todo{background:var(--warn-wash);color:var(--warn);border:1px solid var(--warn-line)}
.ov-tchip.pr-high{background:var(--bad-wash);color:var(--bad);border:1px solid var(--bad-line)}
.ov-tchip.pr-normal{background:var(--tag-bg);color:var(--tag-ink)}
.ov-tchip.pr-low{background:var(--tag-bg);color:var(--faint)}
/* the scope/topic chip carries the same hashed category color the rest of the UI uses */
.ov-tchip.scope{background:color-mix(in srgb,var(--cat,var(--accent)) 15%,transparent);
  color:var(--cat,var(--accent));text-transform:none;letter-spacing:.02em}
.ov-tid{margin-left:auto;font:10px var(--mono);color:var(--faint)}
/* Icon chips: the todo/priority/due/audience facts as glyphs, so the row stays one short line. */
.ov-ticon{display:inline-flex;align-items:center;justify-content:center;flex:none;
  width:24px;height:24px;color:var(--dim)}
.ov-ticon svg{width:20px;height:20px}
.ov-ticon.todo{color:var(--warn)}
.ov-ticon.pr-high{color:var(--bad)}
.ov-ticon.pr-low{color:var(--faint)}
.ov-ticon.due.over{color:var(--overdue)}
.ov-ticon.aud{color:var(--accent-ink,var(--accent))}

/* The SUMMARY leads, because that's the sentence a human reads - the slug is a handle, and a
   handle you have to already know doesn't tell you what's waiting on you. Three lines, clamped,
   and the min-height reserves all three whether or not the text fills them, so cards in a column
   keep a common baseline instead of jittering by summary length.
   Three rather than two because two clipped most real summaries mid-sentence - the card was
   costing a dialog open to read a line and a half of tail. The uniform height is worth more here
   than the vertical space: a column of same-size cards is scannable, and the summaries that stop
   short just leave a little air under them. */
.ov-trow .ov-atitle{font-size:13.5px;font-weight:600;white-space:normal;line-height:1.35;
  color:var(--ink);display:-webkit-box;-webkit-box-orient:vertical;-webkit-line-clamp:3;
  overflow:hidden;min-height:calc(3 * 1.35em)}
/* The slug drops to the foot in mono, the same treatment it gets everywhere else it's an address
   rather than a title. */
.ov-tslug{font:10.5px var(--mono);color:var(--faint);white-space:nowrap;overflow:hidden;
  text-overflow:ellipsis}
/* Due reads as a full absolute stamp, not just "Overdue by 3 days" - when triaging you want to
   know it was due Tuesday at 9, not do the arithmetic back from a relative figure. The relative
   magnitude rides along in parentheses since it's the faster of the two to compare. */
.ov-tdue{font-size:11.5px;color:var(--dim);display:flex;align-items:center;gap:6px}
.ov-tdue svg{width:12px;height:12px;flex:none;opacity:.75}
.ov-tdue.over{color:var(--overdue);font-weight:600}
.ov-tdue.over svg{opacity:1}
.ov-tdue .rel{color:var(--faint);font-weight:400}
.ov-tdue.over .rel{color:var(--overdue)}

/* Completing a TODO happens in ONE place: the detail dialog's priority row, at the right end
   (margin-left:auto). The TODO card used to carry a copy of this button; it doesn't any more,
   because a card whose whole surface opens the dialog - and which you also drag to reprioritize -
   is a bad place for a click target that does something irreversible-looking at a glance.
   Sized to the .prchip radios it now shares a line with, so the row reads as one control group
   rather than a button parked next to some chips. */
.completebtn{margin-left:auto;display:inline-flex;align-items:center;gap:6px;cursor:pointer;
  font:11.5px var(--sans);font-weight:600;border-radius:6px;height:26px;box-sizing:border-box;padding:0 12px;
  color:var(--dim);background:var(--sunk);border:1px solid var(--line);box-shadow:none}
.completebtn:hover{color:var(--ink);border-color:var(--dim)}
.completebtn svg{width:13px;height:13px;flex:none}
/* Already completed: the box reads as ticked (see completeBtn()'s icon swap), same grey button -
   only the glyph and the word change, so completing something never reads as a bigger action than
   reopening it. */
.completebtn.on{font-weight:400}
.ov-colempty{color:var(--faint);font-size:12px;padding:8px 0}
/* Borrows the lift/shadow/focus ring the stat cards use, so the one clickable card at the foot of
   a column advertises itself the same way every other clickable card on this view does. */
.note.morecard{cursor:pointer;text-align:center;color:var(--accent-ink);
  transition:transform .12s ease,box-shadow .12s ease}
.note.morecard:hover{transform:translateY(-1px);box-shadow:0 4px 14px -6px rgba(0,0,0,.25);
  border-color:var(--dim)}
.note.morecard:focus-visible{outline:2px solid var(--accent);outline-offset:2px}
.ov-asub.bad{color:var(--bad)}

.ov-bar{display:flex;align-items:center;gap:10px;margin-bottom:10px}
.ov-bar:last-child{margin-bottom:0}
.ov-bar .lbl{width:112px;flex:none;font-size:12.5px;color:var(--body);white-space:nowrap;
  overflow:hidden;text-overflow:ellipsis}
.ov-bar .track{flex:1;height:8px;border-radius:4px;background:var(--sunk);overflow:hidden}
.ov-bar .fill{display:block;height:100%;border-radius:4px;background:var(--cat,var(--accent))}
.ov-bar .n{width:26px;text-align:right;font:11px var(--mono);color:var(--dim)}

.ov-tags{display:flex;flex-wrap:wrap;gap:8px}
.ov-tagpill{background:var(--tag-bg);border:1px solid var(--line);border-radius:20px;
  padding:5px 10px;font-size:12px;color:var(--tag-ink);display:flex;align-items:center;gap:5px;
  cursor:pointer}
.ov-tagpill:hover{border-color:var(--dim);color:var(--ink)}
.ov-tagpill b{font:10px var(--mono);color:var(--dim);font-weight:600}

/* One column. Two columns turned a chronology into a reading puzzle: the second most recent jot
   sat to the RIGHT of the first, so scanning down the left-hand column skipped every other entry. */
.ov-activity{display:flex;flex-direction:column}
.ov-arow{display:flex;align-items:center;gap:9px;padding:8px 0;cursor:pointer;
  border-bottom:1px solid var(--line-soft)}
.ov-arow:hover .ov-atitle{color:var(--accent-ink)}
/* Same freshness cue as .mcard.fresh. The negative margin cancels the padding, so the outline
   bulges into the panel's own gutter instead of indenting the row's text out of line with the
   unhighlighted rows above and below it. */
.ov-arow.fresh{outline:2px solid var(--accent);outline-offset:-2px;border-radius:7px;
  padding-left:8px;padding-right:8px;margin:0 -8px}
.ov-adot{width:7px;height:7px;border-radius:50%;background:var(--cat,var(--accent));flex:none}

/* What the last write to that jot DID - see core/ChangeKind.h. A FIXED-WIDTH column rather than a
   chip that hugs its text: the whole value of the label is scanning the list vertically for the one
   thing that got finished, and a ragged left edge is exactly what defeats that. 80px is the widest
   word in the vocabulary ("UNSCHEDULED", 11 chars of 10px mono) plus its padding, so nothing in the
   closed set can push the column out of line.
   Colored by what the change MEANS, not one color per kind - five tiers a reader can learn at a
   glance beat eleven they have to look up. Everything in the scheduling family shares the warn
   tint because "the date moved" is the thing being noticed; which direction it moved is what the
   word itself says. */
.chgchip{font:10px var(--mono);text-transform:uppercase;letter-spacing:.04em;padding:2px 6px;
  border-radius:4px;width:80px;text-align:center;flex:none;background:var(--sunk);
  color:var(--faint);box-sizing:border-box;overflow:hidden}
.chgchip.ch-done{background:var(--good-wash);color:var(--good);font-weight:600}
.chgchip.ch-reopened{background:var(--bad-wash);color:var(--bad);font-weight:600}
.chgchip.ch-added{background:var(--accent-wash);color:var(--accent-ink);font-weight:600}
.chgchip.ch-time{background:var(--warn-wash);color:var(--warn)}
/* A jot written before Loom recorded change kinds. Deliberately still occupies the column - the
   alignment is the feature - and reads as an absent answer rather than as a kind of its own. */
.chgchip.ch-unknown{color:var(--dim);background:transparent}
.ov-amid{min-width:0;flex:1}
.ov-atitle{font-size:12.5px;color:var(--ink);font-weight:500;white-space:nowrap;
  overflow:hidden;text-overflow:ellipsis}
.ov-asub{font-size:11px;color:var(--faint);white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.ov-awhen{margin-left:auto;font:10.5px var(--mono);color:var(--faint);flex:none}

/* ---------- dashboard: change calendar ----------
   A month grid of what happened to the store on each day: how much, and of what kind. The ACTIVITY
   panel above answers "what moved last"; this answers "when did the work happen", which is the one
   question a list of the newest eight cannot.

   THE CELL CARRIES TWO INDEPENDENT READINGS, and they must not be collapsed into one. The tint is
   VOLUME - a ramp of --accent scaled against the busiest day in view, so a heavy day is legible
   from across the panel without reading a single digit. The 3px strip along the bottom is
   COMPOSITION - added/updated/deleted in proportion, in the same three semantic colors the legend
   and the day list use. Tinting by "dominant kind" instead would have thrown the mix away and let
   a one-event difference flip a day's entire color, which is a worse lie than no color at all.

   FOUR LEVELS, NOT A CONTINUOUS RAMP. Adjacent shades of one hue stop being distinguishable well
   before the eye runs out of steps, and a day that is merely darker than its neighbour reads as
   noise; four means every step is a real difference you can name.

   .nolog IS NOT .quiet, AND THAT DISTINCTION IS THE POINT. The history log is kept forever, but it
   still began somewhere, so there is a date before which Loom simply has no record - and a day with no record rendered the
   same as a day with no activity would be the panel quietly asserting that nothing happened on it.
   A dashed empty box says "not covered"; a filled flat box says "covered, and nothing happened".
   The grid shows a page of months and pages back through the whole log: see viewDashboard. */
.ov-cal .phead{margin-bottom:12px;align-items:center;gap:12px;flex-wrap:wrap}
.ov-calnav{display:flex;align-items:center;gap:6px}
.ov-calrange{font:10.5px var(--mono);color:var(--faint);margin-right:4px}
.ov-calmonths{display:flex;flex-wrap:wrap;gap:20px 26px}
.ov-calmonth{flex:none}
.ov-calmname{font:10px var(--mono);text-transform:uppercase;letter-spacing:.07em;
  color:var(--eyebrow-ink);margin-bottom:7px}
.ov-caldows,.ov-calweeks{display:grid;grid-template-columns:repeat(7,34px);gap:4px}
.ov-caldows{margin-bottom:5px}
.ov-caldow{font:9px var(--mono);color:var(--faint);text-align:center}
.ov-calday{position:relative;height:34px;border-radius:5px;background:var(--sunk);overflow:hidden;
  display:flex;align-items:center;justify-content:center;font:10.5px var(--mono);color:var(--dim)}
/* BOTH NUMBERS ARE IN THE BOX, at deliberately different weights. The count is the reading this
   panel exists for, so it gets the middle and the weight; the date is what makes the grid
   navigable at all ("what happened on the 9th" needs the 9 findable without counting columns), so
   it stays but shrinks into the corner. A cell showing only one of them fails one of those two
   jobs. */
.ov-calday .dnum{position:absolute;top:2px;left:3px;font:8px var(--mono);color:var(--faint);
  line-height:1}
.ov-calday .cnum{font:11px var(--mono);font-weight:600;line-height:1}
.ov-calday.has .dnum{color:var(--dim)}
/* Leading blanks before the 1st and trailing ones after the 31st - structure, not days. */
.ov-calday.pad{background:transparent}
.ov-calday.future,.ov-calday.nolog{background:transparent;border:1px dashed var(--line)}
.ov-calday.future{border-color:var(--line-soft)}
.ov-calday.has{cursor:pointer;color:var(--ink);font-weight:600;padding-bottom:3px;
  background:color-mix(in srgb,var(--accent) calc(var(--lvl)*1%),var(--sunk))}
.ov-calday.has:hover,.ov-calday.on{outline:2px solid var(--accent);outline-offset:-2px}
.ov-calday.today{box-shadow:inset 0 0 0 1px var(--accent)}
.ov-calmix{position:absolute;left:0;right:0;bottom:0;height:3px;display:flex}
.ov-calmix i{display:block}
.ov-calmix i.add{background:var(--good)}
.ov-calmix i.upd{background:var(--info)}
.ov-calmix i.del{background:var(--bad)}
.ov-callegend{display:flex;flex-wrap:wrap;align-items:center;gap:8px 16px;margin-top:15px;
  font:10.5px var(--mono);color:var(--faint)}
.ov-callegend span{display:flex;align-items:center;gap:5px}
.ov-callegend i{width:9px;height:9px;border-radius:2px;display:block;flex:none}
/* The coverage note earns the far end of the legend rather than a line of its own: it qualifies
   the grid in exactly the way the three swatches do. */
.ov-calcover{margin-left:auto;text-align:right;color:var(--faint)}
.ov-caldetail{margin-top:14px;border-top:1px solid var(--line);padding-top:11px}
.ov-caldetailhead{display:flex;align-items:baseline;gap:10px;margin-bottom:4px}
.ov-caldetailhead h4{margin:0;font-size:13px;font-weight:600;color:var(--ink)}
.ov-caldetailhead .n{font:10.5px var(--mono);color:var(--faint)}
.ov-caldetailhead button{margin-left:auto}
/* Same three colors as the strip and the legend. NOT .chgchip: those spell the stored ChangeKind
   of a jot as it stands now, and these three spell what one logged entry DID - a jot whose
   last_change is `done` can perfectly well appear here as the update that finished it. */
.ov-calk{font:10px var(--mono);text-transform:uppercase;letter-spacing:.04em;padding:2px 6px;
  border-radius:4px;flex:none;font-weight:600}
.ov-calk.add{background:var(--good-wash);color:var(--good)}
.ov-calk.upd{background:var(--info-wash);color:var(--info)}
.ov-calk.del{background:var(--bad-wash);color:var(--bad)}

.taskbits{display:flex;gap:6px;align-items:center}
.priochip{font:10px var(--mono);text-transform:uppercase;letter-spacing:.04em;padding:2px 6px;
  border-radius:4px}
.priochip.pr-high{background:var(--bad-wash);color:var(--bad)}
.priochip.pr-low{background:var(--sunk);color:var(--faint)}
.duechip{font:10.5px var(--mono);color:var(--faint);padding:2px 6px;border-radius:4px;
  background:var(--sunk)}
.duechip.over{background:var(--bad-wash);color:var(--overdue);font-weight:600}
.tag.tag-done{background:var(--good-wash);color:var(--good)}
.mcard.done{opacity:.6}
.mcard.done .title{text-decoration:line-through;text-decoration-color:var(--faint)}

.ov-health .lead{font-size:12.5px;color:var(--good);margin-bottom:12px;line-height:1.5}
.ov-health .vrow{cursor:default;padding:6px 0}
.ov-health .vrow:hover{background:transparent}

/* the copy-into-a-fresh-agent-session prompt - a preview you can read, not a wall to scroll */
.promptbox{border:1px solid var(--line);background:var(--sunk);border-radius:var(--r);
  padding:11px 13px;font:11.5px/1.65 var(--mono);color:var(--body);white-space:pre-wrap;
  max-height:150px;overflow:hidden;position:relative;transition:max-height .15s ease}
.promptbox.open{max-height:none}
.promptbox:not(.open)::after{content:"";position:absolute;left:0;right:0;bottom:0;height:44px;
  background:linear-gradient(transparent,var(--sunk))}
.colhead{display:flex;align-items:baseline;gap:8px;margin:22px 0 11px}
.colhead:first-child{margin-top:0}
.colhead h2{margin:0;font-size:13px;font-weight:600;color:var(--ink)}
.colhead span{font-size:11.5px;color:var(--faint)}

/* ---------- notes / empty ---------- */
.empty{text-align:center;padding:44px 20px;color:var(--faint)}
.empty b{display:block;color:var(--dim);font-size:14px;font-weight:500;margin-bottom:5px}
.note{border:1px solid var(--line);border-left:3px solid var(--dim);background:var(--panel);
  padding:9px 12px;border-radius:6px;margin-bottom:10px;font-size:13px;color:var(--body)}
.note.warn{border-left-color:var(--warn);background:var(--warn-wash);border-color:var(--warn-line);
  color:var(--warn)}
.note.good{border-left-color:var(--good);background:var(--good-wash);border-color:var(--good-line);
  color:var(--good)}
.note.bad{border-left-color:var(--bad);background:var(--bad-wash);border-color:var(--bad-line);
  color:var(--bad)}

/* ---------- tags view ---------- */
.sect{font:11px var(--mono);color:var(--faint);text-transform:uppercase;letter-spacing:.08em;
  margin:22px 0 9px}
.sect:first-child{margin-top:2px}
.cluster{border:1px solid var(--warn-line);background:var(--warn-wash);border-radius:var(--r);
  padding:12px 13px;margin-bottom:8px}
.cluster .lead{font-size:12.5px;color:var(--warn);margin-bottom:9px}
.vrow{display:flex;align-items:center;gap:10px;padding:6px 9px;border-radius:5px;
  cursor:pointer;position:relative;overflow:hidden}
.vrow:hover{background:var(--sunk)}
.vrow .fill{position:absolute;left:0;top:0;bottom:0;background:var(--accent-wash);z-index:0}
.vrow > *{position:relative;z-index:1}
.vrow .n{font:11px var(--mono);color:var(--dim);margin-left:auto}
.vrow .when{font:10px var(--mono);color:var(--faint);width:70px;text-align:right}

/* ---------- detail ---------- */
/* Slug left, id right: the id is the thing you occasionally need to quote and never need to read,
   so it sits at the far end in mono at the size of a footnote. */
.dhead{display:flex;align-items:baseline;gap:12px;margin-bottom:14px}
.dhead h3{margin:0;font-size:16px;color:var(--ink);font-weight:600;overflow-wrap:anywhere}
.dhead .dback{align-self:center;padding:3px 9px}
.dhead .did{margin-left:auto;font:10.5px var(--mono);color:var(--faint);flex:none}
.dmeta{font:11px var(--mono);color:var(--faint);line-height:1.7;margin-top:12px;
  padding-top:11px;border-top:1px solid var(--line-soft)}
.dmeta div{display:flex;gap:8px}
.dmeta i{font-style:normal;color:var(--dim);width:62px;flex:none}
label{display:block;font:10px var(--mono);text-transform:uppercase;letter-spacing:.08em;
  color:var(--faint);margin:14px 0 5px}
label u{text-decoration:none;color:var(--accent-ink);text-transform:none;letter-spacing:0;
  font-family:var(--sans);font-size:11px;margin-left:6px}
.actions{display:flex;gap:8px;margin-top:20px;padding-top:14px;
  border-top:1px solid var(--line-soft);flex-wrap:wrap}

/* ---------- toast ---------- */
#toast{position:fixed;bottom:20px;left:50%;transform:translateX(-50%) translateY(8px);z-index:60;
  padding:10px 16px;border-radius:8px;font-size:13px;max-width:min(520px,90vw);
  box-shadow:0 6px 24px rgba(0,0,0,.16);opacity:0;pointer-events:none;
  display:flex;align-items:center;gap:12px;transition:opacity .16s,transform .16s}
#toast.show{opacity:1;transform:translateX(-50%) translateY(0);pointer-events:auto}
#toast.ok{background:var(--good-wash);color:var(--good);border:1px solid var(--good-line)}
#toast.err{background:var(--bad-wash);color:var(--bad);border:1px solid var(--bad-line)}
#toast.warn{background:var(--warn-wash);color:var(--warn);border:1px solid var(--warn-line)}
#toast .undo{flex:none;font:inherit;font-weight:700;text-decoration:underline;background:none;
  border:0;padding:0;cursor:pointer;color:inherit}

/* ---- synapse grounds ----
   Resting cards go through :where(), at the specificity of the plain rule, so hover, selected,
   overdue and done keep their own surfaces. */
:root[data-palette="synapse"] body{background:radial-gradient(90% 60% at 92% 0,#d3f1fb,transparent 70%),radial-gradient(80% 60% at 20% 0,#dcd6ff,transparent 70%),#e9eefb}
:root[data-palette="synapse-dark"] body{background:radial-gradient(70% 55% at 62% 0,#1d1d5c,transparent 75%),radial-gradient(50% 60% at 100% 60%,#0b2c4d,transparent 75%),#070b1c}
:root[data-palette^="synapse"] #side{color:var(--body);border-right-color:#33459077;
  background:radial-gradient(130% 34% at 0 0,#3a259e99,transparent),radial-gradient(130% 40% at 100% 100%,#0b4a7399,transparent),#0a0e27}
:root[data-palette="synapse-dark"] #topbar{background:#0c1130cc}
:root[data-palette="synapse"] #topbar{background:#ffffffb8}
:root[data-palette^="synapse"] nav button.on{color:#fff;background:linear-gradient(110deg,#5b3df0,#0f7fc4)}
:root[data-palette^="synapse"] nav button.on .pill{background:#ffffff2e;color:#fff}
:where(:root[data-palette="synapse-dark"]) .mcard,:where(:root[data-palette="synapse-dark"]) .ov-trow,:where(:root[data-palette="synapse-dark"]) .dsect{background:linear-gradient(160deg,#191c4b,#0f1d40)}
:where(:root[data-palette="synapse-dark"]) .ov-panel{background:linear-gradient(160deg,#171944,#0d1a3a)}

/* ================================ RAZOR FINISH =========================================
   A finish, not just colours: surfaces are graphite ramps with a 1px GRADIENT edge (bright along
   the top, fading down the sides), a specular streak on the top edge of each card, and wells for
   anything you type into. A gradient border needs `border:1px solid transparent` plus a two-layer
   background - fill on padding-box, edge on border-box - which no colour token can express, so
   this lives here, scoped to the palette, rather than as defaults every palette would inherit.

   SPECIFICITY IS SPLIT ON PURPOSE. Backgrounds go at full strength, because every surface state
   below has to repaint them as a padding-box/border-box pair anyway. Resting shadows and border
   colours go through :where(), i.e. at the specificity of the plain rule they replace, so the
   elevation ladder's states - hover, selected, High, overdue, done, needs-input - still win with
   their own shadows and borders exactly as they do in every other palette. */
:root[data-palette^="obsidian"] body{background:var(--razor-ground)}
:root[data-palette^="obsidian"] #side{background:var(--razor-side);border-right-color:rgba(0,0,0,.55);
  box-shadow:1px 0 0 rgba(255,255,255,.05)}
:root[data-palette^="obsidian"] #topbar{background:var(--razor-top);border-bottom-color:rgba(0,0,0,.55);
  box-shadow:0 1px 0 rgba(255,255,255,.05)}

/* cards */
:where(:root[data-palette^="obsidian"]) .mcard,:where(:root[data-palette^="obsidian"]) .ov-panel,:where(:root[data-palette^="obsidian"]) .ov-trow,:where(:root[data-palette^="obsidian"]) .dsect{box-shadow:var(--razor-lift)}
:where(:root[data-palette^="obsidian"]) .ov-panel,:where(:root[data-palette^="obsidian"]) .dsect{position:relative;border-color:transparent}
/* The category bar on a card and the priority bar on a TODO row keep their colour. */
:where(:root[data-palette^="obsidian"]) .mcard{border-right-color:transparent;border-bottom-color:transparent;border-left-color:transparent}
:where(:root[data-palette^="obsidian"]) .ov-trow{border-top-color:transparent;border-right-color:transparent;border-bottom-color:transparent}
:root[data-palette^="obsidian"] .ov-panel,:root[data-palette^="obsidian"] .dsect{
  background:var(--razor-surface) padding-box,var(--razor-edge) border-box}
:root[data-palette^="obsidian"] .mcard,:root[data-palette^="obsidian"] .ov-trow{
  background:var(--razor-card) padding-box,var(--razor-edge) border-box}
:root[data-palette^="obsidian"] .mcard:not(.sel):hover{border-right-color:transparent;border-bottom-color:transparent;
  border-left-color:transparent}
:root[data-palette^="obsidian"] .ov-trow:hover{border-top-color:transparent;border-right-color:transparent;
  border-bottom-color:transparent}
:root[data-palette^="obsidian"] .mcard:hover,:root[data-palette^="obsidian"] .mcard.sel,:root[data-palette^="obsidian"] .mcard.fresh,:root[data-palette^="obsidian"] .ov-trow:hover,
:root[data-palette^="obsidian"] .ov-todocol.pr-high .ov-trow,:root[data-palette^="obsidian"] .ov-todocol .ov-trow.over{
  background:var(--razor-card-up) padding-box,var(--razor-edge-hi) border-box}
:root[data-palette^="obsidian"] .ov-todocol .ov-trow.done{background:var(--sunk)}
:root[data-palette^="obsidian"] .ov-trow.needs-input{background:var(--bad)}
/* Obsidian Medium's mid-grey cards hold saturated red text at ~2:1 however bright the red is, so
   there the overdue stamp and chip flip to white on a red pill; the lone icon gets a lighter red. */
:root[data-palette="obsidian-medium"]{--overdue:#ff6161}
:root[data-palette="obsidian-medium"] .ov-tdue.over,:root[data-palette="obsidian-medium"] .duechip.over{
  background:#d91c1c;color:#fff;border-radius:4px;padding:1px 7px;width:fit-content}
:root[data-palette="obsidian-medium"] .ov-tdue.over .rel{color:rgba(255,255,255,.85)}
:root[data-palette^="obsidian"] .ov-todo{border-color:transparent;border-left-color:var(--todo-bar);
  background:linear-gradient(180deg,var(--todo-top),var(--todo-bot)) padding-box,var(--razor-edge) border-box;
  box-shadow:var(--razor-lift),0 3px 16px -6px color-mix(in srgb,var(--todo-glow) 40%,transparent)}
/* The specular streak: a hot 1px line on the top edge, centred, fading out both ways. On a card
   it sits on the outer edge of the 3px category bar, which reads as the bar catching the light. */
:root[data-palette^="obsidian"] .mcard::after,:root[data-palette^="obsidian"] .ov-panel::after,:root[data-palette^="obsidian"] .dsect::after{content:"";position:absolute;top:-1px;
  left:16%;right:16%;height:1px;pointer-events:none;
  background:linear-gradient(90deg,rgba(255,255,255,0),rgba(255,255,255,.75),rgba(255,255,255,0))}
:root[data-palette^="obsidian"] .mcard::after{top:-3px}

/* dialogs - same edge, but the ladder's top rung for the shadow */
:root[data-palette^="obsidian"] dialog{border-color:transparent;background:var(--razor-surface) padding-box,var(--razor-edge) border-box}
:root[data-palette^="obsidian"] dialog#detail-dialog{background:var(--razor-dialog) padding-box,var(--razor-edge) border-box}
/* The dialog's X: a small round key, raised like the others, ink brightening on hover. */
:root[data-palette^="obsidian"] dialog#detail-dialog .dclose{width:32px;height:32px;border-radius:50%;color:var(--razor-key-ink-hi);
  background:var(--razor-key) padding-box,var(--razor-key-edge) border-box;box-shadow:var(--razor-key-lift)}
:root[data-palette^="obsidian"] dialog#detail-dialog .dclose:hover{background:var(--razor-key-hover) padding-box,var(--razor-key-edge) border-box}
:root[data-palette^="obsidian"] dialog#detail-dialog .dclose:active{box-shadow:var(--sunk-shadow)}

/* Scrollbars: a graphite key riding in a clear track. WebKit/Blink take the pseudo-elements;
   Firefox only understands scrollbar-color, and Chrome drops the pseudo-elements once that is
   set, so it is fenced to Firefox. */
:root[data-palette^="obsidian"] ::-webkit-scrollbar{width:12px;height:12px;cursor:default}
:root[data-palette^="obsidian"] ::-webkit-scrollbar-track,:root[data-palette^="obsidian"] ::-webkit-scrollbar-corner{background:transparent;cursor:default}
:root[data-palette^="obsidian"] ::-webkit-scrollbar-thumb{border:3px solid transparent;border-radius:999px;cursor:default;
  background:var(--razor-knob) padding-box;box-shadow:inset 0 1px 0 rgba(255,255,255,.12)}
:root[data-palette^="obsidian"] ::-webkit-scrollbar-thumb:hover{background:var(--razor-key-hover) padding-box}
@supports (-moz-appearance:none){:root[data-palette^="obsidian"] *{scrollbar-color:var(--faint) transparent;scrollbar-width:thin}}

/* keys: plain buttons */
:root[data-palette^="obsidian"] button.btn:not(.primary):not(.warnfill):not(.badfill){color:var(--razor-key-ink);border-color:transparent;
  background:var(--razor-key) padding-box,var(--razor-key-edge) border-box;box-shadow:var(--razor-key-lift)}
:root[data-palette^="obsidian"] button.btn:not(.primary):not(.warnfill):not(.badfill):hover{color:var(--razor-key-ink-hi);
  background:var(--razor-key-hover) padding-box,var(--razor-key-edge) border-box}
:root[data-palette^="obsidian"] button.btn:not(.primary):not(.warnfill):not(.badfill):active{box-shadow:var(--sunk-shadow)}
/* filled: the accent ramp under a bright lit edge, glowing in its own hue. White text, not the
   recipe's var(--panel) - a mid blue carries white far better than near-black. */
:root[data-palette^="obsidian"] button.primary{color:#fff;text-shadow:0 -1px 0 rgba(0,0,0,.25);border-color:transparent;
  background:var(--razor-fill) padding-box,var(--razor-lit-edge) border-box;
  box-shadow:inset 0 1px 0 rgba(255,255,255,.35),0 1px 1px rgba(0,0,0,.6),0 10px 26px -8px var(--razor-glow)}
:root[data-palette^="obsidian"] button.warnfill{border-color:transparent;
  background:linear-gradient(var(--cta-ang),var(--cta-a),var(--cta-b)) padding-box,var(--razor-lit-edge) border-box}
:root[data-palette^="obsidian"] button.badfill{border-color:transparent;
  background:linear-gradient(170deg,var(--bad2),var(--bad)) padding-box,var(--razor-lit-edge) border-box}
:root[data-palette^="obsidian"] button.primary:active,:root[data-palette^="obsidian"] button.warnfill:active,:root[data-palette^="obsidian"] button.badfill:active{box-shadow:var(--sunk-shadow)}
:root[data-palette^="obsidian"] .chip.on,:root[data-palette^="obsidian"] .prio label.on{color:#fff;background:var(--razor-fill)}

/* nav: the selected item is a raised key, not a tinted wash */
:root[data-palette^="obsidian"] nav button{border:1px solid transparent}
:root[data-palette^="obsidian"] nav button:hover{background:rgba(255,255,255,.04)}
:root[data-palette^="obsidian"] nav button.on{color:#fff;box-shadow:0 2px 6px -2px rgba(0,0,0,.7);
  background:var(--razor-raised) padding-box,
    linear-gradient(180deg,rgba(255,255,255,.24),rgba(255,255,255,.03) 70%,rgba(0,0,0,.3)) border-box}

/* segmented bar: a sunk track with the chosen segment raised out of it */
:root[data-palette^="obsidian"] .viewtoggle{padding:2px;gap:2px;border-radius:8px;border-color:transparent;
  background:var(--razor-well) padding-box,linear-gradient(180deg,rgba(0,0,0,.6),rgba(255,255,255,.10)) border-box;
  box-shadow:inset 0 1px 3px rgba(0,0,0,.6)}
:root[data-palette^="obsidian"] .viewtoggle button,:root[data-palette^="obsidian"] .viewtoggle button+button{background:transparent;border:1px solid transparent;
  border-radius:6px}
:root[data-palette^="obsidian"] .viewtoggle button.on{color:var(--razor-key-ink-hi);box-shadow:0 1px 2px rgba(0,0,0,.6),0 4px 10px -4px rgba(0,0,0,.7);
  background:var(--razor-raised) padding-box,
    linear-gradient(180deg,rgba(255,255,255,.34),rgba(255,255,255,.04) 60%,rgba(0,0,0,.4)) border-box}

/* wells. The editor's own fields keep their light --field-bg (see #detail input): an id rule, so
   it outranks this and only the edge and the inset reach them. */
:root[data-palette^="obsidian"] input:not([type=radio]):not([type=checkbox]),:root[data-palette^="obsidian"] select,:root[data-palette^="obsidian"] textarea{
  color:var(--razor-well-ink);border-color:rgba(0,0,0,.75);background:var(--razor-well);
  box-shadow:var(--sunk-shadow)}
:root[data-palette^="obsidian"] input:not([type=radio]):not([type=checkbox]):focus,:root[data-palette^="obsidian"] select:focus,:root[data-palette^="obsidian"] textarea:focus{
  border-color:var(--accent);
  box-shadow:0 0 0 3px var(--razor-ring),0 0 18px -4px var(--razor-glow),var(--sunk-shadow)}
:root[data-palette^="obsidian"] .toggle{background:var(--razor-well);border-color:rgba(0,0,0,.6);box-shadow:inset 0 2px 4px rgba(0,0,0,.6)}
:root[data-palette^="obsidian"] .toggle i{background:var(--razor-knob);box-shadow:0 1px 1px rgba(0,0,0,.5)}
:root[data-palette^="obsidian"] .toggle.on{background:var(--razor-fill);border-color:var(--accent);
  box-shadow:inset 0 2px 4px rgba(0,0,0,.35),0 0 14px -3px var(--razor-glow)}
:root[data-palette^="obsidian"] .toggle.on i{background:linear-gradient(180deg,#fff,#d3d8e0)}

/* tag and filter chips: small raised pills */
:root[data-palette^="obsidian"] .tag:not(.res):not(.action),:root[data-palette^="obsidian"] .chip:not(.on){border:1px solid transparent;
  background:var(--razor-pill) padding-box,
    linear-gradient(180deg,rgba(255,255,255,.20),rgba(255,255,255,.03)) border-box;
  box-shadow:0 1px 2px rgba(0,0,0,.5)}

/* Engraved dividers: the dark line is --line-soft; a 1px catch-light under it is what makes it
   read as cut into the surface. A border-top divider gets the light as an inset on its own top
   edge, a border-bottom one as an outset below. */
:root[data-palette^="obsidian"] .side-foot,:root[data-palette^="obsidian"] .ov-actfoot,:root[data-palette^="obsidian"] .dmeta,:root[data-palette^="obsidian"] .actions,:root[data-palette^="obsidian"] .ov-caldetail{
  border-top-color:var(--line-soft);box-shadow:inset 0 1px 0 rgba(255,255,255,.05)}
:root[data-palette^="obsidian"] .daybar,:root[data-palette^="obsidian"] .ov-arow,:root[data-palette^="obsidian"] .ov-actplot{border-bottom-color:var(--line-soft);
  box-shadow:0 1px 0 rgba(255,255,255,.05)}
:root[data-palette^="obsidian"] .md hr{border-top-color:var(--line-soft);box-shadow:0 1px 0 rgba(255,255,255,.05)}

/* Embossed headings: lit from above, so the shadow drops straight down by one pixel. */
:root[data-palette^="obsidian"] h1,:root[data-palette^="obsidian"] h2,:root[data-palette^="obsidian"] h3,:root[data-palette^="obsidian"] .brand{text-shadow:0 1px 0 rgba(0,0,0,.6)}

/* Status light: the connection line becomes a raised pill, and its dot glows in its own colour. */
:root[data-palette^="obsidian"] .live{display:inline-flex;max-width:100%;height:26px;padding:0 11px;border-radius:999px;
  color:var(--body);font-weight:500;border:1px solid transparent;box-shadow:0 1px 2px rgba(0,0,0,.5);
  background:var(--razor-pill) padding-box,
    linear-gradient(180deg,rgba(255,255,255,.20),rgba(255,255,255,.03)) border-box}
:root[data-palette^="obsidian"] .dot{box-shadow:0 0 0 3px rgba(61,220,132,.14),0 0 8px rgba(61,220,132,.7)}
:root[data-palette^="obsidian"] .dot.off{box-shadow:0 0 0 3px rgba(255,128,128,.14),0 0 8px rgba(255,128,128,.7)}

/* ---- razor GEOMETRY: the mockup's proportions, not just its surfaces ----
   Rounder and roomier: 16px enclosures, 10px keys and wells, 44px controls, 24px between cards.
   Kept as its own block so the finish can be tried with or without it - delete this and the
   razor palettes fall back to Loom's standard spacing with everything else intact. */
:root[data-palette^="obsidian"]{--r:16px}
:root[data-palette^="obsidian"] #list{padding:28px 32px 64px}
:root[data-palette^="obsidian"] .cardgrid{gap:24px}
:root[data-palette^="obsidian"] .ov-row{gap:24px;margin-bottom:24px}
:root[data-palette^="obsidian"] .contentwrap>.ov-panel{margin-bottom:24px}
:root[data-palette^="obsidian"] .mcard{border-radius:16px;padding:20px 22px 18px;gap:11px}
:root[data-palette^="obsidian"] .ov-panel{border-radius:16px;padding:20px 22px}
:root[data-palette^="obsidian"] .ov-todo{padding-left:21px}
:root[data-palette^="obsidian"] .ov-todocols{gap:22px}
:root[data-palette^="obsidian"] .ov-trow{border-radius:12px;padding:13px 15px 12px;margin-bottom:12px}
/* Pills: fully round, bold sans caps, a recessed fill under a faint lit ring - the mockup's
   chips rather than Loom's square mono tags. Coloured chips keep their own wash and ink. */
:root[data-palette^="obsidian"] .ov-tchip,:root[data-palette^="obsidian"] .catpill{border-radius:999px;padding:3px 9px;
  font:700 10px var(--sans);letter-spacing:.07em;border:1px solid transparent;
  box-shadow:inset 0 1px 2px rgba(0,0,0,.35),0 1px 0 rgba(255,255,255,.06)}
:root[data-palette^="obsidian"] .ov-tchip.todo{background:rgba(0,0,0,.16);border-color:rgba(255,255,255,.12)}
:root[data-palette^="obsidian"] .ov-tchip.pr-high{border-color:transparent}
:root[data-palette^="obsidian"] .tag{border-radius:999px;padding:2px 9px}
:root[data-palette^="obsidian"] .dsect{border-radius:14px;padding:16px 18px 18px;margin-bottom:16px}
:root[data-palette^="obsidian"] dialog{border-radius:16px}

/* keys */
:root[data-palette^="obsidian"] button.btn{min-height:44px;padding:0 18px;border-radius:10px;font:500 14px var(--sans);
  display:inline-flex;align-items:center;justify-content:center;gap:8px}
:root[data-palette^="obsidian"] button.btn.tiny{min-height:32px;padding:0 12px;border-radius:8px;font-size:12.5px}
:root[data-palette^="obsidian"] nav{gap:4px}
:root[data-palette^="obsidian"] nav button{height:44px;border-radius:9px;gap:12px;font:500 14px var(--sans)}
:root[data-palette^="obsidian"] .chip{padding:5px 12px;font-size:12.5px}
:root[data-palette^="obsidian"] .prchip span,:root[data-palette^="obsidian"] .completebtn{height:30px;padding:0 14px;border-radius:9px}

/* segmented bar and switches at the mockup's size */
:root[data-palette^="obsidian"] .viewtoggle{padding:4px;gap:4px;border-radius:11px}
:root[data-palette^="obsidian"] .viewtoggle button{height:34px;padding:0 12px;border-radius:8px;align-items:center}
:root[data-palette^="obsidian"] .toggle{width:48px;height:28px}
:root[data-palette^="obsidian"] .toggle i{top:2px;left:2px;width:22px;height:22px}
:root[data-palette^="obsidian"] .toggle.on i{left:22px}

/* wells. Padding goes in at the plain rule's own strength so the search boxes, which pad round
   an icon, keep theirs. */
:root[data-palette^="obsidian"] input:not([type=radio]):not([type=checkbox]),:root[data-palette^="obsidian"] select,:root[data-palette^="obsidian"] textarea{border-radius:10px}
:where(:root[data-palette^="obsidian"]) input,:where(:root[data-palette^="obsidian"]) select{padding:10px 14px}
:where(:root[data-palette^="obsidian"]) textarea{padding:11px 14px}
:root[data-palette^="obsidian"] .navsearch input{height:42px}
:root[data-palette^="obsidian"] .search input{padding-top:12px;padding-bottom:12px}
:root[data-palette^="obsidian"] .search svg{top:15px}
:root[data-palette^="obsidian"] .tag{border-radius:999px;padding:2px 9px}

)HTML"
#include "web/AgentsStyle.h"
R"HTML(
</style>
</head>
<body>

<div id="shell">

  <aside id="side">
    <div class="brand">
      <img src="/icon.png" width="38" height="38" alt="">
      Loom
      <button type="button" id="about-btn" title="Help" aria-label="Help">
        <svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round">
          <circle cx="8" cy="8" r="6.3"/><path d="M6.1 6.3a2 2 0 0 1 3.8.7c0 1.3-1.9 1.5-1.9 2.9"/><path d="M8 12v.1"/>
        </svg>
      </button>
    </div>

    <nav id="nav"></nav>

    <div class="side-cta">
      <button type="button" class="btn primary" id="new-jot-btn">+ New Jot</button>
      <button type="button" class="btn warnfill" id="new-todo-btn">+ New TODO</button>
    </div>

    <div class="side-foot">
      <div class="footrow">
        <div id="live-slot"></div>
        <button type="button" class="shieldbtn" id="watch-btn" title="Watched source files">
          <svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5"
               stroke-linecap="round" stroke-linejoin="round">
            <path d="M2 4.5h5l1.3 1.5H14v6a1 1 0 0 1-1 1H2a1 1 0 0 1-1-1v-6.5a1 1 0 0 1 1-1Z"/>
          </svg>
        </button>
        <button type="button" class="shieldbtn" id="acl-btn" title="Access list">
          <svg id="acl-icon" viewBox="0 0 16 16" fill="none" stroke="currentColor"
               stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"></svg>
        </button>
      </div>
      <button type="button" class="btn tiny" id="notif-btn" title="Browser reminders for due TODOs">
        <svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round" stroke-linejoin="round">
          <path d="M4 6.2a4 4 0 0 1 8 0c0 3 1 4 1.4 4.6H2.6C3 10.2 4 9.2 4 6.2Z"/><path d="M6.6 13a1.5 1.5 0 0 0 2.8 0"/>
        </svg>
        <span id="notif-label">Reminders</span>
      </button>
      <select id="palette-select" title="Color theme">
        <optgroup label="Synapse">
          <option value="synapse">Synapse Light</option>
          <option value="synapse-dark">Synapse Dark</option>
        </optgroup>
        <optgroup label="Vivid">
          <option value="aurora">Aurora</option>
        </optgroup>
        <optgroup label="Light">
          <option value="slate">Slate</option>
          <option value="lagoon">Lagoon</option>
          <option value="nord">Nord</option>
          <option value="twilight">Twilight</option>
        </optgroup>
        <optgroup label="Medium">
          <option value="storm">Storm</option>
          <option value="obsidian-medium">Obsidian Medium</option>
        </optgroup>
        <optgroup label="Dark">
          <option value="nord-dark">Nord Dark</option>
          <option value="twilight-dark">Twilight Dark</option>
          <option value="obsidian">Obsidian Razor</option>
        </optgroup>
      </select>
    </div>
  </aside>

  <div id="mainwrap">
    <header id="topbar">
      <div class="navsearch">
        <svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6">
          <circle cx="7" cy="7" r="4.5"/><path d="M10.5 10.5L14 14"/>
        </svg>
        <input id="navsearch-input" placeholder="Search everything…">
        <span class="kbd">/</span>
      </div>
      <button type="button" class="btn tiny" id="cleartags-btn" title="Remove all tag filters"
              hidden>Clear</button>
      <label class="topopt" id="showdone-opt" hidden
             title="Completed TODOs keep their todo tag - this is where they went">
        <input type="checkbox" id="showdone-cb"><span id="showdone-label">Show completed</span>
      </label>
      <div class="stats" id="stats"></div>
      <button type="button" class="btn tiny" id="agent-btn">Brief a fresh agent</button>
    </header>

    <main>
      <div class="pane" id="list"></div>
    </main>
  </div>

</div>

<div id="toast"></div>

<dialog id="about">
  <div class="abouthero"><img src="/icon-full.png" alt=""></div>
  <!-- autofocus here, on the top of the document, because showModal() otherwise hands focus to the
       first focusable descendant - which in a help dialog made of prose is the Close button at the
       very bottom. The browser then scrolls that into view, and the help opened at its own footer
       every single time. tabindex="-1" makes this div a legal focus target without putting it in
       the tab order; the ring is suppressed in CSS. -->
  <div class="body" tabindex="-1" autofocus>
    <h2>Loom</h2>
    <p>The weaver at the loom, working the same threads Loom keeps for you - jots pulled taut
       into memory, one strand at a time.</p>

    <h3>What this is</h3>
    <p>A single shared notebook. Every record - note, fact, task, reminder - is a <b>jot</b>:
       free text, plus optional tags and a summary. There's no separate "task" or "memory" type;
       a plain jot becomes a TODO just by picking up a <code>todo</code> tag, a priority, or a
       due date, and stops being one the moment none of those apply.</p>

    <h3>Tabs</h3>
    <p><b>Synapse</b> - a 3D map of your computers and agents, with a colored marker for each project and the routes it takes between them.
       Drag to turn it, scroll to zoom in on whatever is under the pointer, and click empty space to see the whole map again. It stops while you point at something, and a card shows how that is doing and what it needs. Point at a project in the list to turn the map to its stops; click anything to open it and reply. Turning gears and a circling light mean an agent is working. The <b>?</b> button shows the map key; point at a symbol in it to see what it means.
       <b>Waiting on you</b> lists what needs an answer, then the TODOs tagged <code>for:human</code>; answer or close each one there.
       <b>Devices</b> chooses which computers are drawn and shows how each one is doing.</p>
    <p><b>Dashboard</b> - the TODOs &amp; Reminders panel, recent activity, tag distribution,
       and drift warnings, all at a glance.<br>
       <b>Search</b> - find anything by text or tag; toggle card/list view; open a result to
       read or edit it.<br>
       <b>Tags</b> - every tag in use, with counts and possible near-duplicates flagged.<br>
       <b>Health</b> - store size, persistence (WAL/snapshot) status, and admin actions.</p>

    <h3>Naming and linking</h3>
    <p>Give a jot a <b>slug</b> (its optional <code>name</code>) to make it addressable: link to
       it from another jot with <code>[[slug]]</code>, or write to it again with the same slug to
       update it in place instead of creating a duplicate.</p>

    <h3>TODOs &amp; reminders</h3>
    <p>Open any jot and click <b>Make this a TODO</b> to reveal Priority and Due - or just add a
       <code>todo</code>/<code>warning</code>/<code>error</code> tag, which does the same thing
       automatically. TODOs get their own panel on the Dashboard, split into High/Normal/Low
       columns; drag a card between columns to reprioritize it. A card leads with its summary and
       carries its slug at the foot; click it to open the editor, which is where every action on
       a TODO lives. <b>Priority</b> applies the moment you pick it - like Complete and Snooze,
       it's a write, not an edit waiting on Save, so closing the dialog keeps it. <b>Snooze</b>
       there just pushes the due date later - there's no separate snoozed state to keep track of. Anything past its due date gets a red outline around the
       whole card. <b>Complete</b> - the checkbox at the right end of the dialog's priority row - adds a
       <code>status:done</code> tag and drops it out of the panel, keeping <code>todo</code> so the
       finished work stays on the record; hit the same button again to bring it back exactly as
       it was.</p>
    <p><b>For me / For agents.</b> Tag a TODO <code>for:human</code> or <code>for:agent</code> to
       say who should <em>do</em> it, and the panel's filter will split the board that way. This is
       not the same as <code>source:</code>, which records the machine a jot was <em>written</em>
       from - an agent on azzorin can perfectly well write down something only you can do. A TODO
       with neither tag is unrouted and appears under <b>All</b> only; when All's count exceeds the
       other two put together, that gap is the untriaged pile.</p>

    <h3>What changed</h3>
    <p>Every row in <b>Recently changed</b> leads with what the last write to that jot actually
       did - <code>DONE</code>, <code>SNOOZED</code>, <code>ADDED</code>, <code>UPDATED</code> and
       so on. It is recorded on the jot itself at the moment of the write, by comparing the new
       version against the old one, so it still answers months later - long after the history log
       that could have reconstructed it has rotated away. Hover a label for what it means.
       A dash means the jot was written before Loom kept this, which is not the same as nothing
       having happened to it.</p>

    <h3>Notifications</h3>
    <p>The <b>Reminders</b> button in the header asks the browser for permission to show
       notifications. Once granted, this tab checks for due TODOs about once a minute and fires
       one notification 15 minutes before something's due and another right at the time - only
       while this tab is open. If the button says "blocked," your browser was told no at some
       point; undo that from the browser's own site-permissions UI (the icon in the address bar
       is the usual way in), then reload.</p>

    <h3>Shortcuts</h3>
    <p><code>/</code> jumps to the search box from anywhere. <code>Esc</code> closes whatever's
       open. <code>Ctrl/Cmd+Enter</code> saves the open jot.</p>

    <button type="button" class="btn" id="about-close">Close</button>
  </div>
</dialog>

<dialog id="agent-dialog">
  <div class="body">
    <h2>Brief a fresh agent</h2>
    <p>Paste this at the start of a new session so it knows Loom is here before it assumes
       anything about this project.</p>
    <div class="promptbox open" id="agent-prompt-text"></div>
    <div class="row" style="margin-top:12px">
      <button type="button" class="btn primary" id="agent-copy">Copy prompt</button>
      <button type="button" class="btn ghost" id="agent-close">Close</button>
    </div>
  </div>
</dialog>

<dialog id="attention-dialog">
  <div class="body">
    <h2>Needs attention</h2>
    <p>Watched source files are now ingested automatically in the background (every few seconds),
       not just when this opens - a file still listed below with an Ingest button means that failed
       and needs a manual retry. <b id="attention-count"></b> came in without a summary and haven't
       been triaged: dismiss any
       that don't actually need work, or copy the prompt below into an agent session to have it
       process the rest: write a summary, tag it, and fold it into existing memories where it
       belongs.</p>
    <div id="attention-files"></div>
    <div id="attention-list"></div>
    <div class="promptbox open" id="attention-prompt-text"></div>
    <div class="row" style="margin-top:12px">
      <button type="button" class="btn primary" id="attention-copy">Copy prompt</button>
      <button type="button" class="btn ghost" id="attention-close">Close</button>
    </div>
  </div>
</dialog>

<dialog id="purge-dialog">
  <div class="body">
    <div id="purge-ask">
      <h2>Request a purge</h2>
      <p>This erases <b id="purge-count"></b> from the snapshot, the write-ahead log and the history
         log - every version, not just the current one. It is the tool for something that should
         never have been written down, and it cannot be undone by anything, because the undo log is
         one of the things being erased.</p>
      <p>Nothing is erased now. This writes a request file and hands you a short procedure to
         follow - or to give an agent - which stops the service, purges, and starts it again.</p>
      <label for="purge-reason">Why</label>
      <input type="text" id="purge-reason" placeholder="e.g. pasted a live API key into a note">
      <div class="row" style="margin-top:14px">
        <button type="button" class="btn badfill" id="purge-submit">Write the request</button>
        <button type="button" class="btn ghost" id="purge-cancel">Cancel</button>
      </div>
    </div>
    <div id="purge-done" style="display:none">
      <h2>Purge requested</h2>
      <p>Nothing has been erased yet. Follow these steps, or paste them to an agent - the
         confirmation in step 1 is the point, so do not skip it.</p>
      <div class="purgesteps" id="purge-step"></div>
      <div class="row">
        <button type="button" class="btn primary" id="purge-copy">Copy instructions</button>
        <button type="button" class="btn ghost" id="purge-close">Close</button>
      </div>
    </div>
  </div>
</dialog>

<dialog id="acl-dialog">
  <div class="body">
    <h2>Access list</h2>
    <p>When this is on, Loom answers only the addresses listed here and refuses everything else -
       the dashboard, the API and MCP alike.</p>
    <div id="acl-err"></div>
    <div class="aclswitch">
      <input type="checkbox" id="acl-enabled">
      <label for="acl-enabled">Only answer listed addresses</label>
      <span class="sub" id="acl-count"></span>
    </div>
    <div class="aclcaller">
      You are <b id="acl-caller"></b>
      <button type="button" class="btn tiny" id="acl-addme">Add this address</button>
    </div>
    <div class="aclrules" id="acl-rules"></div>
    <div class="row" style="margin-bottom:14px">
      <input type="text" id="acl-input" placeholder="192.168.1.0/24  or  10.0.0.7"
             style="flex:2;min-width:120px">
      <input type="text" id="acl-note" placeholder="note (optional)" style="flex:1;min-width:90px">
      <button type="button" class="btn" id="acl-add">Add</button>
    </div>
    <p class="aclnote">This machine can always reach Loom, whatever the list says - that is what
       stops a typo here from locking you out permanently. Repair a bad list from a browser or
       curl on the server itself.</p>
    <div class="row">
      <button type="button" class="btn primary" id="acl-save">Save</button>
      <button type="button" class="btn ghost" id="acl-cancel">Cancel</button>
    </div>
  </div>
</dialog>

<dialog id="watch-dialog">
  <div class="body">
    <h2>Watched source files</h2>
    <p>Loom checks these paths for new content whenever the dashboard asks, not in the
       background - see the Needs Attention card. A file needs attention once its size AND its
       modified time have both moved since it was last ingested.</p>
    <div id="watch-err"></div>
    <div class="aclrules" id="watch-rules"></div>
    <div class="row" style="margin-bottom:14px">
      <input type="text" id="watch-input" placeholder="C:\Users\you\OneDrive\docs\jots\jots.log"
             style="flex:1;min-width:120px">
      <button type="button" class="btn" id="watch-add">Add</button>
    </div>
    <div class="row">
      <button type="button" class="btn primary" id="watch-save">Save</button>
      <button type="button" class="btn ghost" id="watch-cancel">Cancel</button>
    </div>
  </div>
</dialog>

<dialog id="detail-dialog">
  <button type="button" class="dclose" id="detail-close-x" aria-label="Close">
    <svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6">
      <path d="M3 3l10 10M13 3L3 13"/>
    </svg>
  </button>
  <div class="pane" id="detail"></div>
</dialog>

<script>
const $=s=>document.querySelector(s);
const el=(t,c,x)=>{const e=document.createElement(t);if(c)e.className=c;
                   if(x!==undefined)e.textContent=x;return e;};
const escHtml=s=>(s??'').toString().replace(/[&<>"]/g,c=>
  ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));

/* sortOrder/sinceWhen live here, not inside viewSearch(), for the same reason activeTags and
   lastQ do: viewSearch() is torn down and rebuilt on every render() - including the render() that
   just opening a result triggers - so filter state kept local to it would silently reset the
   instant a jot is clicked. */
let view='todos',sel=null,activeTags=new Set(),allTags=[],lastQ='',stats={},
    sortOrder='',sinceWhen='';
/* Refresh is the only lever this page has for "pull fresh data from the server", and until now it
   cost you whatever search you had going - a harder reset than anyone asking for fresh data meant
   to trigger. Seeding these same module-scope vars from storage at load, instead of the blank
   defaults above, means the first render() of Search picks them up automatically - it just reads
   these vars the way every later re-render already does (see the comment above).
   One JSON blob, not four keys: query/tags/order/since are one logical unit ("what Search is
   currently showing"), not four independent preferences, and saveSearchState() below always
   writes them together so they can never partially disagree after a crash mid-write.
   Guarded hard: a hand-edited or half-written blob must fall back to the ordinary empty state, not
   throw before the page has drawn anything. */
try{
  const raw=localStorage.getItem('loom-search-state');
  if(raw){
    const s=JSON.parse(raw);
    if(typeof s.q==='string')lastQ=s.q;
    if(Array.isArray(s.tags))activeTags=new Set(s.tags);
    if(typeof s.order==='string')sortOrder=s.order;
    if(typeof s.since==='string')sinceWhen=s.since;
  }
}catch(e){}
let cardMode='cards';try{cardMode=localStorage.getItem('loom-cardmode')||'cards';}catch(e){}
/* Completed TODOs keep their `todo` tag and add `status:done` - that pair IS the record that the
   work happened, so nothing ever drops out of the panel's source data. Hiding is therefore a view
   choice, and it defaults ON because "open work is todo minus status:done" is the project's own
   definition of open, and this panel is the open-work panel. */
let hideDoneTodos=true;try{hideDoneTodos=localStorage.getItem('loom-hide-done')!=='0';}catch(e){}
/* Which audience's open work the TODO panel is showing: 'all', 'human' or 'agent'. A VIEW choice
   like hideDoneTodos, remembered the same way, and defaulting to 'all' because a filter nobody
   asked for that hides work is how a todo goes missing. */
let todoAudience='all';try{todoAudience=localStorage.getItem('loom-todo-audience')||'all';}catch(e){}
/* Which day of the change calendar is expanded, as a Date.toDateString() key, or null for none.
   Module scope rather than a local in viewDashboard for the same reason todoAudience is: the
   dashboard re-renders itself every 15s, and a selection that lived inside the render would
   collapse on its own every quarter minute while being read. NOT persisted, unlike the palette -
   "show me what happened last Tuesday" is a question you finish answering in the same sitting. */
let calDay=null;
/* The rest of the calendar's module state, for the same reason. calDayAt is the open day's local
   midnight in ms - kept beside the key so nothing has to parse a toDateString() back into a date.
   calDayData holds that day's rows once fetched; calDayLoading stops the 15s re-render from firing
   a second fetch for a day already on its way. calMonthOffset is how many months back the grid's
   last month is: 0 ends on this month. */
let calDayAt=0,calDayData=null,calDayLoading=null,calMonthOffset=0;
const CAL_MONTHS=3;
/* The detail dialog opens minimal (summary/priority/due) or full, and detailExpanded says which.
   It is a PREFERENCE, not per-jot state: someone who works in the full form wants the full form on
   the next jot too, and having to click "More details" on every single open was the complaint.
   Persisted alongside the palette so the choice also survives a reload. detailForceTodo stays
   per-jot and still resets on a change of detailOpenedKey - "I turned THIS one into a TODO" is
   exactly the thing that must not leak to the next unrelated click. */
let detailExpanded=false,detailOpenedKey=null,detailForceTodo=false,detailEditing=false;
/* Jot-to-jot navigation inside the open dialog (a wikilink, a Linked card) pushes a browser history
   entry per hop, so the mouse/browser Back button steps back through the jots instead of leaving
   the page. detailTrail holds {id, linked} to go back to - linked remembers that jot's Linked list
   was open, so Back from a Linked card lands on that list again; closing the dialog rewinds whatever entries
   it pushed, so a later Back behaves exactly as it did before any of this. detailDirty is set by
   renderDetail, which is where the fields live. */
let detailTrail=[],trailUnwind=false,detailDirty=()=>false,detailShowLinked=false;
function openJot(j){
  if(sel&&sel.id&&j.id!==sel.id&&$('#detail-dialog').open){
    detailTrail.push({id:sel.id,linked:detailShowLinked});
    history.pushState({loomTrail:detailTrail.length},'');
  }
  detailShowLinked=false;
  sel=j;render();
}
try{detailExpanded=localStorage.getItem('loom-detail-expanded')==='1';}catch(e){}

/* A jot touched inside this window gets a highlight border wherever it renders (.mcard.fresh,
   .ov-arow.fresh). One tunable number in one place: the highlight answers "what moved since I
   last looked", and how long that stays worth flagging is pure taste, not a rule. */
const FRESH_MS=6*3600*1000;
const isFresh=j=>(Date.now()-(j.updated||j.id)/1000)<FRESH_MS;

/* undoFn turns a toast into a brief "in case that was a mistake" window - the checkmark on a
   TODO row, or a drag between priority columns, are both one accidental click/slip away from
   changing something, so the actions most likely to be hit by mistake carry an inline Undo
   rather than requiring a confirm dialog on every click (which would make the common, intended
   case slower to punish the rare accidental one). Stays up longer than a plain toast so there's
   real time to catch it. */
function toast(msg,kind,undoFn){
  const t=$('#toast');t.innerHTML='';t.append(document.createTextNode(msg));
  if(undoFn){
    const b=el('button','undo','Undo');b.type='button';
    b.onclick=function(){clearTimeout(t._t);t.className='';undoFn();};
    t.append(b);
  }
  t.className='show '+(kind||'ok');
  clearTimeout(t._t);t._t=setTimeout(()=>t.className='',undoFn?6000:3200);
}

/* EVERY call says it is the dashboard. The server needs that to tell the page apart from an agent:
   both talk to the same REST routes, and the activity meter leaves the dashboard's traffic out
   entirely - watching Loom is not using it, and this page's polling used to be most of what the
   Activity view drew. Without the header it would be counted as scripted REST. See
   core/ActivityMeter.h, eSurface and SurfaceFor().
   A label, not a credential; it grants nothing and is believed only by a graph. Merged into any
   headers the caller passed rather than replacing them, or every POST would lose its content type. */
async function api(path,opts){
  const o=Object.assign({},opts);
  o.headers=Object.assign({'X-Loom-Client':'dashboard'},o.headers||{});
  const r=await fetch(path,o);const text=await r.text();
  let body=null;try{body=text?JSON.parse(text):null;}catch(e){body={error:text};}
  if(!r.ok)throw Object.assign(new Error(body&&body.error?body.error:r.statusText),
                               {status:r.status,body});
  return body;
}

/* Ids are UTC microseconds; the browser renders them in the reader's own zone, which is the zone
   these notes were written in. */
const D=us=>new Date(us/1000);
function ago(us){
  const s=(Date.now()-us/1000)/1000;
  if(s<45)return'just now';
  if(s<3600)return Math.round(s/60)+'m ago';
  if(s<86400)return Math.round(s/3600)+'h ago';
  if(s<86400*7)return Math.round(s/86400)+'d ago';
  const d=D(us);
  return d.toLocaleDateString(undefined,{month:'short',day:'numeric',
    year:d.getFullYear()===new Date().getFullYear()?undefined:'numeric'});
}
const dayKey=us=>D(us).toDateString();
function dayLabel(us){
  const d=D(us),t=new Date();
  if(d.toDateString()===t.toDateString())return'Today';
  const y=new Date(t.getTime()-864e5);
  if(d.toDateString()===y.toDateString())return'Yesterday';
  return d.toLocaleDateString(undefined,{weekday:'long',month:'long',day:'numeric',
    year:d.getFullYear()===t.getFullYear()?undefined:'numeric'});
}
const stamp=us=>D(us).toLocaleString(undefined,
  {year:'numeric',month:'short',day:'numeric',hour:'2-digit',minute:'2-digit'});

/* ---------- header ---------- */
/* Counters go to the topbar readout; connection state goes to the floor of the rail. They used to
   sit in the same header cluster, which put "RAM only" - a thing you need to notice - at the same
   visual weight as a jot count you glance at. */
function setLive(cls,text){
  const H=$('#live-slot');H.innerHTML='';
  const L=el('div','live');L.append(el('i','dot'+cls));L.append(el('span',null,text));
  H.append(L);
}
async function refreshStats(){
  const S=$('#stats');
  try{
    stats=await api('/stats');const p=stats.persistence||{};
    S.innerHTML='';
    const add=(v,k)=>{const w=el('div','stat');w.append(el('b',null,v));
                      w.append(el('span',null,k));S.append(w);};
    add(stats.jots,'jots');add(stats.named,'named');add(stats.tags,'tags');
    if(p.enabled)add((p.wal_bytes/1024).toFixed(0)+'k','wal');
    setLive(p.enabled?'':' off',p.enabled?'persistent':'RAM only');
    drawNav();
  }catch(e){
    S.innerHTML='';
    /* 401 is not "unreachable" - the server answered, it just wants a token this page has no way
       to send. Saying so is the difference between "is loom down?" and "loom is running with
       --token". The stats block is gone either way, but the agent brief still gets built from
       here, and it needs to warn that every call it lists requires the header. */
    const bAuth=e.status===401;
    if(bAuth)stats={server:{auth:true}};
    setLive(' off',bAuth?'needs a token':'unreachable');
  }
}

/* The TODO card's chip-row glyphs. Same 16-unit grid and stroke as the nav icons. The agent is a
   robot head - antenna, two eyes - since the person glyph beside it needs an unmistakable opposite. */
const TODO_ICONS={
  todo:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round">'+
    '<rect x="2.2" y="2.2" width="11.6" height="11.6" rx="2.6"/><path d="m5.2 8.2 2 2 3.8-4.2"/></svg>',
  up:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">'+
    '<path d="M8 13.5V3M3.6 7.4 8 3l4.4 4.4"/></svg>',
  down:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">'+
    '<path d="M8 2.5V13M3.6 8.6 8 13l4.4-4.4"/></svg>',
  clock:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round">'+
    '<circle cx="8" cy="8" r="6.2"/><path d="M8 4.6V8l2.4 1.6"/></svg>',
  person:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round">'+
    '<circle cx="8" cy="5.2" r="2.8"/><path d="M2.6 14.2c.6-3 2.8-4.6 5.4-4.6s4.8 1.6 5.4 4.6"/></svg>',
  agent:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round">'+
    '<rect x="2.6" y="5" width="10.8" height="8.6" rx="2.4"/><path d="M8 5V2.6"/><circle cx="8" cy="2.2" r=".5"/>'+
    '<path d="M6 8.6v1.2M10 8.6v1.2"/></svg>'
};
const NAV_ICONS={
  todos:TODO_ICONS.todo,
  dashboard:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round">'+
    '<rect x="1.8" y="1.8" width="5" height="5" rx="1.2"/><rect x="9.2" y="1.8" width="5" height="5" rx="1.2"/>'+
    '<rect x="1.8" y="9.2" width="5" height="5" rx="1.2"/><rect x="9.2" y="9.2" width="5" height="5" rx="1.2"/></svg>',
  search:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round">'+
    '<circle cx="7" cy="7" r="4.5"/><path d="M10.5 10.5L14 14"/></svg>',
  tags:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round">'+
    '<path d="M6.2 2 4.7 14M11.3 2 9.8 14M3 6h11M2 10h11"/></svg>',
  health:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round">'+
    '<path d="M1.8 8h3l1.6-4 2.6 8 1.7-4h3.5"/></svg>',
  agents:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.4">'+
    '<circle cx="8" cy="8" r="2.6"/><circle cx="3" cy="3" r="1.6"/><circle cx="13" cy="3" r="1.6"/>'+
    '<circle cx="8" cy="14" r="1.5"/><path d="M4 4l2 2m6-2-2 2m-2 4.6v2"/></svg>',
  history:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round">'+
    '<path d="M2.4 8a5.6 5.6 0 1 0 1.7-4"/><path d="M2 2.6V6h3.4"/><path d="M8 5.2V8l2 1.4"/></svg>',
  /* Bars stepping up, not the Health view's heartbeat trace: this is throughput over time, and the
     two views sit next to each other in the rail where a second squiggle would read as a duplicate. */
  activity:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round">'+
    '<path d="M2.2 13.2V9.4M6.1 13.2V5.6M10 13.2V7.8M13.9 13.2V3.2"/></svg>'
};
const VIEWS=[['todos','TODOs'],['dashboard','Dashboard'],['agents','Synapse'],['search','Search'],['tags','Tags'],
             ['history','History'],['activity','Activity'],['health','Health']];
/* A bare refresh used to always reopen Dashboard, discarding whatever tab you'd actually been on -
   restore the last one instead of defaulting past it. Checked against VIEWS rather than trusted
   outright: a name a nav click stored before some LATER version renamed or dropped that view must
   fall back quietly to Dashboard, not leave `view` pointing at a tab drawNav() can never render. */
try{
  const savedView=localStorage.getItem('loom-view');
  if(savedView&&VIEWS.some(v=>v[0]===savedView))view=savedView;
}catch(e){}
let navTabEls=[];
/* The Clear control sits next to the search field because that is where someone looks when the
   result list is smaller than they expected - so it clears BOTH halves of "why am I seeing this":
   the typed query and the tag selection. Clearing only the chips left the box still narrowing the
   results and the button still lit, which looked broken.
   Hidden rather than disabled while nothing is filtered: a permanently greyed button beside the
   search box on Health or Tags is furniture. Reads the live input value as well as lastQ, because
   lastQ only catches up after the 160ms debounce and the button has to appear as you type.
   Called from drawNav() (which every path that can set activeTags already runs), from drawChips()
   and from the field's own oninput, so no two of them can disagree about whether a filter is on. */
function syncClearTags(){
  const b=$('#cleartags-btn');if(!b)return;
  const ni=$('#navsearch-input');
  b.hidden=!(activeTags.size||lastQ||(ni&&ni.value));
}

/* The one place that writes loom-search-state, called wherever query/tags/order/since actually
   change (run(), and clearQuery() below for the path that changes them WITHOUT running a query).
   Persist and clear therefore can't drift apart into two different ideas of "cleared" - there is
   only one function that decides what the stored blob says, and it always reads the same module
   vars a fresh page load restores into. */
function saveSearchState(){
  try{localStorage.setItem('loom-search-state',JSON.stringify(
    {q:lastQ,tags:Array.from(activeTags),order:sortOrder,since:sinceWhen}));}catch(e){}
}

/* Leaving Search drops the query rather than parking it in a box that still displays it: the
   field is global, so text left behind after a tab switch reads as a live filter on a view that
   isn't filtered by it at all. Tag filters deliberately survive - the Clear button next to the
   field says they are on, so they are never silently in effect the way orphaned text was.
   Also the reason a refresh doesn't need special-casing here: leaving Search already saves the
   now-empty query (tags intact) through the same saveSearchState() run() uses, so a refresh after
   a deliberate tab switch reopens Search exactly as it was left, not as it was mid-search. */
function clearQuery(){
  const ni=$('#navsearch-input');
  if(ni)ni.value='';
  lastQ='';
  syncClearTags();
  saveSearchState();
}

/* "Show completed" sits in the topbar beside Clear rather than inside either view's own markup: a
   panel/view should say what it is, not carry the switches that change it, and this is now the
   ONE piece of state ("hide completed TODOs, or not") that both Dashboard's TODO panel and Search
   share - one control, not two independent ones that could disagree.
   It shows on Dashboard and Search and nowhere else: a switch with no visible effect, next to a
   count nothing on screen is refreshing, is worse than no switch. */
function syncDoneOpt(){
  const o=$('#showdone-opt');
  if(o)o.hidden=(view!=='todos'&&view!=='search');
}
/* The count belongs to whichever view is active - and "completed" means a different denominator
   in each (all open-work TODOs vs. completed items inside the current search results) - so each
   view pushes its own number over whenever it (re)builds. Reset to the bare label when there is
   nothing completed, rather than parking a stale figure there. */
function setDoneCount(n){
  const s=$('#showdone-label');
  if(s)s.textContent=n?'Show '+n+' completed':'Show completed';
}
(function(){
  const cb=$('#showdone-cb');
  cb.checked=!hideDoneTodos;
  cb.onchange=function(){
    hideDoneTodos=!cb.checked;
    try{localStorage.setItem('loom-hide-done',hideDoneTodos?'1':'0');}catch(e){}
    render();
  };
})();
function drawNav(){
  const N=$('#nav');N.innerHTML='';
  navTabEls=[];
  VIEWS.forEach(function(v){
    const b=el('button',v[0]===view?'on':'');
    const ic=el('span','nvi');ic.innerHTML=NAV_ICONS[v[0]]||'';b.append(ic);
    b.append(document.createTextNode(v[1]));
    if(v[0]==='tags'&&stats.tags!==undefined)b.append(el('span','pill',stats.tags));
    if(v[0]==='dashboard'&&stats.jots!==undefined)b.append(el('span','pill',stats.jots));
    /* See clearQuery(): a query only means anything on Search, so it doesn't outlive the trip
       to any other tab. Arriving AT Search obviously keeps whatever is typed.
       Only an actual nav click writes loom-view - the many OTHER places that flip `view` (a Top
       Tags pill, "Open in Search") are jumping to a specific search, not choosing a home tab, and
       persisting those would make a refresh land somewhere the user never deliberately parked. */
    b.onclick=function(){if(v[0]!=='search')clearQuery();view=v[0];
      try{localStorage.setItem('loom-view',view);}catch(e){}
      drawNav();render();};
    b.dataset.view=v[0];
    b.title=v[1];
    navTabEls.push(b);
    N.append(b);
  });
  /* The topbar input is no longer rebuilt here, so it has to be re-synced instead - but never
     while it has focus, or a periodic refreshStats() would yank the caret mid-word. */
  const ni=$('#navsearch-input');
  if(ni&&document.activeElement!==ni&&ni.value!==lastQ)ni.value=lastQ;
  syncClearTags();
}

$('#cleartags-btn').addEventListener('click',function(){
  activeTags=new Set();
  clearQuery();
  render();
});

/* Search is static markup in the topbar, wired exactly once - it is reachable from every view, and
   typing in it switches to Search and runs the query. It deliberately does NOT live inside
   drawNav() any more: drawNav() is called from refreshStats() on a timer, and rebuilding the input
   out from under a typing user destroyed the element (and their cursor position) mid-keystroke. */
(function(){
  const ni=$('#navsearch-input');
  let nt;
  ni.oninput=function(){
    /* Outside the debounce: Clear has to appear on the first keystroke, not 160ms after the last
       one, or the way out of a query shows up only once the query has already run. */
    syncClearTags();
    clearTimeout(nt);
    nt=setTimeout(function(){
      lastQ=ni.value;
      view='search';
      navTabEls.forEach(b=>b.classList.toggle('on',b.dataset.view==='search'));
      render();
    },160);
  };
})();

/* ---------- cards ---------- */
function highlight(text,terms){
  const safe=escHtml(text);
  if(!terms.length)return safe;
  const esc=terms.map(t=>t.replace(/[.*+?^${}()|[\]\\]/g,'\\$&'));
  return safe.replace(new RegExp('('+esc.join('|')+')','gi'),'<mark>$1</mark>');
}

/* ---------- details, rendered ----------
   A small markdown subset for the Read view of a jot's text: the constructs jots actually use
   (headers, lists, fences, tables, `code`, **bold**, [[wikilinks]], URLs), nothing more. Escape
   FIRST, then transform - jot text is written by agents, so nothing in it may become markup it
   didn't come from. Anything not recognised is shown as the literal text it is. */
function mdInline(s,pend){
  const keep=[];const stash=h=>'\u0000'+(keep.push(h)-1)+'\u0000';
  s=s.replace(/`([^`]+)`/g,(m,c)=>stash('<code>'+escHtml(c)+'</code>'));
  s=escHtml(s);
  s=s.replace(/\[\[([^\]|]+)(?:\|([^\]]+))?\]\]/g,(m,slug,label)=>{
    slug=slug.trim();
    return stash('<a class="wl'+(pend.has(slug)?' unres':'')+'" href="#" data-slug="'+slug+'"'+
      (pend.has(slug)?' title="Unresolved - no jot has this slug yet"':'')+'>'+
      (label||slug)+'</a>');
  });
  /* The phone's location line (persist/Importer.cpp: "location: lat,lon (±m)") opens a map. */
  s=s.replace(/^(location: )(-?\d{1,2}\.\d+),(-?\d{1,3}\.\d+)/,(m,lead,lat,lon)=>
    lead+stash('<a href="https://maps.apple.com/?ll='+lat+','+lon+'&amp;q=Jot" target="_blank" rel="noopener">'+lat+','+lon+'</a>'));
  s=s.replace(/\[([^\]]+)\]\((https?:\/\/[^\s)]+)\)/g,(m,t,u)=>
    stash('<a href="'+u+'" target="_blank" rel="noopener">'+t+'</a>'));
  s=s.replace(/(^|[\s(])(https?:\/\/[^\s<]*[^\s<.,;:!?)'])/g,(m,pre,u)=>
    pre+stash('<a href="'+u+'" target="_blank" rel="noopener">'+u+'</a>'));
  s=s.replace(/\*\*(?=\S)(.+?)\*\*/g,'<strong>$1</strong>');
  s=s.replace(/(^|[^\w*])\*(?=[^\s*])(.+?)\*(?![\w*])/g,'$1<em>$2</em>');
  return s.replace(/\u0000(\d+)\u0000/g,(m,i)=>keep[i]);
}
function mdRender(src,pending){
  const pend=pending instanceof Set?pending:new Set(pending||[]);
  const L=(src||'').replace(/\r\n?/g,'\n').split('\n');
  const inl=s=>mdInline(s,pend);
  const FENCE=/^\s*```/,HEAD=/^(#{1,6})\s+(.*?)\s*#*\s*$/,HR=/^\s*([-*_])(\s*\1){2,}\s*$/;
  const ITEM=/^(\s*)([-*+]|\d+[.)])\s+(.*)$/,QUOTE=/^\s*>\s?/,ROW=/^\s*\|.*\|\s*$/;
  const SEP=/^\s*\|?\s*:?-+:?\s*(\|\s*:?-+:?\s*)*\|?\s*$/;
  /* A pipe inside `code` is content, not a column break. */
  const cells=r=>{const c=[''];let code=false;
    for(const ch of r.trim().replace(/^\||\|$/g,'')){
      if(ch==='`')code=!code;
      if(ch==='|'&&!code)c.push('');else c[c.length-1]+=ch;}
    return c.map(x=>x.trim());};
  let out='',para=[],item=null,gap=false;const lists=[];
  const flushItem=()=>{if(item!==null){
    out+=inl(item).replace(/^\[([ xX])\]\s/,(m,x)=>'<span class="cb">'+(x===' '?'☐':'☑')+'</span> ');
    item=null;}};
  const closeLists=()=>{flushItem();
    while(lists.length)out+='</li></'+lists.pop().tag+'>';};
  const flushPara=()=>{if(para.length){out+='<p>'+inl(para.join(' '))+'</p>';para=[];}};
  const endBlocks=()=>{flushPara();closeLists();gap=false;};
  for(let i=0;i<L.length;i++){
    const ln=L[i];let m;
    if(FENCE.test(ln)){
      endBlocks();const code=[];
      while(++i<L.length&&!FENCE.test(L[i]))code.push(L[i]);
      out+='<pre><code>'+escHtml(code.join('\n'))+'</code></pre>';continue;
    }
    if(!ln.trim()){flushPara();if(lists.length)gap=true;continue;}
    if((m=ln.match(ITEM))){
      flushPara();flushItem();
      const ind=m[1].replace(/\t/g,'    ').length,tag=/\d/.test(m[2])?'ol':'ul';
      while(lists.length&&lists[lists.length-1].ind>ind)out+='</li></'+lists.pop().tag+'>';
      const top=lists[lists.length-1];
      if(top&&top.ind===ind&&top.tag===tag)out+='</li><li>';
      else{
        if(top&&top.ind===ind)out+='</li></'+lists.pop().tag+'>';
        out+='<'+tag+'><li>';lists.push({ind:ind,tag:tag});
      }
      item=m[3];gap=false;continue;
    }
    /* A wrapped line under a list item belongs to that item, unless a blank line ended the list. */
    if(item!==null&&!gap&&!HEAD.test(ln)&&!ROW.test(ln)&&!QUOTE.test(ln)&&!HR.test(ln)){
      item+=' '+ln.trim();continue;
    }
    if(lists.length)closeLists();
    gap=false;
    if((m=ln.match(HEAD))){flushPara();const n=m[1].length;
      out+='<h'+n+'>'+inl(m[2])+'</h'+n+'>';continue;}
    if(HR.test(ln)){flushPara();out+='<hr>';continue;}
    if(QUOTE.test(ln)){
      flushPara();const q=[];
      for(;i<L.length&&QUOTE.test(L[i]);i++)q.push(L[i].replace(QUOTE,''));
      i--;out+='<blockquote>'+mdRender(q.join('\n'),pend)+'</blockquote>';continue;
    }
    if(ROW.test(ln)&&i+1<L.length&&SEP.test(L[i+1])){
      flushPara();
      out+='<table><thead><tr>'+cells(ln).map(c=>'<th>'+inl(c)+'</th>').join('')+'</tr></thead><tbody>';
      for(i+=2;i<L.length&&ROW.test(L[i]);i++)
        out+='<tr>'+cells(L[i]).map(c=>'<td>'+inl(c)+'</td>').join('')+'</tr>';
      i--;out+='</tbody></table>';continue;
    }
    para.push(ln.trim());
  }
  endBlocks();
  return out;
}

/* Category = the first non-structural tag (":"-tags are structure, not vocabulary - same rule
   the server's drift/vocabulary logic uses). No dedicated field for it; deterministically hashed
   onto a small fixed set of colors already in the palette so the same tag always reads the same
   way, without inventing a new one-color-per-tag system. */
const CAT_VARS=['--accent','--warn','--good','--dim'];
/* Tags meaning "you may need to act on this", independent of topic - see the .tag.action rule. */
const ACTION_TAGS=new Set(['todo','warning','warn','error','bug']);
const tagClass=t=>'tag'+(t.indexOf(':')>=0?' res':'')+(ACTION_TAGS.has(t)?' action':'');

/* TODO/reminder metadata rides structural tags - due:<local-datetime>, priority:high|normal|low,
   done - rather than new wire fields. Colon tags are already excluded from the free vocabulary
   (see catColorOf/TagRegistry::IsReserved), so this is the same rule applied to one more concern
   instead of a second field system bolted onto one jot "type" that isn't really a separate type
   at all. Deliberately ONE date, not a due date plus a separate snooze state to track: "snooze"
   is just an action that reschedules `due` to later - nothing needs to remember that a jot was
   ever snoozed, because there's nothing left to remember once the due date itself has moved. */
/* Tags are lowercased server-side (vocabulary normalization), which turns the ISO "T" separator
   into "t" - fine for Date parsing (accepted either way) but not for a datetime-local input's
   value, which is picky about exact case. Normalize back to "T" the moment a due value comes off
   a tag, so round-tripping through the picker doesn't silently blank it out. */
const tagValue=(tags,prefix)=>{const t=(tags||[]).find(x=>x.indexOf(prefix)===0);
  return t?t.slice(prefix.length).replace('t','T'):null;};
const toLocalDT=v=>v?new Date(v.length>10?v:v+'T00:00'):null;
const dueOf=j=>toLocalDT(tagValue(j.tags,'due:'));
/* Null means UNSET, and unset is not the same as normal. It used to answer 'normal' for anything
   todo-ish without a priority: tag, which put the dashboard at odds with itself - the TODO panel
   labelled such a jot NORMAL while its own detail dialog, reading the raw tag, showed Clear.
   Both readings were defensible; having both on screen at once was not.
   Unset resolves to the normal COLUMN (see the ||'normal' at every call site) because the board
   has three columns and a jot has to be in one. That is a placement fallback, not a value, so
   nothing labels it - a jot claims a priority only when someone actually set one. */
function priorityOf(j){
  const p=tagValue(j.tags,'priority:');
  return(p==='high'||p==='normal'||p==='low')?p:null;
}
/* Whether a jot gets the TODO treatment at all (priority/due fields, the panel, notifications) -
   gated so opening an ordinary jot never shows task controls it has no use for. A completed jot
   still counts, so its dialog keeps showing priority/due plus the reopen button. A bare
   priority:/due: does NOT count: removing `todo` has to be enough to make a jot plain again, and
   every other consumer (REST, MCP, jotnotify) already keys on the tag alone. */
function isTodo(j){
  return isDone(j)||(j.tags||[]).some(t=>ACTION_TAGS.has(t));
}
/* Who a todo is FOR, which is not who WROTE it - `source:` already records the machine a jot came
   from, and the two answer different questions: a jot written by an agent on azzorin can still be
   something only Alex can do. Null means nobody has said yet, and that is deliberately its own
   state rather than folding into "an agent can take it": an untriaged todo is not a cleared one. */
function audienceOf(j){
  const t=j.tags||[];
  if(t.includes('for:human'))return'human';
  if(t.includes('for:agent'))return'agent';
  return null;
}

function dueLabel(d){
  const ms=d.getTime()-Date.now(),hr=3600000,day=86400000,abs=Math.abs(ms),overdue=ms<0;
  let mag;
  if(abs<hr)mag=Math.max(1,Math.round(abs/60000))+'m';
  else if(abs<day)mag=Math.round(abs/hr)+'h';
  else{const n=Math.round(abs/day);mag=n+(n===1?' day':' days');}
  return(overdue?'Overdue by ':'Due in ')+mag;
}
function toLocalInputValue(d){
  const pad=n=>String(n).padStart(2,'0');
  return d.getFullYear()+'-'+pad(d.getMonth()+1)+'-'+pad(d.getDate())+'T'+pad(d.getHours())+':'+pad(d.getMinutes());
}
/* An empty newP clears the tag rather than writing one, exactly as setDue does below - that is what
   lets undoing a drag put a jot back to UNSET instead of inventing the priority:normal it never
   had. */
async function setPriority(j,newP){
  const tags=(j.tags||[]).filter(t=>t.indexOf('priority:')!==0);
  if(newP)tags.push('priority:'+newP);
  const exp=j.updated||j.id;
  return api('/jots/'+j.id+'?expect_updated='+exp,
    {method:'PATCH',headers:{'Content-Type':'application/json'},body:JSON.stringify({tags})});
}
async function setDue(j,val){
  const tags=(j.tags||[]).filter(t=>t.indexOf('due:')!==0);
  if(val)tags.push('due:'+val);
  const exp=j.updated||j.id;
  return api('/jots/'+j.id+'?expect_updated='+exp,
    {method:'PATCH',headers:{'Content-Type':'application/json'},body:JSON.stringify({tags})});
}
/* Completed ADDS `status:done` alongside `todo` - it does not replace `todo`/priority/due. Keeping
   both is what makes the todo tag a history of work rather than a list that forgets: open work is
   `todo` minus `status:done`. It's also what makes "completed can go back to being a TODO" free -
   drop the one tag and nothing else about the jot has changed. */
const isDone=j=>(j.tags||[]).includes('status:done');
/* status:unprocessed marks a jot that arrived without a summary - typically ZHotkey, whose
   detail-only capture has nowhere to put one - and hasn't been triaged yet. It is a triage flag,
   not an audit tag like todo/status:done: there is no reason to keep a record that a jot was ONCE
   unprocessed, so processing it means removing the tag outright, not pairing it with a "done"
   counterpart. See the attention-dialog below and the durable `unprocessed-jot-workflow` memory
   in Loom itself for the full convention. */
const isUnprocessed=j=>(j.tags||[]).includes('status:unprocessed');
/* Same shape as setDue/setPriority/toggleDone: returns the updated jot so the caller can chain an
   undo off ITS expect_updated rather than the stale one the PATCH just moved past. */
async function setUnprocessed(j,val){
  // tbd (see Watcher.h) means "this needs a human decision" - dropping the triage flag by hand
  // has to drop that too, or a dismissed jot would keep reading as flagged. status:needs-input is
  // the retired name for the same thing, kept here only so old data dismisses cleanly too.
  const tags=(j.tags||[]).filter(t=>t!=='status:unprocessed'&&t!=='tbd'&&t!=='status:needs-input');
  if(val)tags.push('status:unprocessed');
  const exp=j.updated||j.id;
  return api('/jots/'+j.id+'?expect_updated='+exp,
    {method:'PATCH',headers:{'Content-Type':'application/json'},body:JSON.stringify({tags})});
}
async function toggleDone(j,markDone){
  const tags=(j.tags||[]).filter(t=>t!=='status:done');
  if(markDone)tags.push('status:done');
  // Signed, or the history would credit the tick to whoever edited the jot last.
  const exp=j.updated||j.id;
  return api('/jots/'+j.id+'?expect_updated='+exp,
    {method:'PATCH',headers:{'Content-Type':'application/json'},body:JSON.stringify({tags,editor:'user'})});
}
/* The check-in-a-box, defined once. Both Complete buttons draw from here so they can't drift
   apart the way two hand-written copies of an icon do. Empty box = not done yet, the same box with
   a tick = done - that swap, plus the word, is the ENTIRE difference between the two states now
   that the button itself no longer changes color. */
const CHECKBOX_EMPTY_SVG='<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.7" '+
  'stroke-linecap="round" stroke-linejoin="round"><rect x="2.3" y="2.3" width="11.4" '+
  'height="11.4" rx="2.6"/></svg>';
const CHECKBOX_SVG='<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.7" '+
  'stroke-linecap="round" stroke-linejoin="round"><rect x="2.3" y="2.3" width="11.4" '+
  'height="11.4" rx="2.6"/><path d="M5 8.2l2.1 2.1L11.2 6"/></svg>';
function completeBtn(bDone,fn){
  const b=el('button','completebtn'+(bDone?' on':''));
  b.type='button';b.draggable=false;
  b.innerHTML=bDone?CHECKBOX_SVG:CHECKBOX_EMPTY_SVG;
  b.append(document.createTextNode(bDone?'Completed':'Complete'));
  b.title=bDone?'Reopen this TODO':'Mark this TODO completed';
  b.onclick=function(e){e.stopPropagation();e.preventDefault();fn();};
  return b;
}
function hashCat(name){
  let h=0;for(let i=0;i<name.length;i++)h=(h*31+name.charCodeAt(i))>>>0;
  return{cssVar:CAT_VARS[h%CAT_VARS.length],name:name};
}
function catColorOf(tags){
  /* An action tag is never the topic. "todo" says what to DO with a jot, not what it's ABOUT, and
     letting it win here made every open task claim `todo` as its category - which put a bogus
     "todo" bar at the top of the distribution chart, painted unrelated tasks the same category
     color, and left the real topic off the TODO card entirely. Prefer the first genuine topic tag;
     only fall back to an action tag when a jot truly has nothing else. */
  const bare=(tags||[]).filter(x=>x.indexOf(':')<0);
  const t=bare.find(x=>!ACTION_TAGS.has(x)&&x!=='done')||bare[0];
  if(t)return hashCat(t);
  // No free-form tag - fall back to type:<x> rather than claiming "untagged" when
  // structural tags actually exist (a jot can be all-reserved-tags and still be tagged).
  const typeTag=(tags||[]).find(x=>x.indexOf('type:')===0);
  if(typeTag)return hashCat(typeTag.slice(5));
  return{cssVar:'--dim',name:(tags||[]).length?'untyped':'untagged'};
}

function jotCard(j,maxScore,terms){
  const isMem=!!j.name;
  const cat=catColorOf(j.tags);
  const done=isDone(j);
  const c=el('div','mcard'+(sel&&sel.id===j.id?' sel':'')+(done?' done':'')+
              (isFresh(j)?' fresh':''));
  c.style.setProperty('--cat','var('+cat.cssVar+')');

  /* Reserved tags (type:x, status:x) and the editor stay out of the card face entirely - they're
     already implied by the pill/detail and just added noise repeated on every card. A card is a
     thing to recognize and click, not the full record. */
  const head=el('div','cathead');
  head.append(el('span','catpill',cat.name));
  c.append(head);

  /* The slug is the fast-recognition handle for a named jot - short, stable, chosen on purpose - so
     it gets the big type. Everything else (summary, or text when there's no summary) is one quiet
     line underneath, not competing for the same attention. A jot with no name has no slug to lead
     with, so its own text/summary steps up into the big spot instead. */
  if(isMem){
    c.append(el('div','title',j.name));
    const sub=j.summary||j.text;
    if(sub){const s=el('div','headline');s.innerHTML=highlight(sub,terms);c.append(s);}
  }else if(j.summary){
    const s=el('div','title');s.innerHTML=highlight(j.summary,terms);c.append(s);
    if(j.text){const t=el('div','headline');t.innerHTML=highlight(j.text,terms);c.append(t);}
  }else{
    const t=el('div','title');t.innerHTML=highlight(j.text||'',terms);c.append(t);
  }

  const f=el('div','mfoot');
  /* Priority/due only surface when they say something a normal card doesn't already imply - a
     `normal` priority chip on every third card would just be more noise to filter past. */
  const prio=priorityOf(j),due=dueOf(j);
  /* A completed TODO says so once, as #completed, instead of a `done` chip beside a #todo pill. */
  if(done){
    f.append(el('span','tag tag-done','#completed'));
  }else if((prio&&prio!=='normal')||due){
    const tb=el('span','taskbits');
    if(prio&&prio!=='normal')tb.append(el('span','priochip pr-'+prio,prio));
    if(due){
      const overdue=due.getTime()<Date.now();
      tb.append(el('span','duechip'+(overdue?' over':''),dueLabel(due)));
    }
    f.append(tb);
  }
  /* Action tags sort first so a `todo`/`warning`/`error` tag is never lost to the 2-tag clip -
     it's the whole point of flagging it. */
  const folks=(j.tags||[]).filter(t=>t.indexOf(':')<0&&t!=='done'&&!(done&&t==='todo'));
  const shown=folks.slice().sort((a,b)=>(ACTION_TAGS.has(b)?1:0)-(ACTION_TAGS.has(a)?1:0));
  shown.slice(0,2).forEach(x=>f.append(el('span',tagClass(x),'#'+x)));
  const trail=el('span','mtrail');
  if(j.score!==undefined)trail.append(el('span','scbadge',j.score.toFixed(1)));
  const when=el('span','when',ago(j.id));when.title=stamp(j.id);trail.append(when);
  f.append(trail);
  c.append(f);

  c.onclick=function(){openJot(j);};
  return c;
}

const queryTerms=q=>(q||'').toLowerCase().split(/[^a-z0-9']+/i).filter(t=>t.length>1);

/* ---------- search ----------
   Filters (sort, time range, tags) all live above the results, and combine - this is the "search
   is a first-class citizen" pass: previously it was a text box plus a tag-chip row with no time
   filter. Sort/tag/time all map straight onto Query.h's existing order/tag/since params. */
async function viewSearch(target){
  const L=target;

  /* No search box of its own any more. The topbar's field is always on screen and already drives
     this view, so a second input sitting directly under it was two places to type the same query,
     with only one of them holding the value after a tab switch. This view reads that field. */
  const q=$('#navsearch-input');

  const bar=el('div','filterbar');

  const sortG=el('div','fgroup');sortG.append(el('span','flabel','Sort'));
  const order=el('select');order.style.width='auto';
  [['','Best match'],['newest','Newest first'],['oldest','Oldest first']]
    .forEach(function(o){const x=el('option',null,o[1]);x.value=o[0];order.append(x);});
  order.value=sortOrder;
  sortG.append(order);bar.append(sortG);

  const whenG=el('div','fgroup');whenG.append(el('span','flabel','When'));
  const when=el('select');when.style.width='auto';
  [['','All time'],['1d','Today'],['7d','This week'],['30d','This month']]
    .forEach(function(o){const x=el('option',null,o[1]);x.value=o[0];when.append(x);});
  when.value=sinceWhen;
  whenG.append(when);bar.append(whenG);

  const vt=el('div','viewtoggle');
  const cardsBtn=el('button');cardsBtn.type='button';cardsBtn.title='Card view';
  cardsBtn.innerHTML='<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.4">'+
    '<rect x="1.5" y="1.5" width="6" height="6" rx="1"/><rect x="8.5" y="1.5" width="6" height="6" rx="1"/>'+
    '<rect x="1.5" y="8.5" width="6" height="6" rx="1"/><rect x="8.5" y="8.5" width="6" height="6" rx="1"/></svg>';
  const listBtn=el('button');listBtn.type='button';listBtn.title='List view';
  listBtn.innerHTML='<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.4">'+
    '<path d="M1.5 3h13M1.5 8h13M1.5 13h13"/></svg>';
  const setMode=function(m){cardMode=m;try{localStorage.setItem('loom-cardmode',m);}catch(e){}
    cardsBtn.classList.toggle('on',m==='cards');listBtn.classList.toggle('on',m==='list');
    grid.classList.toggle('list',m==='list');};
  cardsBtn.onclick=()=>setMode('cards');listBtn.onclick=()=>setMode('list');
  cardsBtn.classList.toggle('on',cardMode==='cards');listBtn.classList.toggle('on',cardMode==='list');
  vt.append(cardsBtn,listBtn);bar.append(vt);

  /* No "New jot" button here either - the rail carries both create actions on every view now, so
     a third copy in this one filter bar is just another thing to keep in sync. */
  L.append(bar);

  /* The chip row is rebuilt from state on every toggle rather than painted once. Two reasons, both
     of which stranded a filter with no way off: a chip that flipped the filter but kept its old
     on/off look gave no feedback at all, and - worse - the row used to be *only* the top slice of
     the /tags vocabulary, which never returns reserved tags. Every other path that sets activeTags
     (a Top Tags pill, the TODO card, a tag-drift row) could therefore select a tag with no chip
     anywhere on screen, and the only escape was a reload. Actives are now rendered from activeTags
     itself, so whatever is filtering is always visible and always clickable. */
  const chips=el('div','chips');L.append(chips);
  /* A chip's number used to be its GLOBAL count from /tags - "how many zhotkey jots exist", full
     stop. That answers the wrong question once another filter is already active: with `loom` on,
     what you actually want to know before clicking `zhotkey` is how many jots carry BOTH, i.e. what
     you'd get next - and a chip whose intersection with the current filter is empty is exactly as
     informative as one that isn't, so it still shows 0 rather than vanishing.
     facetJots holds the last fetch's raw results (the current query+activeTags, pre anything this
     view itself filters further) and activeCount/facetTruncated are computed alongside it in run() -
     see there for why this is a tally over data already in hand rather than a query per chip. */
  let facetJots=[],facetTruncated=false,activeCount=0;
  const facetCount=tag=>facetJots.reduce((n,j)=>n+((j.tags||[]).includes(tag)?1:0),0);
  function chipFor(tag,on){
    const c=el('span','chip'+(on?' on':''));
    c.append(document.createTextNode(tag));
    /* An ACTIVE chip's count needs no tallying - the results on screen already satisfy it, so its
       count IS the current total match, exact even when the page is capped (r.matched, not the
       page length). An inactive chip's count is a tally over that capped page, so it can only ever
       be a lower bound once the fetch is truncated - flagged with a trailing "+" instead of firing
       a second, larger fetch just to get an exact number for a chip nobody has clicked yet. */
    const n=on?activeCount:facetCount(tag);
    if(!on&&n===0)c.classList.add('zero');
    c.append(el('b',null,n+(!on&&facetTruncated?'+':'')));
    if(on)c.append(el('i','x','×'));
    c.title=on?'Remove filter: '+tag:
      (n===0?'No results here also carry '+tag:'Filter by '+tag);
    c.onclick=function(){on?activeTags.delete(tag):activeTags.add(tag);drawChips();run();};
    return c;
  }
  /* Chips keep the vocabulary's own order and are marked on/off in place. They used to be drawn
     actives-first, which meant clicking a chip teleported it to the front of the row and slid every
     tag after it one slot left - under a cursor that had not moved, so the next click landed on
     something nobody aimed at. Order is now independent of what is selected.
     CHIP_CAP bounds the row, but an active tag is never what it drops: a filter with no chip on
     screen is a filter with no way off. The cap is charged per rendered chip either way, so
     toggling one cannot change WHICH tags are visible. */
  const CHIP_CAP=18;
  function drawChips(){
    chips.innerHTML='';
    const shown=new Set();
    let room=CHIP_CAP;
    allTags.forEach(function(t){
      const on=activeTags.has(t.tag);
      if(!on&&room<=0)return;
      room--;shown.add(t.tag);
      chips.append(chipFor(t.tag,on));
    });
    /* Actives that /tags never returns (reserved tags, or one set by a Top Tags pill) have no row
       entry to mark, so they trail the vocabulary rather than being invisible. */
    activeTags.forEach(function(t){if(!shown.has(t))chips.append(chipFor(t,true));});
    chips.style.display=chips.childElementCount?'':'none';
    syncClearTags();
  }
  drawChips();

  const meta=el('div','rmeta');L.append(meta);
  const grid=el('div','cardgrid'+(cardMode==='list'?' list':''));L.append(grid);

  async function run(){
    lastQ=q.value;
    /* Every road into an actual query - typing, a chip toggle, an order/when change, even the
       first run() on arrival - funnels through here, so this is the one spot that has to persist
       rather than every caller remembering to. Saved regardless of whether the fetch below
       succeeds: a query that failed to load is still the query the user asked for. */
    saveSearchState();
    const p=new URLSearchParams();
    if(q.value){p.set('q',q.value);p.set('prefix','1');}
    activeTags.forEach(t=>p.append('tag',t));
    if(order.value)p.set('order',order.value);
    if(when.value)p.set('since',when.value);
    p.set('limit','60');
    try{
      const r=await api('/jots?'+p);
      facetJots=r.jots;facetTruncated=!!r.truncated;activeCount=r.matched;
      /* Completed rides the same tag+status:done test the TODO panel uses (isDone(j) - isTodo()
         already folds status:done into its own OR, so a done jot is a todo by definition and this
         is that same check, not a second one) and the same shared pref/switch, so "Show completed"
         means one thing everywhere instead of a Dashboard meaning and a separate Search meaning. */
      setDoneCount(r.jots.filter(isDone).length);
      const jots=hideDoneTodos?r.jots.filter(j=>!isDone(j)):r.jots;

      meta.innerHTML='';
      meta.append(el('em',null,jots.length+(jots.length===1?' match':' matches')));
      if(r.truncated)meta.append(el('span',null,'showing '+r.returned));
      if(activeTags.size)meta.append(el('span',null,'tag-filtered'));

      grid.innerHTML='';
      if(!jots.length){
        const e=el('div','empty');
        e.append(el('b',null,'Nothing matched'));
        e.append(el('div',null,q.value?'Try fewer words — summaries are weighted highest.'
                                      :'Clear the filters, or write something.'));
        grid.append(e);
      }else{
        let max=0;jots.forEach(j=>{if((j.score||0)>max)max=j.score||0;});
        const terms=queryTerms(q.value);
        /* jotCard already marks isDone() jots with the .done dimmed/struck look every completed
           card gets elsewhere (see the overview and the TODO panel) - reused as-is, not a second
           "this is finished" style invented just for this view. */
        jots.forEach(j=>grid.append(jotCard(j,max,terms)));
      }
      drawChips(); // now that facetJots/activeCount reflect THIS fetch, correct the numbers painted above
    }catch(e){grid.innerHTML='';grid.append(el('div','note bad',e.message));}
  }

  /* q's own oninput is owned by the topbar wiring (it re-renders this whole view on every
     debounced keystroke), so this view must not overwrite it - it only listens to the controls
     it actually owns. */
  order.onchange=function(){sortOrder=order.value;run();};
  when.onchange=function(){sinceWhen=when.value;run();};
  await run();
  /* Arriving at Search with nothing else claiming the caret should put it in the search field -
     but never yank it away from something the user is already typing in (including the field
     itself, mid-keystroke, which is what re-rendered this view in the first place). */
  if(!sel&&(document.activeElement===document.body||document.activeElement===null))q.focus();
}

/* ---------- dashboard: at-a-glance home view ---------- */
/* The brief a fresh agent starts from. Built live so the origin in it is the real one - a prompt
   with a stale port is worse than none.
   DELIBERATELY NO CORPUS SIZE. It was in here as "holding N jots (M named)", and a count is the
   one number that tells a fresh agent nothing it can act on while going stale the moment anyone
   writes: the skim in step 1 shows what is actually there.
   DELIBERATELY NO NAMES. This brief is pasted into agents on machines all over the place and the
   repo it ships in is public; it addresses whoever is running the thing, not a particular person. */
function agentPrompt(){
  /* The SERVER's idea of where it is, not the browser's. This page is nearly always opened on the
     machine running loom, where location.origin is localhost - and a brief that says localhost
     sends every agent it is pasted into to its own loopback, which either fails or, worse, finds
     some other service. /stats carries the real one; fall back only if it has not answered yet. */
  const srv=(stats&&stats.server)||{};
  const o=srv.origin||location.origin;
  return [
"INIT ONLY - DO THIS, THEN STOP:",
"0. If Loom's MCP tools (loom_search, loom_get, ...) are NOT available, register the server at USER",
"   scope (it is this machine's memory for every repo), then ask the user for a NEW session - MCP",
"   servers load only at session start:",
"     Claude Code:  claude mcp add --scope user --transport http loom "+o+"/mcp",
"     Codex CLI:    codex mcp add loom --url "+o+"/mcp",
"     Other:        a remote/Streamable HTTP MCP server at "+o+"/mcp - or use REST below.",
...(srv.origin?[
"   Use that address verbatim; localhost only if loom runs on your machine.",
]:[
"   NOTE: that address is only where this browser pointed; the server could not be asked. If it",
"   says localhost, get the real one before pasting this anywhere.",
]),
...(srv.auth?[
"   TOKEN REQUIRED on every call, MCP or REST:  Authorization: Bearer <token>",
"   It is not in this brief or the store - ask the user. Claude Code: append",
"   --header \"Authorization: Bearer <token>\" to the command above.",
]:[]),
"1. Skim: loom_search(order=newest, limit=20) (brief by default), else",
"   GET "+o+"/jots?order=newest&limit=20&brief=1 (REST is not brief by default).",
"   loom_get a hit only when its summary isn't enough.",
"2. Work out this machine's source tag (SOURCE TAG below) - one shell command.",
"3. Ensure a memory-ingest todo exists. Check by exact slug - not the skim, not a tag search:",
"     loom_get(name='memory-ingest-<machine>')  /  GET "+o+"/jots/by-name/memory-ingest-<machine>",
"   Any hit, done or not, means handled. Else write it once and MOVE ON - do NOT start the work:",
"     name:    memory-ingest-<machine>",
"     summary: 'Ingest local agent memory on <machine> into Loom, then archive it'",
"     tags:    todo, source:<machine>, asserted:<today>",
"     text:    the four LOCAL MEMORY -> LOOM steps below, in full, so the jot stands alone.",
"4. Report back briefly, then wait for a real request. Nothing below is a task.",
"",
"Loom ("+o+") is the memory several agents and the user share. While reachable it outranks any",
"local markdown memory.",
"",
"Answer style: concise outline - a top-level bullet per point, detail nested; skip rationale unless",
"it matters. Park anything to address later as a `todo` jot instead of doing it now.",
"",
"--- reference, not needed for init ---",
"",
"SOURCE TAG, on every jot you write: source:<machine> from `hostname -s` / %COMPUTERNAME%,",
"  lowercased. If that is useless (localhost, a container id), use the LAN address,",
"  e.g. source:10.0.0.12. Stable beats clever. Set editor too: editor = WHAT wrote it",
"  (claude, codex, user), source: = WHERE it ran - without it nobody can tell whether a todo or a",
"  path applies to their machine.",
"",
"LOCAL MEMORY -> LOOM (the step-3 todo; only when asked):",
"  1. Find durable facts kept outside Loom: CLAUDE.md, MEMORY.md, TODO.md, .claude/memory/, notes.",
"  2. Ingest what isn't here yet - search first and UPDATE a matching jot rather than adding one.",
"     Tag it with the source: of the machine it came from.",
"  3. ARCHIVE, never delete, the originals into a dated sibling memory-backup-<YYYYMMDD>/ - an",
"     ingest can prove lossy.",
"  4. Add a line to this machine's global CLAUDE.md: at startup, check Loom's MCP tools are",
"     available; if not, register (step 0) and ask for a fresh session.",
"",
"WRITE BACK as findings land, not at session end:",
"- What a later session or another machine needs and can't re-derive from code or git: decisions",
"  and why, constraints, dead ends, how the user wants things done.",
"- Update an existing jot rather than adding a near-duplicate.",
"- Don't stop mid-task to curate: a todo jot is cheap inline, a store rewrite is not.",
"- Never put a secret in a jot - the store replicates to every machine.",
"",
"REST, no registration:",
"  GET  "+o+"/jots?q=<terms>              search, best first",
"  GET  "+o+"/jots?order=newest&limit=20  recent changes",
"  GET  "+o+"/jots/by-name/<slug>         one named jot",
"  POST "+o+"/jots                        {name,summary,text,tags,links,editor}",
"  &brief=1 on any /jots search           id/name/summary/tags only",
"",
"JOTS:",
"- A `name` (slug) makes a jot linkable as [[slug]] and lets a later write upsert it.",
"- `summary` is the one-line fact, weighted 3x in ranking; `text` is optional detail.",
"- Colon tags are structural (type:project, asserted:2026-08-31, status:superseded); bare tags",
"  are topical.",
"- A write's `warnings` flag a near-duplicate tag: the write succeeded, fix the tag and rewrite.",
"- `links` take slugs; an unknown slug stays pending until something takes that name.",
"- Stamp asserted:<YYYY-MM-DD>; write dates absolute.",
"",
"TODOs: tag open work `todo`; OPEN = `todo` minus `status:done`. When finished, ADD `status:done`",
"  and KEEP `todo` - the pair records that it happened. priority:high|normal|low and",
"  due:<datetime> are optional; leave priority off rather than guess.",
"",
"SHARED WRITES: search before writing; check loom_tags (GET "+o+"/tags) before inventing a tag;",
"  pass expect_updated from your last read on every edit - a conflict means re-read, merge, retry.",
"  A never-edited jot has no `updated`; pass its id as expect_updated."
  ].join("\n");
}

/* THE ASYNC CLIPBOARD IS NOT AVAILABLE HERE and this is the normal case, not the exotic one.
   navigator.clipboard exists only in a SECURE CONTEXT - https, or localhost. Loom's own dashboard
   is served over plain http on a LAN address, so on the machine anyone actually uses it from,
   `navigator.clipboard` is undefined. Reaching for .writeText on it throws a TypeError
   SYNCHRONOUSLY, which no .catch() on the returned promise will ever see, because there is no
   returned promise. Hence the existence check rather than a try/catch around the call.

   The execCommand path is the one that runs in practice, and it has its own trap: a modal <dialog>
   makes the rest of the document inert, so a textarea parked on <body> cannot be focused, cannot be
   selected, and copies nothing while reporting success. It has to be mounted INSIDE the dialog
   that is on screen. Both of these were live bugs - measured, not guessed. */
function copyText(t,btn,onBlocked){
  const done=function(){const was=btn.textContent;btn.textContent='Copied';
    setTimeout(function(){btn.textContent=was;},1400);};
  const fallback=function(){
    const host=Array.prototype.slice.call(document.querySelectorAll('dialog[open]')).pop()
               ||document.body;
    const ta=el('textarea');ta.value=t;
    ta.style.cssText='position:fixed;left:-9999px;top:0;opacity:0';
    host.append(ta);
    ta.focus();ta.select();ta.setSelectionRange(0,t.length);
    let ok=false;
    try{ok=document.execCommand('copy');}catch(e){ok=false;}
    ta.remove();
    /* Says what to do instead rather than just reporting failure - the text is on screen and
       selectable, so a blocked copy is an inconvenience, not a dead end. */
    if(ok){done();return;}
    toast('Copy blocked by the browser - select the text and copy it by hand','err');
    /* The advice above is only actionable if the text is ON SCREEN. A caller that copies without
       showing it anything passes onBlocked to put it somewhere selectable. */
    if(onBlocked)onBlocked();
  };
  if(navigator.clipboard&&navigator.clipboard.writeText){
    navigator.clipboard.writeText(t).then(done,fallback);
    return;
  }
  fallback();
}

/* Deliberately doesn't name the batch itself - the agent re-queries status:unprocessed on its own,
   so it always acts on whatever is actually pending at the time it runs rather than a snapshot
   that may have grown or shrunk since the card was clicked. */
function attentionPrompt(list){
  const srv=(stats&&stats.server)||{};
  const o=srv.origin||location.origin;
  return [
"Process the unprocessed jots in Loom ("+o+"). Be efficient about it - batch the reads and",
"tag lookups instead of re-deriving vocabulary per jot, and don't narrate each one at length.",
"",
"1. loom_search(tags:[\"status:unprocessed\"]) to get the list - don't rely on any list given to",
"   you elsewhere, query it fresh.",
"2. For EACH one: loom_get(id) to read the full text, then work out what it needs -",
"   - A `summary` and, if useful, a fuller `description`.",
"   - Any [bracketed text] in the body names a tag - turn it into one, reusing an existing tag",
"     (check loom_tags first) if a matching one already exists, otherwise creating it.",
"   - `journal` if the jot is clearly a journal-style entry (a dated personal note, log of the",
"     day, how-I-felt/what-happened kind of writing) rather than a fact or task.",
"   - Other topical tags from the EXISTING vocabulary - don't invent one that already exists",
"     under a different spelling - including `todo` if it reads as actionable work rather than",
"     a note.",
"   - If it's a todo, whether it needs a priority: and a due: deadline.",
"   - If it duplicates or extends a memory already in Loom, update THAT jot instead of leaving",
"     two records of the same fact.",
"3. loom_update(id, ...) with whatever changed, tags: <the same tags, MINUS status:unprocessed>.",
"   Dropping the tag is what marks it processed - this is a triage flag, not an audit trail, so",
"   don't pair it with a status:done the way `todo` gets one; just remove it.",
"",
"If a jot is unclear - ambiguous bracketed text, unsure whether it's a journal entry, unsure how",
"to categorize it - ask rather than guessing."
  ].join("\n");
}
const fmtBytes=n=>n<1024?n+' B':n<1048576?(n/1024).toFixed(1)+' KB':(n/1048576).toFixed(1)+' MB';

/* list and files are both snapshots, not the live store - see attentionPrompt. Rows read from
   them directly rather than re-fetching on every redraw, so Dismiss and Ingest (which DO write)
   have to update this closure's own copies too, or a second click in the same dialog session
   would re-send something already cleared. */
function openAttention(list,files){
  list=(list||[]).slice();
  files=(files||[]).slice();

  // Shared by the per-file button below AND the auto-run at the bottom of this function - Ingest
  // was already a one-click, no-preview action (nothing shows the file's content before you commit
  // it), so there is nothing an auto-run risks that a manual click didn't already risk. Doing it
  // for every pending file the moment the dialog opens just removes a click that was never a real
  // decision point. See needs-attention-auto-ingest jot for the full discussion.
  const doIngest=async function(f,btn){
    if(btn)btn.disabled=true;
    try{
      const stats=await api('/watch/ingest',{method:'POST',
        headers:{'Content-Type':'application/json'},body:JSON.stringify({path:f.path})});
      files=files.filter(x=>x.path!==f.path);
      toast(f.path+': '+stats.imported+' imported'+
        (stats.malformed?', '+stats.malformed+' malformed':'')+
        (stats.skipped?', '+stats.skipped+' already there':''),'ok');
      // Whatever ingest just created needs the same triage the rest of this dialog offers -
      // re-query rather than guess at ids, same reasoning as attentionPrompt below. Full detail,
      // not brief - this list is what Dismiss decides from, so it needs the actual text, not just
      // a has_text flag.
      const fresh=await api('/jots?tags=status:unprocessed&limit=200');
      list=fresh.jots;
      redraw();
    }catch(err){if(btn)btn.disabled=false;toast(err.message,'err');}
  };

  const redraw=function(){
    $('#attention-count').textContent=list.length+' jot'+(list.length===1?'':'s');

    const fbody=$('#attention-files');fbody.innerHTML='';
    files.slice().sort((a,b)=>a.path.localeCompare(b.path)).forEach(function(f){
      const r=el('div','ov-arow');
      r.append(el('i','ov-adot'));
      const mid=el('div','ov-amid');
      mid.append(el('div','ov-atitle',f.path));
      mid.append(el('div','ov-asub',fmtBytes(f.size)+' · changed '+ago(f.mtimeUS)));
      r.append(mid);
      const ingest=el('button','attn-ingest','Ingest');
      ingest.type='button';
      ingest.title='Import this file\'s new content now';
      ingest.onclick=function(e){e.stopPropagation();doIngest(f,ingest);};
      r.append(ingest);
      fbody.append(r);
    });

    const body=$('#attention-list');body.innerHTML='';
    if(!list.length){
      body.append(el('div','ov-colempty','Nothing left to process.'));
    }else{
      list.slice().sort((a,b)=>a.id-b.id).forEach(function(j){
        const r=el('div','ov-arow');
        r.append(el('i','ov-adot'));
        const mid=el('div','ov-amid');
        // Same name-or-summary-or-text-snippet fallback used elsewhere (see the activity/todo
        // rows) - a jot straight off the ingest path has neither name nor summary, so without the
        // text snippet there was nothing here to base a Dismiss decision on but a timestamp.
        mid.append(el('div','ov-atitle',j.name||(j.summary||j.text||'').slice(0,90)||'(empty)'));
        mid.append(el('div','ov-asub',(j.editor||'user')+' · '+stamp(j.id)));
        r.append(mid);
        r.append(el('span','ov-awhen',ago(j.id)));
        const dismiss=el('button','attn-dismiss','Dismiss');
        dismiss.type='button';
        dismiss.title='Drop status:unprocessed without opening it';
        dismiss.onclick=async function(e){
          e.stopPropagation();
          try{
            const updated=await setUnprocessed(j,false);
            list=list.filter(x=>x.id!==j.id);
            redraw();
            toast('Dismissed','ok',async function(){
              try{const restored=await setUnprocessed(updated,true);
                  list.push(restored);redraw();}
              catch(err){toast(err.message,'err');}
            });
          }catch(e){toast(e.message,'err');}
        };
        r.append(dismiss);
        r.onclick=async function(){
          $('#attention-dialog').close();
          try{sel=await api('/jots/'+j.id);render();}
          catch(e){toast(e.message,'err');}
        };
        body.append(r);
      });
    }
    $('#attention-prompt-text').textContent=list.length?attentionPrompt(list):
      'Nothing left to copy a prompt for.';
    $('#attention-copy').disabled=!list.length;
  };
  redraw();
  $('#attention-copy').onclick=function(){copyText(attentionPrompt(list),$('#attention-copy'));};
  $('#attention-dialog').showModal();

  // `list` came in brief (it's a slice of the dashboard's one bulk brief=1 fetch) - refetch it in
  // full now that the dialog is actually open, so rows have real text/summary to show instead of
  // the has_text-only placeholder. Small and scoped: this is only the status:unprocessed subset,
  // not the 200-row dashboard fetch.
  api('/jots?tags=status:unprocessed&limit=200').then(function(fresh){list=fresh.jots;redraw();})
    .catch(function(err){toast(err.message,'err');});

  // Auto-run Ingest for every pending file rather than waiting for a click - see doIngest above.
  files.slice().forEach(function(f){doIngest(f);});
}

const OV_ICONS={
  dot:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6">'+
      '<circle cx="8" cy="8" r="3.2"/></svg>',
  layers:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round">'+
      '<path d="M8 2 2 5.3 8 8.6l6-3.3L8 2Z"/><path d="M2 8.7 8 12l6-3.3M2 11.7 8 15l6-3.3"/></svg>',
  hash:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round">'+
      '<path d="M6.2 2 4.7 14M11.3 2 9.8 14M3 6h11M2 10h11"/></svg>',
  flag:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linejoin="round">'+
      '<path d="M3 14V2"/><path d="M3 3h9l-2.3 3L12 9H3"/></svg>',
  /* A bolt for the offline resolver - the one card on this row whose work happens on another
     machine, for free, in about two seconds. */
  zap:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round">'+
      '<path d="M9 1.5 3.5 9h4l-.5 5.5L12.5 7h-4l.5-5.5Z"/></svg>'
};

/* The TODOs & Reminders panel. Built by its own view (the initial tab) from a wider fetch, so
   `full` lifts the per-column cap the panel used to need when it shared the Dashboard. */
function buildTodoPanel(L,recent,full){
  const allTodos=recent.jots.filter(isTodo);
  const doneCount=allTodos.filter(isDone).length;
  const openCount=allTodos.length-doneCount;
  /* Audience filters BEFORE the done filter and before the counts, so "3 open" under "For me"
     means three things Alex can act on - not three of the whole board that happen to be his.
     Unassigned todos show under "All" only: they are work nobody has routed yet, and quietly
     serving them to whichever tab is open would be the filter answering a question it was not
     asked. The chips carry counts precisely so an untriaged pile cannot hide - All exceeding
     the other two combined IS the visible signal that something needs routing. */
  const audTodos=todoAudience==='all'?allTodos:allTodos.filter(j=>audienceOf(j)===todoAudience);
  const doneCountAud=audTodos.filter(isDone).length;
  const openHuman=allTodos.filter(j=>!isDone(j)&&audienceOf(j)==='human').length;
  const openAgent=allTodos.filter(j=>!isDone(j)&&audienceOf(j)==='agent').length;
  const todos=hideDoneTodos?audTodos.filter(j=>!isDone(j)):audTodos;
  const todoP=el('div','ov-panel ov-todo');L.append(todoP);
  const th=el('div','phead');
  const badge=el('div','ov-todobadge');badge.innerHTML=OV_ICONS.flag;th.append(badge);
  const th1=el('div','pheadmain');
  th1.append(el('div','eyebrow','TODOS & REMINDERS'));
  /* Always the OPEN count, never the row count - with completed ones showing, a heading that
     counted what is on screen would announce finished work as outstanding. Scoped to the chosen
     audience, so the number and the cards under it always describe the same set. */
  const openShown=audTodos.length-doneCountAud;
  th1.append(el('h3',null,openShown?openShown+' open':'Nothing outstanding'));
  /* In the panel head rather than the topbar, unlike "Show completed": that switch is global to
     every view that lists jots, this one filters exactly one panel and belongs beside it. */
  const audRow=el('div','audfilter');
  [['all','All',openCount],['human','For me',openHuman],['agent','For agents',openAgent]]
    .forEach(function(o){
      const b=el('button','audchip'+(todoAudience===o[0]?' on':''),o[1]);
      b.type='button';
      b.append(el('b',null,String(o[2])));
      b.onclick=function(){
        todoAudience=o[0];
        try{localStorage.setItem('loom-todo-audience',o[0]);}catch(e){}
        render();
      };
      audRow.append(b);
    });
  th1.append(audRow);
  th.append(th1);
  /* The switch itself lives in the topbar (see #showdone-opt); this hands it the only number it
     cannot work out for itself. Every complete/reopen ends in render(), and render() rebuilds
     this panel, so the label stays live without the topbar having to watch anything. */
  setDoneCount(doneCount);
  th.append(el('a',null,'Open in Search'));
  th.lastChild.onclick=function(){view='search';activeTags=new Set(['todo']);drawNav();render();};
  todoP.append(th);
  if(!todos.length){
    /* Three different emptinesses, and saying "Clear." for the middle one would be a lie - the
       work exists, this tab just isn't where it lives. */
    todoP.append(el('div','empty',
      todoAudience!=='all'&&openCount?
        'Nothing here for '+(todoAudience==='human'?'you':'agents')+'. '+
          openCount+' open under All.':
      doneCount&&hideDoneTodos?
        'Nothing open. '+doneCount+' completed - "Show completed" up by the search box.':
        'Nothing tagged todo, warning, or error, and nothing due. Clear.'));
  }else{
    /* Split by priority rather than one flat list - high-priority work should never be scrolled
       past to find it. Due date breaks ties within a column, soonest (or most overdue) first;
       undated items sink to the bottom since there's nothing urgent to say about them yet. */
    const cols=el('div','ov-todocols');todoP.append(cols);
    const byPrio={high:[],normal:[],low:[]};
    todos.forEach(j=>byPrio[priorityOf(j)||'normal'].push(j));
    ['high','normal','low'].forEach(function(p){
      const list=byPrio[p].slice().sort(function(a,b){
        const da=dueOf(a),db=dueOf(b);
        if(da&&db)return da-db;
        if(da)return-1;
        if(db)return 1;
        return b.id-a.id;
      });
      const col=el('div','ov-todocol pr-'+p);cols.append(col);
      const ch=el('div','ov-todocolhead');
      ch.append(el('span','ptitle',p));
      /* No count on an empty column. It rendered a lone right-aligned "0" under the panel
         header - and on the rightmost column that landed directly beneath the header's own
         link, where it read as a stray digit belonging to nothing. The body below already
         says "Nothing here." in words. */
      if(list.length)ch.append(el('span','pcount',String(list.length)));
      col.append(ch);
      const body=el('div','ov-todobody');col.append(body);
      /* Drag a card from one column to another to reprioritize it - a click-through to the full
         editor just to flip one select box is friction the panel doesn't need. Reordering within
         a column stays sort-driven (by due date) rather than draggable, on purpose. */
      col.addEventListener('dragover',function(e){e.preventDefault();col.classList.add('dragover');});
      col.addEventListener('dragleave',function(){col.classList.remove('dragover');});
      col.addEventListener('drop',async function(e){
        e.preventDefault();col.classList.remove('dragover');
        const id=e.dataTransfer.getData('text/plain');
        const j=todos.find(x=>String(x.id)===id);
        if(!j||(priorityOf(j)||'normal')===p)return;
        /* Null when it had none - undo restores that, rather than leaving behind the
           priority:normal the drag would otherwise have invented on the way back. */
        const prevP=priorityOf(j);
        try{
          const updated=await setPriority(j,p);
          toast('Moved to '+p,'ok',async function(){
            try{await setPriority(updated,prevP);
                toast(prevP?'Moved back to '+prevP:'Priority cleared again');render();}
            catch(err){toast(err.message,'err');}
          });
          render();
        }catch(e){toast(e.message,'err');}
      });
      if(!list.length){body.append(el('div','ov-colempty','Nothing here.'));return;}
      const cap=full?list.length:6;
      list.slice(0,cap).forEach(function(j){
        const due=dueOf(j);
        const cat=catColorOf(j.tags);
        /* Only reachable while the header switch is showing completed work - but once it is,
           the row has to say so and its button has to reopen rather than re-complete. */
        const jdone=isDone(j);
        // The triage agent flags a jot it couldn't safely finish this way (see
        // packaging/systemd/loom-triage-prompt.txt) - it needs to be unmissable on the row
        // itself, not buried in a separate card nobody notices among other todos.
        const needsInput=(j.tags||[]).includes('tbd')||(j.tags||[]).includes('status:needs-input');
        const overdue=!!due&&due.getTime()<Date.now()&&!jdone;
        const r=el('div','ov-trow'+(jdone?' done':'')+(needsInput?' needs-input':'')+
          (overdue?' over':''));
        r.style.setProperty('--cat','var('+cat.cssVar+')');
        r.draggable=true;
        r.addEventListener('dragstart',function(e){
          e.dataTransfer.setData('text/plain',String(j.id));
          e.dataTransfer.effectAllowed='move';
          r.classList.add('dragging');
        });
        r.addEventListener('dragend',function(){r.classList.remove('dragging');});

        /* 1. chips: what it is, as icons - todo, priority, due, audience - then its topic.
           warning/error stay worded: they're rarer, and an icon for each would be one more
           glyph to learn for something seen once a month. */
        const chips=el('div','ov-tchips');
        const act=(j.tags||[]).find(t=>ACTION_TAGS.has(t));
        const ic=function(k,cls,title){
          const s=el('span','ov-ticon '+cls);s.innerHTML=TODO_ICONS[k];s.title=title;
          chips.append(s);
        };
        if(!act||act==='todo')ic('todo','todo','TODO');
        else chips.append(el('span','ov-tchip todo',act));
        /* The jot's OWN priority, not the column's - an unset jot sits in the normal column
           without claiming to be normal. Normal is the default and gets no glyph. */
        const jp=priorityOf(j);
        if(jp==='high')ic('up','pr-high','High priority');
        else if(jp==='low')ic('down','pr-low','Low priority');
        if(due)ic('clock',overdue?'due over':'due',(overdue?'Overdue · ':'Due · ')+stamp(due.getTime()*1000));
        const aud=audienceOf(j);
        if(aud==='human')ic('person','aud','For me');
        else if(aud==='agent')ic('agent','aud','For agents');
        if(cat.name&&cat.name!==act)chips.append(el('span','ov-tchip scope',cat.name));
        chips.append(el('span','ov-tid',j.editor||'user'));
        r.append(chips);

        /* 2. what it is - the summary, the line written for a human to read. Slug only as a
           last resort, when there's neither a summary nor any text to quote. */
        r.append(el('div','ov-atitle',j.summary||j.snippet||j.name||'(untitled)'));

        /* 3. when - absolute stamp, with the relative magnitude trailing it */
        if(due){
          const dl=el('div','ov-tdue'+(overdue?' over':''));
          dl.innerHTML='<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" '+
            'stroke-width="1.6" stroke-linecap="round"><circle cx="8" cy="8" r="6.2"/>'+
            '<path d="M8 4.6V8l2.4 1.6"/></svg>';
          dl.append(document.createTextNode((overdue?'Overdue · ':'Due · ')+stamp(due.getTime()*1000)));
          dl.append(el('span','rel','('+dueLabel(due).replace(/^(Overdue by|Due in) /,'')+')'));
          r.append(dl);
        }

        /* 4. which jot this is - the slug, quiet, at the foot. Only when the summary above
           isn't already the slug standing in for a missing one. */
        if(j.name&&(j.summary||j.snippet))r.append(el('div','ov-tslug',j.name));

        r.onclick=async function(){
          try{sel=await api('/jots/'+j.id);render();}
          catch(e){toast(e.message,'err');}
        };
        body.append(r);
      });
      /* The whole card is the target, not a phrase inside it: it already looked like a card you
         could press everywhere, and only was in one place. The trailing "open Search" went with
         it - a card that behaves like a button doesn't need to narrate where it goes.
         tabIndex/Enter/Space mirror the stat cards, the other clickable cards on this view. */
      if(list.length>cap){
        const more=el('div','note morecard','+'+(list.length-cap)+' more');
        const go=function(){view='search';activeTags=new Set(['todo']);drawNav();render();};
        more.onclick=go;more.tabIndex=0;
        more.title='Open these in Search';
        more.onkeydown=function(e){if(e.key==='Enter'||e.key===' '){e.preventDefault();go();}};
        col.append(more);
      }
    });
  }

}

/* ---------- todos ----------
   Its own tab, and the one a fresh page opens on: open work is what gets checked most. A wider
   fetch than the Dashboard's newest-200, since this view shows whole columns rather than a top 6. */
async function viewTodos(target){
  try{buildTodoPanel(target,await api('/jots?order=newest&limit=2000&brief=1'),true);}
  catch(e){target.append(el('div','note bad',e.message));}
  clearInterval(window.__rt);
  window.__rt=setInterval(function(){if(view==='todos'&&!sel)render();},15000);
}

/* ---------- dashboard: overview ----------
   One bulk brief=1 fetch (see loom-todo-summary-only-listing) drives both the distribution bars
   and the activity list - a topic-level skim has no business pulling every jot body over the
   wire twice. */
async function viewDashboard(target){
  const L=target;
  try{
    /* The calendar's page - CAL_MONTHS months ending calMonthOffset months back - and the activity
       card's 30 days decide how far back the activity fetch has to reach. */
    const nowD=new Date();
    const calEnd=new Date(nowD.getFullYear(),nowD.getMonth()-calMonthOffset+1,1);
    const calStart=new Date(calEnd.getFullYear(),calEnd.getMonth()-CAL_MONTHS,1);
    const d30=new Date(nowD.getFullYear(),nowD.getMonth(),nowD.getDate()-29);
    const [tags,sim,recent,health,watch,act]=await Promise.all([
      api('/tags'), api('/tags/similar'),
      api('/jots?order=newest&limit=200&brief=1'), api('/stats'), api('/watch'),
      /* The calendar's and the activity card's source, and the ONE fetch here allowed to fail
         without taking the page with it: /history/activity answers 403 when Loom is running without
         persistence, and a dashboard that went blank because one optional panel has no data would be
         a poor trade. Caught to null; the calendar doesn't render and the card says why.

         Totals in the response are all-time regardless of the range; the range only bounds which
         hours come back, and the server keeps the tallies in memory, so this costs no disk. */
      api('/history/activity?from='+Math.min(calStart.getTime(),d30.getTime())*1000+
          '&to='+Math.max(calEnd.getTime(),Date.now())*1000).catch(()=>null)
    ]);
    const topTags=tags.tags.slice().sort((a,b)=>b.count-a.count);
    const p=health.persistence||{};

    /* Same brief=1/newest-200 fetch as activity and distribution: cheap enough that a second
       request buys nothing. Caps at 200 like everything else fed by `recent` - a backlog past
       that is already a "go look at Search" problem, not a dashboard-card one. */
    const unprocessed=recent.jots.filter(isUnprocessed);
    /* Watched source files (see persist/WatchList.h) whose size AND mtime have both moved since
       they were last ingested - the other half of Needs Attention, alongside the unprocessed jots
       above. No polling here either: /watch stats each configured path fresh on every call. */
    const pendingFiles=(watch.files||[]).filter(f=>f.pending);
    /* ---- activity ----
       Directly under the TODO panel, and above the stat cards, because "what changed" is the other
       half of "what is open" - the two questions asked on arrival. One column, not two: a
       chronology read left-to-right-then-down isn't a chronology, and pairing rows side by side
       made the 4th most recent jot sit above the 2nd.
       Sorted by `updated` rather than trusting the fetch's order=newest, which orders by id, i.e.
       by CREATION - an old jot edited a minute ago belongs at the top of an activity list. */
    /* The vocabulary the server stamps, mapped to the two things the row needs: a word and a tier.
       Kept as a lookup rather than derived from the string so that a kind coined by a newer server
       than this page renders as its own raw word instead of silently reading as "unknown" - the
       page is served by the binary that stamps these, but a cached tab outlives a deploy. */
    const CHG={
      added:      {w:'ADDED',       c:'ch-added'},
      updated:    {w:'UPDATED',     c:''},
      done:       {w:'DONE',        c:'ch-done'},
      reopened:   {w:'REOPENED',    c:'ch-reopened'},
      scheduled:  {w:'SCHEDULED',   c:'ch-time'},
      snoozed:    {w:'SNOOZED',     c:'ch-time'},
      rescheduled:{w:'RESCHED',     c:'ch-time'},
      unscheduled:{w:'UNSCHEDULED', c:'ch-time'},
      retagged:   {w:'RETAGGED',    c:''},
      restored:   {w:'RESTORED',    c:''}
    };
    const CHG_WHY={
      added:      'created',
      updated:    'edited, with no tag change worth its own word',
      done:       'gained status:done',
      reopened:   'lost status:done',
      scheduled:  'gained a due date it did not have',
      snoozed:    'its due date moved later',
      rescheduled:'its due date moved earlier',
      unscheduled:'lost its due date',
      retagged:   'caught in a tag merge - nobody edited this jot itself',
      restored:   'put back to an earlier version from the history log'
    };
    const chgChip=function(j){
      const k=j.last_change||'';
      const known=CHG[k];
      const c=el('span','chgchip '+(known?known.c:(k?'':'ch-unknown')),
                 known?known.w:(k?k.toUpperCase():'—'));
      c.title=known?('Last change: '+CHG_WHY[k])
             :(k?('Last change: '+k+' (this dashboard predates that kind)')
                :'Written before Loom recorded what a change was');
      return c;
    };

    const actP=el('div','ov-panel');L.append(actP);
    const ah=el('div','phead');const ah1=el('div');
    ah1.append(el('div','eyebrow','ACTIVITY'));ah1.append(el('h3',null,'Recently changed'));
    ah.append(ah1);actP.append(ah);
    if(!recent.jots.length){
      actP.append(el('div','empty','No jots yet. Write one from Search.'));
    }else{
      const list=el('div','ov-activity');actP.append(list);
      const byTouch=recent.jots.slice()
        .sort((a,b)=>(b.updated||b.id)-(a.updated||a.id));
      byTouch.slice(0,8).forEach(function(j){
        const cat=catColorOf(j.tags);
        const r=el('div','ov-arow'+(isFresh(j)?' fresh':''));
        r.style.setProperty('--cat','var('+cat.cssVar+')');
        r.append(el('i','ov-adot'));
        r.append(chgChip(j));
        const mid=el('div','ov-amid');
        mid.append(el('div','ov-atitle',j.name||j.summary||j.snippet||'(untitled)'));
        mid.append(el('div','ov-asub',cat.name+' · '+(j.editor||'user')));
        r.append(mid);
        r.append(el('span','ov-awhen',ago(j.updated||j.id)));
        r.onclick=async function(){
          try{sel=await api('/jots/'+j.id);render();}
          catch(e){toast(e.message,'err');}
        };
        list.append(r);
      });
    }

    /* ---- change calendar ----
       Built from /history/activity: counts the server tallied over the WHOLE log, in hours, bucketed
       here into the viewer's own days. The log is kept forever, so the grid pages back through it
       with Earlier / Later rather than being capped at whatever the newest N entries happened to
       reach. Rendered only when the fetch answered - see above. */
    const midnight=d=>new Date(d.getFullYear(),d.getMonth(),d.getDate());
    const today=midnight(new Date());
    /* KIND ORDER IS THE SERVER'S: added, updated, deleted, todo_added, todo_done, triaged - a
       person's six, then an agent's six (http/HttpServer.cpp, /history/activity). */
    const byDay={};
    if(act)(act.hours||[]).forEach(function(r){
      const k=dayKey(r[0]*3600e6);
      const b=byDay[k]||(byDay[k]={h:[0,0,0,0,0,0],a:[0,0,0,0,0,0]});
      for(let i=0;i<6;i++){b.h[i]+=r[1+i];b.a[i]+=r[7+i];}
    });
    const kindOf=(b,i)=>b?b.h[i]+b.a[i]:0;
    const changesOf=(b,who)=>b?b[who][0]+b[who][1]+b[who][2]:0;
    const fmtN=n=>Number(n||0).toLocaleString();

    if(act){
      const logFrom=act.first_at?midnight(D(act.first_at)):today;
      const logFromMo=new Date(logFrom.getFullYear(),logFrom.getMonth(),1);

      const calP=el('div','ov-panel ov-cal');L.append(calP);
      const ch=el('div','phead');const ch1=el('div');
      ch1.append(el('div','eyebrow','CALENDAR'));
      ch1.append(el('h3',null,'Changes by day'));
      ch.append(ch1);
      const nav=el('div','ov-calnav');
      const lastShown=new Date(calEnd.getFullYear(),calEnd.getMonth()-1,1);
      const moName=d=>d.toLocaleDateString(undefined,{month:'short',year:'numeric'});
      nav.append(el('span','ov-calrange',moName(calStart)+' – '+moName(lastShown)));
      const navBtn=function(label,disabled,step){
        const b=el('button','btn tiny',label);b.type='button';b.disabled=disabled;
        /* The open day belongs to the page it was opened on; carrying it to a page where it is
           not drawn would leave a detail list under a grid that doesn't show its day. */
        b.onclick=function(){calMonthOffset=Math.max(0,calMonthOffset+step);calDay=null;render();};
        nav.append(b);
      };
      navBtn('‹ Earlier',calStart<=logFromMo,CAL_MONTHS);
      navBtn('Later ›',calMonthOffset===0,-CAL_MONTHS);
      if(calMonthOffset>CAL_MONTHS)navBtn('Now',false,-calMonthOffset);
      ch.append(nav);calP.append(ch);

      /* Scaled over the days this page SHOWS: a monster day on another page would otherwise go on
         compressing every visible day into the bottom step of a ramp it isn't even in. */
      let maxDay=0;
      for(let dt=new Date(calStart);dt<calEnd;dt=new Date(dt.getFullYear(),dt.getMonth(),dt.getDate()+1)){
        const b=byDay[dt.toDateString()];
        if(b)maxDay=Math.max(maxDay,changesOf(b,'h')+changesOf(b,'a'));
      }

      /* Four steps, scaled against the busiest day currently in view rather than an absolute
         count: a quiet week and a frantic one should each use the full ramp, because the question
         is always "heavy for this store", never "heavy in some universal unit". */
      const lvlOf=n=>n?Math.min(4,1+Math.floor(4*(n-1)/Math.max(maxDay,1))):0;
      const LVL=[0,18,34,52,72];

      const dayCell=function(dt){
        const c=el('div','ov-calday');
        c.append(el('span','dnum',String(dt.getDate())));
        if(dt>today){
          c.className='ov-calday future';
          c.title=dt.toLocaleDateString(undefined,{weekday:'long',month:'long',day:'numeric'});
          return c;
        }
        if(dt<logFrom){
          c.className='ov-calday nolog';
          c.title=dayLabel(dt.getTime()*1000)+
                  ' — before the change log began. Loom has no record either way for this day.';
          return c;
        }
        const b=byDay[dt.toDateString()];
        const add=kindOf(b,0),upd=kindOf(b,1),del=kindOf(b,2),tot=add+upd+del;
        if(dt.getTime()===today.getTime())c.className+=' today';
        if(!tot){
          c.title=dayLabel(dt.getTime()*1000)+' — nothing changed';
          return c;
        }
        c.className+=' has';
        if(calDay===dt.toDateString())c.className+=' on';
        c.style.setProperty('--lvl',String(LVL[lvlOf(tot)]));
        c.append(el('span','cnum',String(tot)));
        const mix=el('div','ov-calmix');
        [['add',add],['upd',upd],['del',del]].forEach(function(pair){
          if(!pair[1])return;
          const seg=el('i',pair[0]);seg.style.flex=pair[1];mix.append(seg);
        });
        c.append(mix);
        const bits=[];
        if(add)bits.push(add+' added');
        if(upd)bits.push(upd+' updated');
        if(del)bits.push(del+' deleted');
        c.title=dayLabel(dt.getTime()*1000)+' — '+bits.join(', ')+
          ' ('+changesOf(b,'h')+' by you, '+changesOf(b,'a')+' by agents)';
        /* Toggling, so a second click on the open day closes it rather than silently doing
           nothing. render() rather than a local DOM patch: every other click on this dashboard
           redraws, and calDay lives at module scope precisely so it survives that. */
        c.onclick=function(){
          if(calDay===dt.toDateString()){calDay=null;}
          else{calDay=dt.toDateString();calDayAt=dt.getTime();}
          render();
        };
        return c;
      };

      const months=el('div','ov-calmonths');calP.append(months);
      const DOW=['S','M','T','W','T','F','S'];
      for(let mo=new Date(calStart);mo<calEnd;mo=new Date(mo.getFullYear(),mo.getMonth()+1,1)){
        const blk=el('div','ov-calmonth');
        blk.append(el('div','ov-calmname',mo.toLocaleDateString(undefined,
          {month:'long',year:mo.getFullYear()===today.getFullYear()?undefined:'numeric'})));
        const dows=el('div','ov-caldows');
        DOW.forEach(d=>dows.append(el('div','ov-caldow',d)));
        blk.append(dows);
        const weeks=el('div','ov-calweeks');
        const firstDow=mo.getDay();
        const nDays=new Date(mo.getFullYear(),mo.getMonth()+1,0).getDate();
        for(let i=0;i<firstDow;i++)weeks.append(el('div','ov-calday pad'));
        for(let dd=1;dd<=nDays;dd++)
          weeks.append(dayCell(new Date(mo.getFullYear(),mo.getMonth(),dd)));
        blk.append(weeks);months.append(blk);
      }

      const leg=el('div','ov-callegend');
      [['add','Added'],['upd','Updated'],['del','Deleted']].forEach(function(pair){
        const sp=el('span');const sw=el('i');sw.style.background='var(--'+
          ({add:'good',upd:'info',del:'bad'}[pair[0]])+')';
        sp.append(sw);sp.append(document.createTextNode(pair[1]));leg.append(sp);
      });
      /* Says what the grid is evidence OF. Without it the dashed cells read as a styling quirk
         instead of as the start of the record. */
      const T=act.totals||{};
      const allChanges=['added','updated','deleted'].reduce((s,k)=>s+((T[k]||[0,0])[0]+(T[k]||[0,0])[1]),0);
      leg.append(el('div','ov-calcover',fmtN(allChanges)+' changes recorded since '+
        logFrom.toLocaleDateString(undefined,{year:'numeric',month:'short',day:'numeric'})));
      calP.append(leg);

      /* The expanded day, fetched on demand from whichever history files hold it - so a day from
         years back opens the same way yesterday does. The rows are the log entries themselves, so
         this is the one place on the dashboard that shows several changes to the SAME jot as
         several lines. */
      if(calDay){
        const det=el('div','ov-caldetail');calP.append(det);
        const dayUS=calDayAt*1000;
        const ready=calDayData&&calDayData.key===calDay;
        const rows=ready?calDayData.rows:[];
        const dh2=el('div','ov-caldetailhead');
        dh2.append(el('h4',null,dayLabel(dayUS)));
        dh2.append(el('div','n',ready?rows.length+' change'+(rows.length===1?'':'s'):'Loading…'));
        const close=el('button','btn tiny','Close');close.type='button';
        close.onclick=function(){calDay=null;render();};
        dh2.append(close);det.append(dh2);
        if(!ready&&calDayLoading!==calDay){
          const key=calDay,from=dayUS;
          const to=new Date(D(dayUS).getFullYear(),D(dayUS).getMonth(),D(dayUS).getDate()+1).getTime()*1000-1;
          calDayLoading=key;
          api('/history?from='+from+'&to='+to)
            .then(function(r){calDayData={key:key,rows:r.entries||[]};})
            .catch(function(err){calDayData={key:key,rows:[]};toast(err.message,'err');})
            .finally(function(){calDayLoading=null;if(calDay===key)render();});
        }
        const list=el('div','ov-activity');det.append(list);
        rows.forEach(function(e){
          /* ADDED when the row's jot was born that day: its id is its creation microsecond, and a
             row folding a creation with the edits right after it still carries that id. */
          const kind=e.op==='del'?'del':(e.id>=dayUS&&e.id<=e.at?'add':'upd');
          const row=el('div','ov-arow');
          row.append(el('span','ov-calk '+kind,
            kind==='add'?'ADDED':kind==='del'?'DELETED':'UPDATED'));
          const mid=el('div','ov-amid');
          mid.append(el('div','ov-atitle',e.name||e.summary||'(untitled)'));
          /* edits>1 means this row stands for a run that was folded into one entry; saying so is
             what stops the day's total reading as an undercount to anyone who was there. */
          mid.append(el('div','ov-asub',(e.editor||'user')+
            (e.origin?' · '+e.origin:'')+
            (e.edits>1?' · '+e.edits+' edits folded':'')));
          row.append(mid);
          row.append(el('span','ov-awhen',
            D(e.at).toLocaleTimeString(undefined,{hour:'2-digit',minute:'2-digit'})));
          if(kind==='del'){
            row.style.cursor='default';
            row.title='This jot was deleted. Its last version is still in the history log.';
          }else{
            row.onclick=async function(){
              try{sel=await api('/jots/'+e.id);render();}
              catch(err){toast(err.message,'err');}
            };
          }
          list.append(row);
        });
      }
    }

    /* ---- activity ----
       ONE CARD FOR WHAT USED TO BE SIX. The headline figures are all-time and come from the whole
       history log, split into what you did and what agents did - the rule is the editor name: the
       default "user" is you, anything else is an agent (persist/History.h, ActivityCounts). The
       store-shape counts and the triage health that had cards of their own survive as the chip row
       along the bottom, where a warning still turns the chip amber and Needs Attention still opens
       its dialog. */
    const actCard=el('div','ov-panel ov-act');L.append(actCard);
    const acH=el('div','phead');const acH1=el('div');
    acH1.append(el('div','eyebrow','ACTIVITY'));
    acH1.append(el('h3',null,'Everything Loom has seen'));
    acH.append(acH1);
    const whoLeg=el('div','ov-actlegend');
    [['you','You'],['agent','Agents']].forEach(function(p){
      const sp=el('span');sp.append(el('i',p[0]));sp.append(document.createTextNode(p[1]));whoLeg.append(sp);
    });
    acH.append(whoLeg);actCard.append(acH);

    if(!act){
      actCard.append(el('div','empty','No history log - Loom is running without persistence, so there is nothing to count.'));
    }else{
      const T=act.totals||{};
      const d30US=d30.getTime()*1000;
      const last30={h:[0,0,0,0,0,0],a:[0,0,0,0,0,0]};
      (act.hours||[]).forEach(function(r){
        if(r[0]*3600e6<d30US)return;
        for(let i=0;i<6;i++){last30.h[i]+=r[1+i];last30.a[i]+=r[7+i];}
      });

      const tiles=el('div','ov-acttiles');actCard.append(tiles);
      [['added',0,'Jots created'],['todo_added',3,'Todos created'],
       ['todo_done',4,'Todos completed'],['triaged',5,'Jots triaged']].forEach(function(t){
        const pair=T[t[0]]||[0,0],you=pair[0],agent=pair[1],tot=you+agent;
        const tile=el('div','ov-acttile');
        tile.append(el('div','ov-actlbl',t[2]));
        tile.append(el('div','ov-actnum',fmtN(tot)));
        const split=el('div','ov-actsplit');
        if(you){const s=el('i','you');s.style.flex=you;split.append(s);}
        if(agent){const s=el('i','agent');s.style.flex=agent;split.append(s);}
        tile.append(split);
        tile.append(el('div','ov-actcap',fmtN(you)+' you · '+fmtN(agent)+' agents'));
        const n30=last30.h[t[1]]+last30.a[t[1]];
        tile.append(el('div','ov-act30',n30?'+'+fmtN(n30)+' in the last 30 days':'none in the last 30 days'));
        tiles.append(tile);
      });

      /* THE 30-DAY CHART stacks WHO, not what kind. The calendar right above already carries the
         added/updated/deleted mix in its own three colours; a second encoding of the same thing in
         this card would put five hues in one panel and make "blue" mean two things. Here the
         question is the card's question - how much of the work was yours - and the kinds are in
         the hover. */
      const chart=el('div','ov-actchart');actCard.append(chart);
      const days30=[];
      for(let i=0;i<30;i++){
        const dt=new Date(d30.getFullYear(),d30.getMonth(),d30.getDate()+i);
        const b=byDay[dt.toDateString()];
        days30.push({dt:dt,b:b,you:changesOf(b,'h'),agent:changesOf(b,'a')});
      }
      const max30=Math.max(1,...days30.map(d=>d.you+d.agent));
      const sum30=days30.reduce((s,d)=>s+d.you+d.agent,0);
      const chd=el('div','ov-actchead');
      chd.append(el('span',null,'Changes, last 30 days'));
      chd.append(el('span','n',fmtN(sum30)+' total'));
      chart.append(chd);

      const plot=el('div','ov-actplot');chart.append(plot);
      const maxLine=el('div','ov-actmax');maxLine.append(el('span',null,String(max30)));plot.append(maxLine);
      const tip=el('div','ov-acttip');tip.hidden=true;plot.append(tip);
      days30.forEach(function(d,i){
        const col=el('div','ov-actcol'+(d.dt.getTime()===today.getTime()?' today':''));
        if(d.you){const s=el('i','you');s.style.height=(100*d.you/max30)+'%';col.append(s);}
        if(d.agent){const s=el('i','agent');s.style.height=(100*d.agent/max30)+'%';col.append(s);}
        const show=function(){
          tip.textContent='';
          tip.append(el('div','ov-tiphead',dayLabel(d.dt.getTime()*1000)));
          if(!d.b||!(d.you+d.agent)){tip.append(el('div',null,'Nothing changed'));}
          else[['you','You','h',d.you],['agent','Agents','a',d.agent]].forEach(function(w){
            if(!w[3])return;
            const line=el('div','ov-tipline');line.append(el('i',w[0]));
            const k=d.b[w[2]],bits=[];
            if(k[0])bits.push(k[0]+' added');
            if(k[1])bits.push(k[1]+' updated');
            if(k[2])bits.push(k[2]+' deleted');
            line.append(document.createTextNode(w[1]+' '+w[3]+' — '+bits.join(', ')));
            tip.append(line);
          });
          tip.hidden=false;
          /* Anchored to the column, and pinned to the plot's edge near either end so it never
             hangs off the card. */
          const x=col.offsetLeft+col.offsetWidth/2;
          tip.style.left=x+'px';
          tip.style.transform=i<5?'translate(-12px,-100%)':i>24?'translate(calc(-100% + 12px),-100%)':'translate(-50%,-100%)';
        };
        col.onmouseenter=show;
        col.onmouseleave=function(){tip.hidden=true;};
        col.setAttribute('aria-label',dayLabel(d.dt.getTime()*1000)+': '+d.you+' by you, '+d.agent+' by agents');
        plot.append(col);
      });
      const xs=el('div','ov-actx');
      xs.append(el('span',null,d30.toLocaleDateString(undefined,{month:'short',day:'numeric'})));
      xs.append(el('span',null,'Today'));
      chart.append(xs);
    }

    const foot=el('div','ov-actfoot');actCard.append(foot);
    const chip=function(text,warn,onclick){
      const c=el('span','ov-actchip'+(warn?' warn':'')+(onclick?' click':''),text);
      if(onclick){c.onclick=onclick;c.tabIndex=0;c.setAttribute('role','button');
        c.onkeydown=function(e){if(e.key==='Enter'||e.key===' '){e.preventDefault();onclick();}};}
      foot.append(c);
    };
    chip(fmtN(health.jots)+' active jots · '+fmtN(topTags.length)+' topics · '+fmtN(health.tags)+' tags');
    /* Unprocessed jots and watched files with new content - what actually needs a human. */
    const needsAttention=unprocessed.length+pendingFiles.length;
    if(needsAttention)
      chip([pendingFiles.length&&pendingFiles.length+' file'+(pendingFiles.length===1?'':'s')+' to ingest',
            unprocessed.length&&unprocessed.length+' to process'].filter(Boolean).join(', '),
           true,function(){openAttention(unprocessed,pendingFiles);});
    /* Cloud and offline triage stay two chips, never one sum: the first is billable and persisted
       (persist/RunLedger.h), the second free and counted since start (persist/TriageClient.h). A
       failure or a spend guardrail turns its chip amber, so neither can hide in a quiet total. */
    if(health.triage){
      const tr=health.triage;
      chip('Cloud triage $'+(tr.cost_usd_24h||0).toFixed(2)+' · '+(tr.runs_24h||0)+' run'+
        (tr.runs_24h===1?'':'s')+' in 24h'+
        (tr.breaker_open?' · PAUSED (failing)':tr.budget_exceeded?' · budget reached':''),
        tr.breaker_open||tr.budget_exceeded);
    }
    if(health.resolver){
      const rs=health.resolver,calls=rs.calls||0,bits=[];
      if(rs.applied)bits.push(rs.applied+' applied');
      if(rs.declined)bits.push(rs.declined+' declined');
      if(rs.avg_ms)bits.push(rs.avg_ms+'ms avg');
      chip('Offline triage '+calls+' call'+(calls===1?'':'s')+(bits.length?' · '+bits.join(' · '):'')+
        (rs.breaker_open?' · PAUSED ('+(rs.consecutive_failures||0)+' failures)':
         rs.failed?' · '+rs.failed+' failed':''),
        rs.breaker_open||rs.failed>0);
    }

    /* ---- distribution + signals ---- */
    const row1=el('div','ov-row');L.append(row1);

    const catCounts={};
    recent.jots.forEach(function(j){const c=catColorOf(j.tags);catCounts[c.name]=(catCounts[c.name]||0)+1;});
    const catList=Object.keys(catCounts).map(k=>[k,catCounts[k]]).sort((a,b)=>b[1]-a[1]);

    const distP=el('div','ov-panel');row1.append(distP);
    const dh=el('div','phead');const dh1=el('div');
    dh1.append(el('div','eyebrow','DISTRIBUTION'));dh1.append(el('h3',null,'Jots by topic'));
    dh.append(dh1);distP.append(dh);
    if(!catList.length){distP.append(el('div','empty','Nothing yet.'));}
    else{
      const maxC=catList[0][1];
      catList.slice(0,10).forEach(function(pair){
        const cat=hashCat(pair[0]);
        const b=el('div','ov-bar');b.style.setProperty('--cat','var('+cat.cssVar+')');
        const l=el('span','lbl',pair[0]);l.title=pair[0];b.append(l);
        const track=el('div','track');const fill=el('i','fill');
        fill.style.width=(100*pair[1]/maxC)+'%';track.append(fill);b.append(track);
        b.append(el('span','n',pair[1]));
        distP.append(b);
      });
    }

    const sigP=el('div','ov-panel');row1.append(sigP);
    const sh=el('div','phead');const sh1=el('div');
    sh1.append(el('div','eyebrow','SIGNALS'));sh1.append(el('h3',null,'Top Tags'));
    sh.append(sh1);sigP.append(sh);
    if(!topTags.length){sigP.append(el('div','empty','No tags yet.'));}
    else{
      const wrap=el('div','ov-tags');
      topTags.slice(0,8).forEach(function(t){
        const pill=el('div','ov-tagpill');
        pill.append(document.createTextNode('#'+t.tag));
        pill.append(el('b',null,t.count));
        pill.onclick=function(){view='search';activeTags=new Set([t.tag]);drawNav();render();};
        wrap.append(pill);
      });
      sigP.append(wrap);
    }

    /* ---- store health ---- */
    const healthP=el('div','ov-panel ov-health');L.append(healthP);
    const hh=el('div','phead');const hh1=el('div');
    hh1.append(el('div','eyebrow','STORE HEALTH'));
    hh1.append(el('h3',null,p.enabled?'Persisted to disk':'RAM only'));
    hh.append(hh1);healthP.append(hh);
    healthP.append(el('div','lead',p.enabled?
      'WAL plus periodic snapshots - every write here survives a restart.':
      'Everything is lost on restart. Start Loom without --no-persist.'));
    const vr=function(k,v){const r=el('div','vrow');r.append(el('span',null,k));
      r.append(el('span','n',v));healthP.append(r);};
    vr('Jots',health.jots);
    vr('Tag vocabulary',health.tags);
    if(p.enabled){vr('WAL bytes',(p.wal_bytes/1024).toFixed(1)+' KB');vr('Snapshots',p.snapshots);}
    /* Since-process-start activity, not lifetime totals - see codec/JotJson.cpp's StatsToJson.
       Needs attention is the one exception: it is a live count (unprocessed jots + pending watched
       files right now), not something that accumulates since start. */
    vr('New jots this run',health.jots_added);
    vr('New tags this run',health.tags_added);
    vr('Todos added this run',health.todos_added);
    vr('Needs attention',(health.needs_attention||{}).total||0);
    /* "Cloud agent" rather than "Haiku": the model behind --on-new-jots is a config choice, and
       labelling the row after one particular model made it read as a permanent fact about Loom.
       Shown only when a run has actually happened, since most installs no longer use this path at
       all and a permanent "0" invites the question of what is broken. */
    if(health.triage&&(health.triage.calls_this_run||0))
      vr('Cloud agent calls this run',health.triage.calls_this_run);
    if(health.resolver){
      const rs=health.resolver;
      vr('Offline triage calls this run',rs.calls||0);
      if(rs.failed)vr('Offline triage failures',rs.failed);
    }
    /* Only present with --jot-host configured (main.cpp) - see viewHealth for the fuller
       status note. A plain vrow here rather than another card: it is one more fact about the
       store's health, not something with its own click-through. */
    if(health.jot)vr('Jot',health.jot.reachable?'Reachable':'Unreachable');
  }catch(e){L.append(el('div','note bad',e.message));}

  clearInterval(window.__rt);
  window.__rt=setInterval(function(){if(view==='dashboard'&&!sel)render();},15000);
}

/* ---------- tags ---------- */
async function viewTags(target){
  const L=target;
  try{
    const both=await Promise.all([api('/tags?reserved=1'),api('/tags/similar')]);
    const tags=both[0],sim=both[1];

    L.append(el('div','sect','Drift — tags that look like variants of each other'));
    if(!sim.clusters.length){
      L.append(el('div','note good','No drift detected. The vocabulary is coherent.'));
    }else{
      sim.clusters.forEach(function(members){
        const c=el('div','cluster');
        c.append(el('div','lead',
          'These '+members.length+' tags are probably the same idea written differently.'));
        const r=el('div','row');
        members.forEach(m=>r.append(el('span','tag',m)));
        c.append(r);
        const act=el('div','row');act.style.marginTop='10px';
        const keep=el('select');keep.style.width='auto';
        members.forEach(function(m){const o=el('option',null,'keep “'+m+'”');
                                    o.value=m;keep.append(o);});
        const b=el('button','btn tiny primary','Merge');
        b.onclick=async function(){
          const to=keep.value,from=members.filter(m=>m!==to);
          if(!confirm('Merge '+from.join(', ')+' into “'+to+'”?\n\n'+
                      'This rewrites every jot carrying them. It cannot be undone.'))return;
          try{
            const res=await api('/tags/merge',{method:'POST',
              headers:{'Content-Type':'application/json'},
              body:JSON.stringify({from:from,to:to})});
            toast('Merged — '+res.changed+' jots rewritten');
            allTags=(await api('/tags')).tags;await refreshStats();render();
          }catch(e){toast(e.message,'err');}
        };
        act.append(keep,b);c.append(act);L.append(c);
      });
    }

    L.append(el('div','sect','Vocabulary — '+tags.count+' tags'));
    if(!tags.tags.length){
      L.append(el('div','empty','Nothing tagged yet.'));
    }else{
      let max=1;tags.tags.forEach(t=>{if(t.count>max)max=t.count;});
      tags.tags.forEach(function(s){
        const row=el('div','vrow');
        const fill=el('i','fill');fill.style.width=(100*s.count/max)+'%';row.append(fill);
        row.append(el('span',tagClass(s.tag),s.tag));
        row.append(el('span','n',s.count));
        const w=el('span','when',ago(s.last));w.title='last used '+stamp(s.last);row.append(w);
        row.onclick=function(){view='search';activeTags=new Set([s.tag]);drawNav();render();};
        L.append(row);
      });
    }
  }catch(e){L.append(el('div','note bad',e.message));}
}

/* ---------- activity monitor ----------
   WHAT IS TALKING TO THIS PROCESS, RIGHT NOW. Everything else in this dashboard describes the
   store; this describes the service. It reads GET /activity, which answers with both halves of
   that question at once - counters since the process started, and a ring of one-second buckets -
   so the whole view costs one request per tick. See core/ActivityMeter.h.

   NOT THE ACTIVITY CARD ON THE DASHBOARD, and the distinction matters. That card counts what the
   store has accumulated over months, out of the history log. This counts what the process is
   handling per second since it started, and a restart zeroes it.

   THE ONLY LIVE VIEW IN HERE, which is why it is built differently from the others. Every other
   view is rebuilt wholesale by render(); this one builds its shell once and then mutates path
   data in place on a one-second timer, because replacing the SVG sixty times a minute would throw
   away the crosshair, the tooltip and the hover position along with it.

   THE GRAPH DOES NOT COUNT ITSELF, or anything else this page does. It polls as often as once a
   second, the rest of the dashboard polls /stats, and a page load is a quarter of a megabyte - all
   of which used to be drawn here, so a quiet Loom with the tab open looked busy and every reload
   was the tallest spike on the bytes plot. The server now drops anything identified as the
   dashboard (core/ActivityMeter.h), so what is left is agents over MCP and other REST callers:
   traffic from actually using Loom. */
/* THE THREE SPANS, each with its own bucket size - and the bucket size IS the refresh interval.
   That pairing is the design, not a coincidence of numbers: a poll that arrives more often than a
   bucket fills just redraws the same picture, and one that arrives less often skips buckets, so
   the graph walks left one bucket per tick at every span. It also keeps every span to 120-180
   points, which is about what a plot this wide can show before a bucket gets narrower than a
   pixel - thirty minutes at one second each would be 1800 rows re-sent to draw the same line.
   The server aligns buckets to the epoch (core/ActivityMeter.h), so the history does not
   regroup between polls either. */
const AM_RANGES=[{s:120,step:1,label:'2m'},{s:300,step:2,label:'5m'},{s:1800,step:10,label:'30m'}];
let amRange=AM_RANGES[0],amTimer=null;
/* Stored by span in seconds. Anything else, including the 60 and 300-with-1s-buckets an earlier
   build stored, falls back to the first span rather than to a range this build cannot draw. */
try{const r=parseInt(localStorage.getItem('loom-act-range'),10);
    amRange=AM_RANGES.find(x=>x.s===r)||AM_RANGES[0];}catch(e){}
const amQuery=()=>'/activity?seconds='+amRange.s+'&step='+amRange.step;
/* "2 minutes", "30 minutes", "90 seconds" - spans are whole minutes in practice, but a clamped
   response need not be, and a caption that rounds a span to a length it is not is wrong. */
function amSpan(sec,bShort){
  if(sec%60===0){const m=sec/60;return bShort?m+'m':m+(m===1?' minute':' minutes');}
  if(sec>60&&bShort)return Math.floor(sec/60)+'m '+(sec%60)+'s';
  return bShort?sec+'s':sec+(sec===1?' second':' seconds');
}
/* A rate with the precision it deserves: 0.4/s over a 10-second bucket is a real figure, and
   rounding it to 0 would draw a quiet spell that was not quiet. */
const amRate=v=>(v>=10||Number.isInteger(v))?String(Math.round(v)):v.toFixed(1);

const SVGNS='http://www.w3.org/2000/svg';
const svgEl=(t,c)=>{const e=document.createElementNS(SVGNS,t);if(c)e.setAttribute('class',c);return e;};

/* Bytes at the precision the number deserves - three significant figures is noise on a counter
   that moves every second. */
function amBytes(n){
  n=Number(n||0);
  if(n<1024)return n+' B';
  if(n<1048576)return (n/1024).toFixed(n<10240?1:0)+' KB';
  if(n<1073741824)return (n/1048576).toFixed(n<10485760?1:0)+' MB';
  return (n/1073741824).toFixed(2)+' GB';
}
function amDur(s){
  s=Math.max(0,Math.floor(Number(s)||0));
  if(s<60)return s+'s';
  if(s<3600)return Math.floor(s/60)+'m '+(s%60)+'s';
  if(s<86400)return Math.floor(s/3600)+'h '+Math.floor((s%3600)/60)+'m';
  return Math.floor(s/86400)+'d '+Math.floor((s%86400)/3600)+'h';
}
/* THE AXIS CEILING, which is not the same number as the peak and must never be printed as one.
   On a plot that rescales every second, a top edge pinned to the exact busiest sample breathes
   with the traffic - every new high redraws all three rows - so the ceiling is rounded up to 1/2/5
   times a power of ten and only moves when the traffic changes magnitude. The label beside it
   still reports the REAL peak; the tallest band simply does not touch the top, which is what an
   axis with a rounded maximum looks like everywhere else. */
function amNice(n){
  if(!(n>0))return 1;
  const p=Math.pow(10,Math.floor(Math.log10(n))),f=n/p;
  return (f<=1?1:f<=2?2:f<=5?5:10)*p;
}

/* STEPPED, NOT INTERPOLATED. Each sample is a bucket covering one whole second, so the value holds
   flat across its second and jumps at the boundary. A diagonal between two buckets would draw
   traffic at instants that were never measured. */
function amPath(vals,max,n,bClose){
  let d='';
  for(let i=0;i<n;i++){
    const y=(100-Math.min(1,(vals[i]||0)/max)*100).toFixed(2);
    d+=(i?'L':(bClose?'M0 100L':'M'))+i+' '+y+'L'+(i+1)+' '+y;
  }
  return bClose?d+'L'+n+' 100Z':d;
}

/* The seam between two stacked bands - the same stepped outline, but BROKEN WHERE THE BAND ABOVE IT
   IS EMPTY. Without that break it is drawn the whole width regardless, and at every second where
   the upper band happens to be zero the two outlines coincide: the seam then strokes the panel
   colour along the top of the band BELOW, capping it with 2px of background. Which is the ordinary
   case here, not a corner one - most seconds are all agents and nothing else, so an unbroken seam
   would shave the top off the only band with anything in it. */
function amSeam(cum,upper,max,n){
  let d='',bOpen=false;
  for(let i=0;i<n;i++){
    if(!(upper[i]>0)){bOpen=false;continue;}
    const y=(100-Math.min(1,(cum[i]||0)/max)*100).toFixed(2);
    d+=(bOpen?'L':'M')+i+' '+y+'L'+(i+1)+' '+y;
    bOpen=true;
  }
  return d;
}

/* One plot row: a caption, its OWN peak at the right edge, and the plot.
   vClasses is the stack BOTTOM FIRST. The paths go into the DOM top-band-first so the bottom band
   paints last and therefore on top, which is what lets every band be drawn as a plain area from
   the baseline - each one covering the cumulative total beneath it - instead of as a ribbon whose
   two outlines have to be kept in lockstep.
   THE PEAK IS PER ROW because the rows are small multiples on independent scales: transactions and
   bytes cannot share a y-axis, and bytes-in is routinely two orders of magnitude under bytes-out.
   That right-edge number is what stops the rows being read against each other, so it is never
   omitted, not even when the row is flat. */
function amPlot(sTitle,vClasses){
  const p={node:el('div','am-row'),fills:[],seams:[]};
  const head=el('div','am-rowhead');
  head.append(el('span',null,sTitle));
  p.peak=el('span','n','');head.append(p.peak);
  p.node.append(head);

  const svg=svgEl('svg','am-plot');
  svg.setAttribute('preserveAspectRatio','none');
  svg.setAttribute('viewBox','0 0 1 100');
  p.grid=svgEl('line','grid');
  p.grid.setAttribute('x1',0);p.grid.setAttribute('y1',50);p.grid.setAttribute('y2',50);
  svg.append(p.grid);
  for(let i=vClasses.length-1;i>=0;i--){
    const q=svgEl('path',vClasses[i]);svg.append(q);p.fills[i]=q;
  }
  for(let i=0;i+1<vClasses.length;i++){
    const q=svgEl('path','seam');svg.append(q);p.seams.push(q);
  }
  p.partial=svgEl('rect','am-partial');
  p.partial.setAttribute('y',0);p.partial.setAttribute('height',100);
  p.partial.setAttribute('width',1);
  svg.append(p.partial);
  p.node.append(svg);
  p.svg=svg;
  return p;
}

/* vBands is bottom-first; each entry is that band's own per-second values. They are turned into
   RUNNING TOTALS here, once, rather than at every call site - a stacked area is a set of
   cumulative areas and getting that wrong is the classic way a stack silently under-reports. */
function amStack(p,vBands,max,n,sPeak){
  p.svg.setAttribute('viewBox','0 0 '+n+' 100');
  p.grid.setAttribute('x2',n);
  p.partial.setAttribute('x',n-1);
  p.peak.textContent='peak '+sPeak;

  const run=new Array(n).fill(0);
  const cumulative=vBands.map(function(vals){
    for(let i=0;i<n;i++)run[i]+=(vals[i]||0);
    return run.slice();
  });
  for(let b=0;b<vBands.length;b++){
    p.fills[b].setAttribute('d',amPath(cumulative[b],max,n,true));
    /* A seam per boundary BETWEEN bands - the topmost band's outline is the edge of the data, not
       a join, and stroking it in the panel colour would erase it. */
    if(b+1<vBands.length)p.seams[b].setAttribute('d',amSeam(cumulative[b],vBands[b+1],max,n));
  }
}

async function viewActivity(target){
  const L=target;
  clearInterval(amTimer);amTimer=null;

  let first;
  try{first=await api(amQuery());}
  catch(e){L.append(el('div','note bad',e.message));return;}

  /* Index of each surface inside a sample's "req" array. Read from the payload rather than
     hardcoded: the server declares the order precisely so this does not have to guess it, and a
     band drawn against the wrong index is a mislabelled graph, not a visible error. */
  const SURF=(first.window||{}).surfaces||['mcp','rest'];
  const iOf=k=>SURF.indexOf(k);
  const iMcp=iOf('mcp'),iRest=iOf('rest');
  const at=(s,i)=>(i<0?0:(s.req||[])[i]||0);

  /* ---- session counters ---- */
  const tiles=el('div','am-tiles');L.append(tiles);
  const T={};
  const tile=function(key,sLabel){
    const t=el('div','am-tile');
    t.append(el('div','am-lbl',sLabel));
    const num=el('div','am-num');t.append(num);
    const cap=el('div','am-cap','');t.append(cap);
    const sub=el('div','am-sub','');t.append(sub);
    T[key]={num:num,cap:cap,sub:sub,tile:t};
    tiles.append(t);
    return T[key];
  };
  const reqTile=tile('req','Requests');
  /* The split bar lives inside the Requests tile rather than becoming a fourth plot: the session
     breakdown is a composition of ONE total, which a 6px bar says completely and a chart would
     need a whole panel to say worse. Its caption carries the same three swatches, so identity is
     never colour alone. */
  const split=el('div','am-split');
  reqTile.tile.insertBefore(split,reqTile.cap);
  const segs={};
  ['mcp','rest'].forEach(function(k){segs[k]=el('i',k);split.append(segs[k]);});
  tile('in','Bytes in');
  tile('out','Bytes out');
  tile('rate','Busiest second');

  /* ---- the walking graph ---- */
  const card=el('div','ov-panel am-panel');L.append(card);
  const ch=el('div','phead');const ch1=el('div');
  ch1.append(el('div','eyebrow','LIVE TRAFFIC'));
  const chTitle=el('h3',null,'');ch1.append(chTitle);
  ch.append(ch1);
  const leg=el('div','am-legend');
  [['mcp','Agents (MCP)'],['rest','Other REST']].forEach(function(q){
    const sp=el('span');sp.append(el('i',q[0]));sp.append(document.createTextNode(q[1]));leg.append(sp);
  });
  ch.append(leg);
  /* The span control, in one row above the plots. Three fixed spans rather than a free field: the
     ring behind it holds thirty minutes (core/ActivityMeter.h), and each span carries the bucket
     size that suits it - see AM_RANGES. */
  const range=el('div','am-range');
  AM_RANGES.forEach(function(q){
    const b=el('button',amRange===q?'on':'',q.label);
    b.title='Last '+amSpan(q.s)+', updated every '+amSpan(q.step);
    b.onclick=function(){
      amRange=q;
      try{localStorage.setItem('loom-act-range',String(q.s));}catch(e){}
      render();
    };
    range.append(b);
  });
  ch.append(range);
  card.append(ch);

  const plots=el('div','am-plots');card.append(plots);
  const pReq=amPlot('Transactions',['am-fill-mcp','am-fill-rest']);
  const pOut=amPlot('Bytes out',['am-fill-bytes']);
  const pIn =amPlot('Bytes in',['am-fill-bytes']);
  plots.append(pReq.node,pOut.node,pIn.node);

  /* ONE crosshair for all three rows, spanning the block rather than living inside a plot: the
     question at a given second is "what was happening", and that is all three rows at once. */
  const cross=el('div','am-cross');cross.hidden=true;plots.append(cross);
  const tip=el('div','am-tip');tip.hidden=true;plots.append(tip);
  const xs=el('div','am-x');card.append(xs);
  const xa=el('span',null,'');const xb=el('span',null,'');
  xs.append(xa,xb,el('span',null,'now'));
  const idle=el('div','am-idle','');card.append(idle);

  /* step and span as the server RETURNED them, which after clamping need not be what was asked. */
  let samples=[],step=1,span=0;

  const showTip=function(ev){
    if(!samples.length)return;
    const box=plots.getBoundingClientRect();
    let i=Math.floor((ev.clientX-box.left)/box.width*samples.length);
    i=Math.max(0,Math.min(samples.length-1,i));
    const s=samples[i],px=(i+0.5)/samples.length*box.width;
    cross.hidden=false;cross.style.left=px+'px';

    const total=at(s,iMcp)+at(s,iRest);
    tip.innerHTML='';
    /* A bucket wider than a second is a span, and its totals are totals OVER that span - say
       both, or "12 transactions" reads as twelve in one second on a plot drawn in rates. */
    const t0=new Date(s.t*1000).toLocaleTimeString();
    tip.append(el('b',null,step>1?t0+' – '+new Date((s.t+step)*1000).toLocaleTimeString()+
      ' ('+step+'s)':t0));
    const g=el('div','am-tipgrid');
    const pair=function(k,v){g.append(el('span',null,k));g.append(el('span',null,v));};
    pair('Transactions',String(total));
    pair('Agents',String(at(s,iMcp)));
    pair('Other REST',String(at(s,iRest)));
    pair('Bytes out',amBytes(s.out));
    pair('Bytes in',amBytes(s.in));
    if(s.err)pair('Errors',String(s.err));
    tip.append(g);
    tip.hidden=false;
    /* Flip to the left of the cursor near the right edge, or the tooltip clips off the panel -
       which is exactly where the cursor sits when you are watching the live end. */
    const w=tip.offsetWidth;
    tip.style.left=(px+12+w>box.width?Math.max(0,px-12-w):px+12)+'px';
    tip.style.top='4px';
  };
  plots.addEventListener('mousemove',showTip);
  plots.addEventListener('mouseleave',function(){cross.hidden=true;tip.hidden=true;});

  const paint=function(d){
    samples=d.samples||[];
    step=(d.window||{}).step||1;
    span=(d.window||{}).seconds||samples.length*step;
    const n=samples.length;
    const S=d.session||{},by=S.by_surface||{};
    const mcp=by.mcp||{},rest=by.rest||{};

    /* Labelled off the span that CAME BACK, not the span asked for. The ring
       clamps a request wider than it holds (core/ActivityMeter.h), so the two can differ, and the
       caption that differs from the plot beneath it is the one that is wrong. */
    chTitle.textContent='The last '+amSpan(span);
    T.req.num.textContent=Number(S.requests||0).toLocaleString();
    ['mcp','rest'].forEach(function(k){
      const v=(k==='mcp'?mcp:rest).requests||0;
      segs[k].style.flex=v;segs[k].hidden=!v;
    });
    T.req.cap.innerHTML='';
    [['mcp',mcp.requests,'agents'],
     ['rest',rest.requests,'other']].forEach(function(q,ix){
      if(ix)T.req.cap.append(document.createTextNode(' · '));
      T.req.cap.append(el('i',q[0]));
      T.req.cap.append(document.createTextNode(' '+Number(q[1]||0).toLocaleString()+' '+q[2]));
    });
    T.req.sub.textContent=S.errors
      ?Number(S.errors).toLocaleString()+' answered with an error'
      :'none answered with an error';

    T.in.num.textContent=amBytes(S.bytes_in);
    T.in.cap.textContent=amBytes(mcp.bytes_in)+' of it from agents';
    T.in.sub.textContent='what callers sent';
    T.out.num.textContent=amBytes(S.bytes_out);
    T.out.cap.textContent=amBytes(mcp.bytes_out)+' of it to agents';
    T.out.sub.textContent='what Loom answered with';

    T.rate.num.innerHTML='';
    T.rate.num.append(document.createTextNode(String(S.peak_rps||0)));
    T.rate.num.append(el('small',null,'/s'));
    T.rate.cap.textContent='since this process started';
    T.rate.sub.textContent='up '+amDur(S.uptime_s)+
      (S.last_request_at?' · last call '+ago(S.last_request_at):'');

    let maxReq=0,maxOut=0,maxIn=0;
    samples.forEach(function(s){
      const t=at(s,iMcp)+at(s,iRest);
      if(t>maxReq)maxReq=t;
      if(s.out>maxOut)maxOut=s.out;
      if(s.in>maxIn)maxIn=s.in;
    });
    /* PLOTTED AS RATES. A wider bucket holds more requests, so raw bucket totals would make the
       30-minute view look ten times busier than the 2-minute one for identical traffic, and the
       "/s" beside every peak would be false. Dividing by the step keeps all three spans on one
       unit. The tooltip is the one place totals are shown, and it names the span it covers. */
    const per=v=>v/step;
    amStack(pReq,[samples.map(s=>per(at(s,iMcp))),
                  samples.map(s=>per(at(s,iRest)))],amNice(per(maxReq)),n,amRate(per(maxReq))+'/s');
    amStack(pOut,[samples.map(s=>per(s.out))],amNice(per(maxOut)),n,amBytes(Math.round(per(maxOut)))+'/s');
    amStack(pIn ,[samples.map(s=>per(s.in ))],amNice(per(maxIn )),n,amBytes(Math.round(per(maxIn )))+'/s');

    xa.textContent='−'+amSpan(span,true);
    xb.textContent='−'+amSpan(Math.round(span/2/step)*step,true);

    const seen=samples.reduce((a,s)=>a+at(s,iMcp)+at(s,iRest),0);
    idle.textContent=seen?'':'Nothing has called Loom in the last '+amSpan(span)+'.';
  };

  paint(first);

  amTimer=setInterval(async function(){
    /* A guard rather than a teardown hook: render() is called from a dozen places and none of them
       know this view left a timer running. One check per tick is cheaper than a contract every
       caller has to keep. */
    if(view!=='activity'){clearInterval(amTimer);amTimer=null;return;}
    try{paint(await api(amQuery()));}
    catch(e){idle.textContent='Not answering — '+e.message;}
  },amRange.step*1000);
}

/* ---------- health ---------- */
async function viewHealth(target){
  const L=target;
  try{
    const s=await api('/stats');const p=s.persistence||{};
    const group=function(title,rows){
      L.append(el('div','sect',title));
      rows.forEach(function(kv){
        const r=el('div','vrow');r.style.cursor='default';
        r.append(el('span',null,kv[0]));r.append(el('span','n',kv[1]));L.append(r);
      });
    };
    group('Store',[['Jots',s.jots],['Named',s.named],['Tag vocabulary',s.tags],
      ['Distinct terms',s.terms],['Pending links',s.pending_links],['Editors',s.editors]]);
    if(s.oldest)group('Span',[['Oldest',stamp(s.oldest)],['Newest',stamp(s.newest)]]);

    /* Since-process-start counters, not lifetime totals - a restart zeroes these. Needs attention
       is the exception: a live count (unprocessed jots + pending watched files) rather than
       something accumulated since start. */
    const attnRows=[['New jots',s.jots_added],['New tags',s.tags_added],
      ['Todos added',s.todos_added],['Needs attention',(s.needs_attention||{}).total||0]];
    if(s.triage&&(s.triage.calls_this_run||0))
      attnRows.push(['Cloud agent calls',s.triage.calls_this_run]);
    if(s.resolver)attnRows.push(['Offline triage calls',s.resolver.calls||0]);
    group('This run',attnRows);

    if(!p.enabled){
      L.append(el('div','sect','Durability'));
      L.append(el('div','note bad',
        'Running in RAM only — everything is lost on restart. Start without --no-persist.'));
    }else{
      group('Durability',[['WAL bytes',p.wal_bytes],['Lines appended',p.appended],
        ['Fsyncs',p.synced],['Queue depth',p.queued],['Snapshots',p.snapshots]]);
      const row=el('div','row');row.style.marginTop='16px';
      const snap=el('button','btn tiny','Snapshot now');
      snap.onclick=async function(){try{const r=await api('/admin/snapshot',{method:'POST'});
        toast('Snapshot wrote '+r.records+' records');render();}
        catch(e){toast(e.message,'err');}};
      const fl=el('button','btn tiny','Flush WAL');
      fl.onclick=async function(){try{await api('/admin/flush',{method:'POST'});toast('Flushed');}
        catch(e){toast(e.message,'err');}};
      row.append(snap,fl);L.append(row);
    }

    /* Only present when the service was started with --jot-host - see main.cpp and
       persist/JotStatus.h. reachable is a cached TCP connect, not a real HTTP health check -
       jot has no /health route of its own (its only route is POST /jot). */
    if(s.jot){
      L.append(el('div','sect','Jot'));
      L.append(el('div','note '+(s.jot.reachable?'good':'bad'),
        (s.jot.reachable?'Reachable — ':'Unreachable — ')+
        'the ZHotkey ingest endpoint. Last checked '+ago(s.jot.checked_at)+'.'));
    }

    /* Only present with --resolver-host configured (main.cpp, persist/TriageClient.h). Counters
       are since process start; there is no ledger behind this because there is no spend to bound.
       The three outcomes are broken out rather than summed: "declined" is the service doing its
       job - refusing to guess is the behaviour that makes it safe to trust with the rest - while
       "failed" means it was never reached at all, and only the second is a problem. */
    if(s.resolver){
      const rs=s.resolver;
      L.append(el('div','sect','Offline triage'));
      const bad=rs.breaker_open||(rs.failed||0)>0;
      L.append(el('div','note '+(bad?'bad':'good'),
        (rs.breaker_open
           ? 'PAUSED after '+(rs.consecutive_failures||0)+' consecutive failures — backing off '+
             'before retrying. '
           : 'Answering at '+rs.endpoint+'. ')+
        'Jots the built-in rules could not settle go here before they go to you.'));
      group('Offline triage',[['Endpoint',rs.endpoint],
        ['Calls this run',rs.calls||0],
        ['Proposals applied',rs.applied||0],
        ['Declined (refused to guess)',rs.declined||0],
        ['Failed to reach',rs.failed||0],
        ['Average round trip',(rs.avg_ms||0)+' ms'],
        ['Last round trip',(rs.last_ms||0)+' ms']]);
    }

    L.append(el('div','sect','Endpoints'));
    L.append(el('div','note','REST at /jots · MCP at /mcp — connect an agent with: '+
      'claude mcp add --transport http loom '+location.origin+'/mcp'));
    /* Health counts what the STORE gained this run; how much traffic it took to gain it lives one
       tab over. Said here because the two are easily confused and only one of them is on this
       page - a reader looking for request rates should be sent, not left to conclude Loom does
       not measure them. */
    const actLink=el('div','note','Request and byte rates, per second, are in the Activity view.');
    const ab=el('a',null,' Open it →');
    ab.style.cssText='color:var(--accent-ink);cursor:pointer';
    ab.onclick=function(){view='activity';drawNav();render();};
    actLink.append(ab);
    L.append(actLink);
  }catch(e){L.append(el('div','note bad',e.message));}
}

/* ---------- history ----------
   Reads GET /history and offers the two things the log is for: putting a version back, and - when
   something was written down that should never have been - marking jots for a purge.

   RESTORE AND PURGE ARE DELIBERATELY UNALIKE HERE. Restore is one click with an undo toast, because
   it is reversible: restoring the wrong version just adds another entry you can restore past. Purge
   takes a checkbox, a reason, a dialog and then a procedure carried out with the service stopped,
   because it is the one operation in Loom that nothing can walk back - including the log this page
   is showing you. The asymmetry in the UI is the point. */
let histFilterID=0;
let purgeSel=new Set();

function histOpClass(e,bFirstForJot){
  if(e.op==='del')return 'del';
  return bFirstForJot?'new':'put';
}

/* Who wrote it and from where. The editor is what the writer CALLED itself and the origin is the
   address the server actually saw - both, side by side, because either alone is misleading: the
   name is unverifiable, and the address cannot tell claude from codex on one machine. */
function histWho(e){
  const meta=el('div','hmeta');
  meta.append(el('b',null,e.editor||'user'));
  if(e.origin)meta.append(el('div','horigin',e.origin));
  meta.append(document.createTextNode(ago(e.at)));
  return meta;
}

function histRow(e,firstSeq,bMember,latestSeq){
  const row=el('div','hrow'+(purgeSel.has(e.id)?' sel':''));
  const cls=histOpClass(e,firstSeq.has(e.seq));
  row.append(el('div','hop '+cls,cls==='del'?'deleted':(cls==='new'?'created':'edited')));

  const main=el('div','hmain');
  /* The summary is what a human recognizes the jot by; the slug (e.name) is an address, not a
     caption, so it rides underneath as a secondary line and only when the jot actually has one -
     most todos don't, and printing "(unnamed)" as the headline for every one of them was the bug. */
  main.append(el('div','hname'+(e.op==='del'?' gone':''),e.summary||e.name||'(unnamed)'));
  const subBits=[];
  if(e.name&&e.name!==e.summary)subBits.push(e.name);
  /* A row can stand for a run of edits folded together - say so, or the caption reads as the only
     thing that happened when it is really the net effect of several saves. */
  if(e.edits>1)subBits.push(e.edits+' edits');
  if(subBits.length)main.append(el('div','hsum',subBits.join('  ·  ')));
  /* Clicking the row filters to that jot - "what else happened to this one" is the question you
     always have next. */
  main.style.cursor='pointer';
  main.onclick=function(){histFilterID=e.id;render();};
  row.append(main);
  row.append(histWho(e));

  const acts=el('div','hacts');
  /* Restore is a no-op on the entry that IS the jot's current state - it would write back exactly
     what is already there. A delete is the one exception: that current state is "gone", and putting
     it back is the entire point of the row, so Undo delete stays regardless. */
  const isCurrent=e.op!=='del'&&latestSeq&&latestSeq.has(e.seq);
  if(isCurrent){
    acts.append(el('div','hcurrent','current version'));
  }else{
    const rb=el('button','btn tiny',e.op==='del'?'Undo delete':'Restore');
    rb.title=e.op==='del'
      ?'Put this jot back as it was immediately before the delete'
      :'Make this jot look like it did at this point';
    rb.onclick=async function(){
      rb.disabled=true;
      try{
        const r=await api('/history/restore',
          {method:'POST',headers:{'Content-Type':'application/json'},
           body:JSON.stringify({seq:e.seq})});
        toast(r.no_change?'already at that version'
             :r.undid_delete?'restored '+(r.jot.name||'the jot')
                            :'restored '+(r.jot.name||'the jot')+' to that version');
        render();
      }catch(err){toast(err.message,'bad');rb.disabled=false;}
    };
    acts.append(rb);
  }

  /* Purge is per JOT, so it stays on the individual rows even inside a group - marking "the merge"
     for purging would mean nothing, and marking the wrong jot would mean far too much. */
  const cb=el('input');cb.type='checkbox';cb.checked=purgeSel.has(e.id);
  cb.title='Mark this jot for purging';
  cb.onchange=function(){
    if(cb.checked)purgeSel.add(e.id);else purgeSel.delete(e.id);
    render();
  };
  acts.append(cb);
  row.append(acts);
  if(bMember)row.classList.add('member');
  return row;
}

/* One multi-record operation as a single row that expands. The action it offers is UNDO THE WHOLE
   THING, which is the only thing anybody wants from a tag merge that turned out wrong - and until
   transaction ids existed it took one restore per affected jot to get there. */
function histTxnRow(g,firstSeq,latestSeq){
  const wrap=el('div');
  const head=g.members[0];
  const row=el('div','hrow txnrow');
  row.append(el('div','hop txn','merged'));

  const main=el('div','hmain');
  main.append(el('div','hname',g.members.length+' jot'+(g.members.length===1?'':'s')+
    ' changed in one operation'));
  main.append(el('div','hsum',(head.summary||'')+'  ·  operation '+g.txn));
  row.append(main);
  row.append(histWho(head));

  const acts=el('div','hacts');
  const members=el('div','htxn-members');members.hidden=true;
  g.members.forEach(function(e){members.append(histRow(e,firstSeq,true,latestSeq));});

  const toggle=el('button','htxn-toggle','▸ '+g.members.length);
  toggle.title='Show the jots this changed';
  toggle.onclick=function(){
    members.hidden=!members.hidden;
    toggle.textContent=(members.hidden?'▸ ':'▾ ')+g.members.length;
  };
  acts.append(toggle);

  const ub=el('button','btn tiny danger','Undo operation');
  ub.title='Put every jot this touched back the way it was immediately before';
  ub.onclick=async function(){
    ub.disabled=true;
    try{
      const r=await api('/history/restore',
        {method:'POST',headers:{'Content-Type':'application/json'},
         body:JSON.stringify({txn:g.txn,undo:true})});
      /* Partial success is a real outcome here - a jot edited or deleted since the merge is refused
         on its own rather than failing the whole undo - so the count that was NOT put back is the
         part worth saying out loud. */
      toast(r.failed
        ?'put back '+r.restored+' of '+(r.restored+r.unchanged+r.failed)+' - '+r.failed+
         ' could not be, they changed since'
        :'put back '+(r.restored||r.unchanged)+' jot'+((r.restored||r.unchanged)===1?'':'s'),
        r.failed?'bad':'');
      render();
    }catch(err){toast(err.message,'bad');ub.disabled=false;}
  };
  acts.append(ub);
  row.append(acts);

  wrap.append(row,members);
  return wrap;
}

async function viewHistory(target){
  const L=target;

  /* A pending request outranks everything else on the page: it means somebody has already asked
     for an irreversible thing and it is sitting there waiting to be carried out or cancelled. */
  try{
    const pending=await api('/purge/request');
    const b=el('div','purgebanner');
    b.append(el('h3',null,'A purge is pending'));
    const p=el('p');
    p.append(document.createTextNode(
      pending.jots.length+' jot'+(pending.jots.length===1?'':'s')+' marked by '+
      (pending.requested_by||'someone')+' on '+stamp(pending.created)+'. '+
      'Nothing has been erased yet - the request is inert until somebody runs the offline purge.'));
    b.append(p);
    if(pending.reason)b.append(el('p',null,'Reason: '+pending.reason));
    const row=el('div','row');
    const show=el('button','btn tiny','Show instructions');
    show.onclick=function(){showPurgeInstructions(pending.instructions);};
    const cancel=el('button','btn tiny danger','Cancel the request');
    cancel.onclick=async function(){
      try{await api('/purge/request',{method:'DELETE'});toast('purge request cancelled');render();}
      catch(e){toast(e.message,'bad');}
    };
    row.append(show,cancel);b.append(row);
    L.append(b);
  }catch(e){/* 404 is the normal case - no request pending */}

  const head=el('div','row');head.style.marginBottom='14px';
  head.append(el('div','sect','Every change, newest first'));
  if(histFilterID){
    const clear=el('button','btn tiny','Showing one jot - show all');
    clear.onclick=function(){histFilterID=0;render();};
    head.append(clear);
  }
  L.append(head);

  let data;
  try{
    data=await api('/history?limit=200'+(histFilterID?'&id='+histFilterID:''));
  }catch(e){
    L.append(el('div','note bad',e.message));
    return;
  }

  if(!data.entries.length){
    L.append(el('div','note','Nothing recorded yet. Every create, edit and delete lands here.'));
    return;
  }

  /* Oldest-first pass to work out which entry is a jot's FIRST, so it can read "created" rather
     than "edited" - the log itself does not distinguish them, because a put is a put. */
  const seen=new Set();
  const firstSeq=new Set();
  for(let i=data.entries.length-1;i>=0;i--){
    const e=data.entries[i];
    if(e.op!=='del'&&!seen.has(e.id)){seen.add(e.id);firstSeq.add(e.seq);}
  }
  const seenLatest=new Set();
  const latestSeq=new Set();
  for(let i=0;i<data.entries.length;i++){
    const e=data.entries[i];
    if(!seenLatest.has(e.id)){seenLatest.add(e.id);latestSeq.add(e.seq);}
  }

  /* Rows carrying the same 'txn' were ONE act - a tag merge rewriting every jot that held a tag.
     They arrive adjacent because the store holds its write lock for the whole operation, so folding
     a run of them keeps the day bars and the ordering exactly as they were. The GROUP is the thing
     you undo; its members are collapsed because forty rows all reading "+loom, -looom" is not
     history, it is noise - and restoring one of them is almost never what anybody meant. */
  const groups=[];
  data.entries.forEach(function(e){
    const last=groups.length?groups[groups.length-1]:null;
    if(e.txn&&last&&last.txn===e.txn){last.members.push(e);return;}
    groups.push(e.txn?{txn:e.txn,members:[e]}:{one:e});
  });

  let lastDay='';
  groups.forEach(function(g){
    const head=g.one||g.members[0];
    const day=dayKey(head.at);
    if(day!==lastDay){lastDay=day;L.append(el('div','daybar',dayLabel(head.at)));}
    if(g.one){L.append(histRow(g.one,firstSeq,false,latestSeq));return;}
    L.append(histTxnRow(g,firstSeq,latestSeq));
  });

  if(data.total>data.entries.length)
    L.append(el('div','note','Showing the most recent '+data.entries.length+' of '+data.total+
      ' entries in memory. Older ones are still in loom.history on disk.'));

  if(purgeSel.size){
    const bar=el('div','purgebar');
    bar.append(document.createTextNode(
      purgeSel.size+' jot'+(purgeSel.size===1?'':'s')+' marked. Purging erases every version of '+
      'them from the snapshot, the WAL and this log - it cannot be undone.'));
    const go=el('button','btn tiny danger','Request purge...');
    go.onclick=openPurge;
    const clr=el('button','btn tiny ghost','Clear');
    clr.onclick=function(){purgeSel.clear();render();};
    bar.append(go,clr);
    L.append(bar);
  }
}

function showPurgeInstructions(sText){
  $('#purge-step').textContent=sText;
  $('#purge-ask').style.display='none';
  $('#purge-done').style.display='';
  /* Reached two ways: from the pending banner with the dialog CLOSED, and from Write-the-request
     with it already open on the ask step. showModal() on an open dialog throws InvalidStateError,
     so the second path has to swap panels without reopening. */
  const d=$('#purge-dialog');
  if(!d.open)d.showModal();
}

function openPurge(){
  $('#purge-reason').value='';
  $('#purge-count').textContent=purgeSel.size+' jot'+(purgeSel.size===1?'':'s');
  $('#purge-ask').style.display='';
  $('#purge-done').style.display='none';
  $('#purge-dialog').showModal();
  $('#purge-reason').focus();
}

$('#purge-cancel').addEventListener('click',()=>$('#purge-dialog').close());
$('#purge-close').addEventListener('click',function(){$('#purge-dialog').close();render();});
/* copyText, not a second hand-rolled clipboard call - that is exactly how this button shipped
   broken: navigator.clipboard is undefined on a non-secure origin and the reimplementation had
   neither the existence check nor the modal-aware fallback. */
$('#purge-copy').addEventListener('click',function(){
  copyText($('#purge-step').textContent,this);
});
$('#purge-submit').addEventListener('click',async function(){
  const reason=$('#purge-reason').value.trim();
  if(!reason){toast('say why - the confirmation step depends on it','warn');return;}
  try{
    const r=await api('/purge/request',
      {method:'POST',headers:{'Content-Type':'application/json'},
       body:JSON.stringify({ids:Array.from(purgeSel),reason:reason})});
    purgeSel.clear();
    showPurgeInstructions(r.instructions);
  }catch(e){toast(e.message,'bad');}
});

/* ---------- detail / editor ---------- */
function renderDetail(){
  const dlg=$('#detail-dialog');
  if(!sel){
    if(dlg.open)dlg.close();
    return;
  }
  if(!dlg.open)dlg.showModal();
  const P=$('#detail');P.innerHTML='';
  const isNew=!!sel.__new;
  const W=el('div','dwrap');P.append(W);

  /* Force-todo resets the moment a different jot is opened - carrying "I turned this into a TODO"
     over to the next unrelated click would quietly tag something nobody asked to be a task.
     detailExpanded deliberately does NOT reset here: it is a remembered preference, see its
     declaration. */
  const key=isNew?'__new':sel.id;
  /* Details open in Read unless there is nothing to read; Edit sticks only for the jot it was
     picked on, like detailForceTodo. */
  if(key!==detailOpenedKey){detailForceTodo=false;detailOpenedKey=key;
    detailEditing=isNew||!(sel.text||'').trim();}

  /* ---- header: slug reads as the title on the left, id sits quietly at the right ---- */
  const h=el('div','dhead');
  if(detailTrail.length){
    const bk=el('button','btn tiny ghost dback','‹ Back');bk.type='button';
    bk.title='Back to the previous jot (or the mouse Back button)';
    bk.onclick=()=>history.back();h.append(bk);
  }
  h.append(el('h3',null,isNew?'New jot':(sel.name||'Edit jot')));
  if(!isNew)h.append(el('span','did','#'+sel.id));
  W.append(h);

  const f={};
  const sect=function(legend,host){
    const d=el('div','dsect');
    if(legend)d.append(el('div','dlegend',legend));
    (host||W).append(d);return d;
  };
  /* every field is its own .fld block so short fields can be paired two-up in a .frow when
     the panel is wide - a label and its input have to travel together through the grid. */
  /* A null label means the enclosing section's legend already names the field - repeating it
     immediately underneath is noise. The hint still gets a line of its own. */
  const field=function(key,label,tag,hint,host){
    const box=el('div','fld');(host||W).append(box);
    if(label||hint){
      const l=el('label');
      if(label)l.append(document.createTextNode(label));
      if(hint)l.append(el('u',null,hint));
      box.append(l);
    }
    const e=el(tag||'input');e.value=(sel[key]===undefined||sel[key]===null)?'':sel[key];
    e.setAttribute('data-k',key);
    if(tag==='textarea')e.rows=(key==='text')?9:2;
    box.append(e);f[key]=e;return e;
  };
  const frow=function(host){const d=el('div','frow');(host||W).append(d);return d;};

  /* ---- minimal core: what a TODO actually needs, always visible ---- */
  /* Priority/due only show for jots that are already TODO-ish (see isTodo()) - otherwise every
     ordinary jot's dialog got task controls it had no use for. "Make this a TODO" is the explicit
     opt-in for a plain jot; it doesn't touch the server by itself, it just reveals the fields so
     they can be set before the next Save. That Save is also what writes the `todo` tag - see the
     save handler; revealing the fields alone left the jot invisible to every todo-tag consumer. */
  const showTask=isTodo(sel)||detailForceTodo;
  /* pr is a plain {value} holder rather than the <select> it used to be, so Save reads priority
     the same way regardless of which control drew it. */
  const pr={value:showTask?(tagValue(sel.tags,'priority:')||''):''};
  let dueIn;

  /* ---- priority leads: highest-traffic field on a TODO, and the one that moves a card ---- */
  if(showTask){
    const prBlock=el('div','dbare');W.append(prBlock);
    prBlock.append(el('div','dlegend','priority'));
    const prRow=el('div','prio');prBlock.append(prRow);
    const rname='prio-'+key;
    const prChips={};
    /* Picking a priority WRITES it, there and then - it does not sit staged until Save. Re-ranking
       is a decision on its own, not part of an edit being composed, and the natural way to leave a
       jot you only re-ranked is to close the dialog (Esc, the backdrop, the X) - every one of which
       threw the change away while this staged a value. Same immediate-PATCH shape as Complete and
       the snooze buttons below, and as a drag between the TODO panel's columns, which is the other
       way to set exactly this field. A NEW jot has nothing to PATCH yet, so there the value still
       rides along with Create. */
    const applyPrio=async function(p){
      const prev=tagValue(sel.tags,'priority:')||'';
      pr.value=p;
      if(isNew||p===prev)return;
      /* Puts the lit chip back on what is actually stored - after a failed write, and after an
         undo, leaving the clicked one lit would claim a write that isn't there. */
      const relight=function(v){pr.value=v;if(prChips[v])prChips[v].checked=true;};
      /* A jot revealed by "Make this a TODO" carries the `todo` tag along with this first write,
         for the same reason Save does it: a bare priority: tag reads as a TODO to this dialog and
         to the panel, but to nothing outside the page - not the panel's own tag filter, not REST,
         not MCP. Writing the priority alone would leave it invisible to all of them until a Save
         that closing the dialog says isn't coming. Undo puts the priority back, not the tag: the
         button that made this a TODO was pressed on purpose. */
      const base=(detailForceTodo&&!(sel.tags||[]).some(t=>ACTION_TAGS.has(t)))?
        Object.assign({},sel,{tags:(sel.tags||[]).concat(['todo'])}):sel;
      try{
        const updated=await setPriority(base,p);
        sel=updated;
        toast(p?'Priority: '+p:'Priority cleared','ok',async function(){
          try{
            sel=await setPriority(updated,prev);
            relight(prev);
            toast(prev?'Priority: '+prev:'Priority cleared');
          }catch(err){toast(err.message,'err');}
        });
      }catch(e){
        relight(prev);
        toast(e.status===409?'Conflict - someone else changed this jot. Close and reopen.':e.message,'err');
      }
    };
    [['high','High','p-high'],['normal','Normal','p-normal'],
     ['low','Low','p-low'],['','Clear','p-none']].forEach(function(o){
      const lab=el('label','prchip '+o[2]);
      const rb=el('input');rb.type='radio';rb.name=rname;rb.value=o[0];
      rb.checked=(pr.value===o[0]);
      prChips[o[0]]=rb;
      /* Radios do the unsetting for free: "Clear" is just the option whose value is empty, so
         picking it deselects the other three exactly the way picking High does. The chip's look
         follows :checked in CSS, so there's no class to keep in sync here. */
      rb.onchange=function(){applyPrio(o[0]);};
      lab.append(rb,el('span',null,o[1]));
      prRow.append(lab);
    });
    /* Complete sits at the right end of the priority row rather than down in the actions strip:
       the two things you do to a live TODO are re-rank it and finish it, so they belong on one
       line. margin-left:auto (on .completebtn itself) does the right-justifying. Toggling it
       touches ONLY `status:done` - priority, due and everything else survive, which is what makes
       reopening a completed TODO put it back exactly as it was. */
    if(!isNew){
      const wasDone=isDone(sel);
      prRow.append(completeBtn(wasDone,async function(){
        try{
          sel=await toggleDone(sel,!wasDone);
          const updated=sel;
          toast(wasDone?'Reopened':'Marked completed','ok',async function(){
            try{
              sel=await toggleDone(updated,wasDone);
              toast(wasDone?'Marked completed':'Reopened');
              await refreshStats();render();
            }catch(err){toast(err.message,'err');}
          });
          await refreshStats();render();
        }catch(e){toast(e.message,'err');}
      }));
      /* The way back from "Make this a TODO": strips todo and the task-only tags, so the jot is a
         plain note again. Only offered when `todo` is the sole action tag - a bug/warning jot stays
         task-ish whatever this does. */
      const tags0=sel.tags||[];
      if(tags0.includes('todo')&&!tags0.some(t=>t!=='todo'&&ACTION_TAGS.has(t))){
        const nt=el('button','btn tiny ghost','Not a TODO');nt.type='button';
        nt.title='Turn this back into a plain jot (drops todo, priority, due, audience)';
        nt.onclick=async function(){
          const tags=tags0.filter(t=>t!=='todo'&&t!=='status:done'&&!/^(priority|due|for):/.test(t));
          try{
            sel=await api('/jots/'+sel.id+'?expect_updated='+(sel.updated||sel.id),
              {method:'PATCH',headers:{'Content-Type':'application/json'},body:JSON.stringify({tags})});
            detailForceTodo=false;
            toast('No longer a TODO','ok');
            await refreshStats();render();renderDetail();
          }catch(e){toast(e.status===409?'Conflict - someone else changed this jot. Close and reopen.':e.message,'err');}
        };
        prRow.append(nt);
      }
    }
  }else{
    /* Not a ghost: it's the only control between the header and the first card, so on the
       dialog's bare ground a borderless button read as a caption rather than something to press. */
    const mk=el('button','btn tiny dmktodo','Make this a TODO');
    mk.type='button';
    mk.onclick=function(){detailForceTodo=true;renderDetail();};
    W.append(mk);
  }

  /* ---- summary, with the way into everything else in its bottom-right corner ---- */
  const sumSect=sect('summary');
  /* One line: a summary is meant to be short. Still a textarea so an older long summary wraps and
     stays readable instead of scrolling sideways; it grows to fit, and Enter doesn't add lines. */
  const sumTa=field('summary',null,'textarea',null,sumSect);sumTa.rows=1;
  const fitSum=function(){sumTa.style.height='auto';sumTa.style.height=sumTa.scrollHeight+2+'px';};
  sumTa.oninput=fitSum;
  sumTa.onkeydown=function(e){if(e.key==='Enter'&&!e.ctrlKey&&!e.metaKey)e.preventDefault();};
  requestAnimationFrame(fitSum);
  const sumFoot=el('div','dsectfoot');sumSect.append(sumFoot);

  /* ---- reply: answer a jot triage flagged as needing input, and hand it back ----
     Appends "you: <answer>" under triage's "triage: needs input -> <question>" line in the details
     (the summary is left alone) and swaps the needs-input flag for status:unprocessed, so the
     next triage run picks it up again with the answer in front of it. */
  if(!isNew&&(sel.tags||[]).some(t=>t==='tbd'||t==='status:needs-input')){
    const rpSect=sect('reply to triage');
    /* The question lives in the details, which are usually collapsed - so the latest one is
       repeated here, where it's being answered. */
    const qs=(sel.text||'').match(/^triage: needs input → .*$/gm);
    const q=qs?qs[qs.length-1].replace(/^triage: needs input → /,''):'';
    if(q)rpSect.append(el('div','rpq',q));
    const rp=el('textarea');rp.rows=3;rp.placeholder=q?'Your answer':'Answer triage';
    rpSect.append(rp);
    const rpFoot=el('div','dsectfoot');rpSect.append(rpFoot);
    const rpBtn=el('button','btn tiny primary','Send to triage');rpBtn.type='button';
    rpBtn.onclick=async function(){
      const ans=rp.value.trim();
      if(!ans){rp.focus();return;}
      const tags=(sel.tags||[]).filter(t=>t!=='tbd'&&t!=='status:needs-input'&&t!=='status:unprocessed');
      tags.push('status:unprocessed');
      const text=(sel.text||'').replace(/\s+$/,'')+'\n\nyou: '+ans;
      try{
        await api('/jots/'+sel.id+'?expect_updated='+(sel.updated||sel.id),
          {method:'PATCH',headers:{'Content-Type':'application/json'},
           body:JSON.stringify({text:text,tags:tags,editor:'user'})});
        toast('Sent back to triage');
        sel=null;await refreshStats();render();
      }catch(e){toast(e.status===409?'Conflict - someone else changed this jot. Close and reopen.':e.message,'err');}
    };
    rpFoot.append(rpBtn);
  }

  /* ---- reply: a message to the user, or a jot marked for them. Same box as on the Synapse tab. */
  const answerTo=!isNew&&agentReplyTarget(sel);
  if(answerTo&&answerTo.kind!=='ask'){
    const anSect=sect({notify:'reply to this message',again:'reply to this message',unsent:'your reply was not sent'}[answerTo.kind]||'waiting on you');
    if(answerTo.kind==='notify'&&answerTo.question)anSect.append(el('div','rpq',answerTo.question));
    anSect.append(agentReplyForm(answerTo,{request:api,button:'btn tiny primary',
      ready:()=>{if(!detailDirty())return true;toast('Save your other edits first','err');return false;},
      onFail:e=>toast(e.message,'err'),
      onSent:async text=>{toast(text);sel=null;await refreshStats();render();}}));
  }

  /* ---- details, metadata: revealed together ----
     The toggle exists TWICE - once in the summary box, once in the details box - and only the one
     belonging to the currently-visible arrangement is shown. That's what lets the control sit in
     the bottom-right corner of whichever box it closes, without re-rendering the dialog to move
     it: a re-render would throw away whatever had been typed and not yet saved. */
  const detSect=sect('details');
  const dta=el('textarea');dta.setAttribute('data-k','text');dta.value=sel.text||'';dta.rows=9;
  const dview=el('div','md');
  detSect.append(dview,dta);f.text=dta;
  /* Read renders whatever is in the textarea right now, not sel.text, so it doubles as a preview of
     an unsaved edit; the textarea is only hidden, never rebuilt, so switching loses nothing. */
  const modeBar=el('div','viewtoggle');
  const readBtn=el('button',null,'Read'),editBtn=el('button',null,'Edit');
  readBtn.type=editBtn.type='button';modeBar.append(readBtn,editBtn);
  const dleg=detSect.querySelector('.dlegend');dleg.classList.add('dmode');dleg.append(modeBar);
  const applyMode=function(){
    dta.hidden=!detailEditing;dview.hidden=detailEditing;
    readBtn.classList.toggle('on',!detailEditing);editBtn.classList.toggle('on',detailEditing);
    if(detailEditing)return;
    dview.innerHTML=dta.value.trim()?mdRender(dta.value,sel.pending):
      '<p class="mdempty">No details yet - Edit to add some.</p>';
  };
  /* Switching keeps the box's height and carries the scroll position across as a fraction - the
     rendered and raw text don't line up exactly, but the same part of the jot stays roughly in view.
     The caret goes to the top with preventScroll, or focus() would jump to the end of the text. */
  const frac=e=>{const r=e.scrollHeight-e.clientHeight;return r>0?e.scrollTop/r:0;};
  const setFrac=(e,f)=>{e.scrollTop=f*(e.scrollHeight-e.clientHeight);};
  readBtn.onclick=function(){if(!detailEditing)return;
    const f=frac(dta);detailEditing=false;applyMode();setFrac(dview,f);};
  editBtn.onclick=function(){if(detailEditing)return;
    const f=frac(dview),h=dview.offsetHeight;detailEditing=true;applyMode();
    if(h)dta.style.height=Math.max(h,120)+'px';
    dta.setSelectionRange(0,0);dta.focus({preventScroll:true});setFrac(dta,f);};
  dview.ondblclick=function(e){if(e.target.closest('a')||getSelection().toString())return;
    editBtn.onclick();};
  dview.onclick=async function(e){
    const a=e.target.closest('a.wl');if(!a)return;
    e.preventDefault();
    const slug=a.dataset.slug;
    if(detailDirty()&&!confirm('Discard unsaved changes and open '+slug+'?'))return;
    try{openJot(await api('/jots/by-name/'+encodeURIComponent(slug)));}
    catch(err){toast(err.status===404?'No jot is named '+slug+' yet':err.message,'err');}
  };
  detailDirty=()=>['text','summary','name','editor'].some(k=>f[k]&&f[k].value!==(sel[k]||''));
  const detFoot=el('div','dsectfoot');detSect.append(detFoot);

  /* Due is its own subsection, above metadata: WHEN something is due is a separate decision from
     what it says and from how much it matters, and pairing it with priority in one row made the
     two look like halves of a single setting. */
  if(showTask){
    const dueSect=sect('schedule');
    /* OVERDUE rides the legend's right end, and re-checks whenever the due value changes - a snooze
       or a typed date clears it without reopening the dialog. */
    const odLeg=dueSect.querySelector('.dlegend');odLeg.classList.add('dmode');
    const odLab=el('span','odlabel','Overdue');odLeg.append(odLab);
    const syncOverdue=function(){const v=dueIn.value;
      odLab.hidden=isDone(sel)||!v||new Date(v).getTime()>=Date.now();};
    dueSect.append(el('label',null,'due'));
    dueIn=el('input','dueinput');dueIn.type='datetime-local';
    /* A click anywhere on the field opens the picker - by default only the tiny calendar icon
       did, and a click on the text just selected one segment of the date. */
    dueIn.onclick=function(){try{dueIn.showPicker();}catch(e){}};
    const dv=tagValue(sel.tags,'due:');
    dueIn.value=dv?(dv.length>10?dv:dv+'T00:00'):'';
    dueSect.append(dueIn);
    dueIn.addEventListener('input',syncOverdue);syncOverdue();

    /* Snooze is just "reschedule due to later" - there's no separate snoozed state to track, so
       these apply immediately (PATCH the due tag, update the field) rather than staging a value
       for the next unrelated Save. Only shown for an EXISTING jot with something to reschedule. */
    if(!isNew){
      const snBtns=el('div','snbtns');dueSect.append(snBtns);
      const applyDue=async function(val){
        try{
          const r=await setDue(sel,val);
          sel=r;
          dueIn.value=val?(val.length>10?val:val+'T00:00'):'';
          syncOverdue();
          toast(r.no_change?'Already due then':(val?'Rescheduled':'Due date cleared'));
        }catch(e){toast(e.message,'err');}
      };
      const mkSnBtn=function(label,fn){
        const b=el('button','btn tiny ghost',label);b.type='button';
        b.onclick=function(e){e.preventDefault();applyDue(fn());};
        snBtns.append(b);
      };
      mkSnBtn('Snooze 15m',()=>toLocalInputValue(new Date(Date.now()+15*60000)));
      mkSnBtn('Snooze 1h',()=>toLocalInputValue(new Date(Date.now()+3600000)));
      mkSnBtn('Snooze to tomorrow',()=>{const d=new Date(Date.now()+86400000);d.setHours(9,0,0,0);
        return toLocalInputValue(d);});
      mkSnBtn('Clear due',()=>'');
    }
  }

  const metaSect=sect('metadata');
  const idRow=frow(metaSect);
  field('name','slug',null,'optional - makes this jot addressable',idRow);
  /* Editor used to appear twice - once as an editable field and once as a read-only line in the
     metadata block. This is the editable one; the duplicate is gone. */
  field('editor','editor',null,null,idRow);

  const TASK_TAG=/^(priority|due):/;
  const metaRow=frow(metaSect);
  const tg=field('tags','tags',null,'comma separated',metaRow);
  tg.value=(sel.tags||[]).filter(t=>!TASK_TAG.test(t)).join(', ');
  const lk=field('links','links',null,'ids or slugs',metaRow);
  lk.value=(sel.links||[]).concat(sel.pending||[]).join(', ');

  if(!isNew&&(sel.pending||[]).length)
    metaSect.append(el('div','note','Unresolved: '+sel.pending.join(', ')+
      ' — these connect themselves when a jot takes that slug.'));

  if(!isNew){
    const m=el('div','dmeta');
    const line=function(k,v){const d=el('div');d.append(el('i',null,k));
      d.append(el('span',null,v));m.append(d);};
    line('created',stamp(sel.id));
    if(sel.updated)line('edited',stamp(sel.updated));
    metaSect.append(m);
  }

  const mkToggle=function(host,label){
    const b=el('button','btn tiny ghost',label);b.type='button';
    b.onclick=function(){detailExpanded=!detailExpanded;
      try{localStorage.setItem('loom-detail-expanded',detailExpanded?'1':'0');}catch(e){}
      applyExpanded();};
    host.append(b);return b;
  };
  mkToggle(sumFoot,'More details ▾');
  mkToggle(detFoot,'Fewer details ▲');
  applyMode();
  const applyExpanded=function(){
    detSect.hidden=!detailExpanded;
    metaSect.hidden=!detailExpanded;
    sumFoot.hidden=detailExpanded;
    /* Wider only while the details field is on screen - see dialog#detail-dialog.wide. */
    dlg.classList.toggle('wide',detailExpanded);
  };
  applyExpanded();

  const act=el('div','actions');
  const save=el('button','btn primary',isNew?'Create':'Save');
  save.onclick=async function(){
    const tags=tg.value.split(',').map(s=>s.trim()).filter(Boolean);
    /* "Make this a TODO" and New TODO only ever revealed the task fields - nothing wrote the tag
       that makes a jot a todo to everything OUTSIDE this dialog. isTodo() counts a bare priority:
       or due: tag, so the overview panel listed it and the button looked like it had worked, while
       every `todo`-tag consumer - the panel header's own tag filter, REST and MCP clients, the
       "open work is todo minus status:done" rule the whole store runs on - could not see it at all.
       Keyed on the explicit opt-in, not on showTask: a jot that is task-ish because someone tagged
       it `bug` or `warning` does not need this dialog editorializing a second action tag onto it,
       and re-adding `todo` to a jot whose owner had just deleted it from the tags box would make
       un-todoing one impossible from here. */
    if(detailForceTodo&&!tags.some(t=>ACTION_TAGS.has(t)))tags.push('todo');
    /* Priority/due ride only on a jot that is still a task - deleting `todo` from the tags box
       and saving makes it a plain jot, not one carrying orphaned task tags. */
    const stillTask=isDone({tags})||tags.some(t=>ACTION_TAGS.has(t));
    if(stillTask&&pr&&pr.value)tags.push('priority:'+pr.value);
    if(stillTask&&dueIn&&dueIn.value)tags.push('due:'+dueIn.value);
    const body={text:f.text.value,name:f.name.value,summary:f.summary.value,
      editor:f.editor.value,
      tags:tags,
      links:lk.value.split(',').map(s=>s.trim()).filter(Boolean)};
    try{
      let r;
      if(isNew){
        r=await api('/jots',{method:'POST',headers:{'Content-Type':'application/json'},
                             body:JSON.stringify(body)});
      }else{
        /* expect_updated is the multi-agent guard: if anything changed since this panel
           loaded, the server answers 409 instead of losing the other write. */
        const exp=sel.updated||sel.id;
        r=await api('/jots/'+sel.id+'?expect_updated='+exp,
          {method:'PATCH',headers:{'Content-Type':'application/json'},
           body:JSON.stringify(body)});
      }
      if(r.warnings&&r.warnings.length)toast(r.warnings[0],'warn');
      /* Says so out loud when the save resolved to what was already stored. Without this the only
         evidence is a history point that never appears, which reads as the log dropping writes. */
      else if(r.no_change)toast('No changes');
      else toast(isNew?'Created':'Saved');
      /* Save closes the dialog - it's the "I'm done with this" action, not a checkpoint to keep
         editing from. Re-open it from the list/panel to keep going. */
      sel=null;
      allTags=(await api('/tags')).tags;await refreshStats();render();
    }catch(e){
      if(e.status===409)
        toast('Conflict — someone else changed this jot. Close and reopen before saving.','err');
      else toast(e.message,'err');
    }
  };
  act.append(save);

  if(!isNew){
    const rel=el('button','btn tiny','Linked');
    let linkedBox=null;
    const showLinked=async function(scroll){
      detailShowLinked=true;
      try{
        const r=await api('/jots/'+sel.id+'/links?depth=2');
        if(linkedBox)linkedBox.remove();
        linkedBox=el('div');W.append(linkedBox);
        linkedBox.append(el('div','sect','Linked — 2 hops, both directions'));
        if(!r.jots.length)linkedBox.append(el('div','empty','Nothing links here.'));
        const g=el('div','cardgrid');
        r.jots.forEach(j=>g.append(jotCard(j,0,[])));
        linkedBox.append(g);
        if(scroll)linkedBox.scrollIntoView({block:'start'});
      }catch(e){toast(e.message,'err');}
    };
    rel.onclick=function(){showLinked(false);};
    /* 'back' (set by popstate) also scrolls the list into view, once; a plain re-render doesn't. */
    if(detailShowLinked)showLinked(detailShowLinked==='back');
    const del=el('button','btn tiny badfill','Delete');
    del.onclick=async function(){
      if(!confirm('Delete this jot permanently? There is no undo.'))return;
      try{await api('/jots/'+sel.id,{method:'DELETE'});toast('Deleted');
        sel=null;
        await refreshStats();render();}
      catch(e){toast(e.message,'err');}
    };
    act.append(rel,del);

    /* type:prompt marks a jot whose body IS a ready-to-paste agent prompt - the triage watcher's
       alert cards (triage-alert-failure/-budget/-needs-input, see persist/Watcher.h and
       packaging/systemd/loom-triage-prompt.txt) are the first thing that writes this, but nothing
       about the button is specific to them. Reuses copyText, not a second clipboard path - see its
       own comment on why that matters (non-secure origin, modal-inert-textarea). */
    if((sel.tags||[]).includes('type:prompt')){
      const cp=el('button','btn tiny','Copy prompt');
      cp.onclick=function(){copyText(sel.text||'',cp);};
      act.append(cp);
    }
  }
  const close=el('button','btn tiny ghost','Close');
  close.onclick=function(){sel=null;render();};
  act.append(close);

  W.append(act);

  P.onkeydown=function(e){
    if((e.metaKey||e.ctrlKey)&&e.key==='Enter'){e.preventDefault();save.click();}
  };

  /* A blank jot exists to be typed into, so the caret starts in the summary box rather than
     making the first action after "+ New Jot" a click into the only field on screen. Only for a
     new one: opening an EXISTING jot is usually a read, and grabbing the caret there would put a
     stray keystroke into a record that was never meant to be edited. renderDetail() re-runs on
     every save/toggle, so this is guarded on the field not already holding focus. */
  if(isNew&&f.summary&&document.activeElement!==f.summary)f.summary.focus();
}

/* ---------- shell ---------- */
/* Each view builds into a detached staging container and only gets swapped into #list once every
   await inside it has resolved - the old approach cleared #list synchronously and repopulated it
   across several awaited fetches, so the panel sat visibly blank for the round trip every time
   (glaringly so on the 15s dashboard auto-refresh). One atomic swap means there's never a blank
   frame; scroll position is kept only when the view didn't change, since jumping to the same
   scroll offset after switching views would be its own kind of glitch. */
)HTML"
#include "web/SynapseDevices.h"
#include "web/SynapseMap.h"
#include "web/Agents.h"
R"HTML(
let lastRenderedView=null,renderID=0;
async function render(){
  const request=++renderID;
  if(stopAgents){stopAgents();stopAgents=null;}
  /* Here rather than in drawNav(): the topbar's own input switches views without going through
     the nav buttons, and render() is the one call every view change funnels into. */
  syncDoneOpt();
  const D=el('div');
  if(view==='todos')await viewTodos(D);
  else if(view==='dashboard')await viewDashboard(D);
  else if(view==='agents')viewAgents(D);
  else if(view==='search')await viewSearch(D);
  else if(view==='tags')await viewTags(D);
  else if(view==='history')await viewHistory(D);
  else if(view==='activity')await viewActivity(D);
  else await viewHealth(D);
  if(request!==renderID)return;
  const L=$('#list');
  const keepScroll=(view===lastRenderedView);
  const top=L.scrollTop;
  /* Every view lands inside the capped, centered column - done here rather than in each view so
     a new view can't forget to do it and quietly stretch to 2560px. */
  const wrap=el('div','contentwrap');
  wrap.append(...D.childNodes);
  L.replaceChildren(wrap);
  L.scrollTop=keepScroll?top:0;
  lastRenderedView=view;
  const af=L.querySelector('[data-autofocus]');
  if(af){af.focus();if(af.setSelectionRange)af.setSelectionRange(af.value.length,af.value.length);}
  renderDetail();
}

(function(){
  /* Always an explicit choice now, not "follow the OS, unless overridden" - that's what made the
     default and the darkest explicit palette collapse into near-duplicates. First visit still
     picks a sane starting side (light vs dark) from the OS, but from then on it's just whatever
     was last picked - one of the named values in #palette-select, and an unknown one stored by an
     palette that no longer exists (Earth, Synthwave, Sorbet were removed) falls back to the OS
     default rather than leaving the select blank over an unstyled page. */
  const KEY='loom-palette';let saved=null;try{saved=localStorage.getItem(KEY);}catch(e){}
  const sel=$('#palette-select');
  if(saved&&![...sel.options].some(o=>o.value===saved))saved=null;
  const initial=saved||(matchMedia('(prefers-color-scheme:dark)').matches?'obsidian':'slate');
  document.documentElement.setAttribute('data-palette',initial);
  sel.value=initial;
  sel.addEventListener('change',()=>{
    const v=sel.value;
    document.documentElement.setAttribute('data-palette',v);
    try{localStorage.setItem(KEY,v);}catch(e){}
  });
})();

/* ---------- access list ----------
   The dialog edits a LOCAL COPY and sends the whole list on Save. Nothing here mutates the running
   list a rule at a time: a half-applied allow list is a security control nobody can reason about,
   and it is also the state you would be left in if the page failed between two of the requests.

   THE SERVER OWNS THE LOCKOUT RULES, not this page. The dashboard offers "Add this address" and
   marks whichever rule covers you, but the refusal to apply a list that excludes you comes back
   from PUT /acl - so curl gets the same protection, and a future front end cannot forget it. The
   Force button below is how you overrule it, and it is deliberately not the primary action. */
const ACL_LOCKED='<path d="M8 1.6 2.6 3.9v3.7c0 3.1 2.2 6 5.4 6.8 3.2-.8 5.4-3.7 5.4-6.8V3.9Z"/>'+
                 '<path d="M6.3 7.6V6.4a1.7 1.7 0 0 1 3.4 0v1.2"/>'+
                 '<rect x="5.6" y="7.6" width="4.8" height="3.6" rx="0.8"/>';
const ACL_OPEN  ='<path d="M8 1.6 2.6 3.9v3.7c0 3.1 2.2 6 5.4 6.8 3.2-.8 5.4-3.7 5.4-6.8V3.9Z"/>'+
                 '<path d="M6.3 7.6V6.4a1.7 1.7 0 0 1 3.3-.4"/>'+
                 '<rect x="5.6" y="7.6" width="4.8" height="3.6" rx="0.8"/>';
let aclNow={enabled:false,entries:[],caller:'',caller_is_loopback:false};
let aclDraft={enabled:false,entries:[]};

/* Reflects the LIVE list, not the draft - the rail has to keep telling the truth while the dialog
   is open with unsaved changes in it. */
function drawShield(){
  const b=$('#acl-btn'),i=$('#acl-icon');
  if(!b)return;
  b.classList.toggle('on',!!aclNow.enabled);
  i.innerHTML=aclNow.enabled?ACL_LOCKED:ACL_OPEN;
  b.title=aclNow.enabled
    ?('Access list on - '+aclNow.entries.length+' rule'+(aclNow.entries.length===1?'':'s'))
    :'Access list off - Loom answers any address';
}

async function refreshAcl(){
  try{aclNow=await api('/acl');}catch(e){/* an unreachable server is already said by the dot */}
  drawShield();
}

function aclCovers(rule,caller){
  /* Deliberately NOT a reimplementation of the server's matcher - that would be a second parser to
     keep in step with the first. This only has to decide whether to draw a badge, so it answers the
     two cases a person actually types and says nothing about the rest. */
  if(!caller)return false;
  if(rule===caller)return true;
  const m=/^(\d+\.\d+\.\d+)\.\d+\/24$/.exec(rule);
  if(m)return caller.replace(/^::ffff:/,'').startsWith(m[1]+'.');
  return false;
}

function renderAclRules(){
  const R=$('#acl-rules');R.innerHTML='';
  const caller=(aclDraft.entries.length?aclNow.caller:aclNow.caller)||'';
  if(!aclDraft.entries.length){
    R.append(el('div','aclempty','No addresses listed. Add one before turning the list on.'));
  }
  aclDraft.entries.forEach(function(e,i){
    const mine=aclCovers(e.rule,caller);
    const row=el('div','aclrule'+(mine?' self':''));
    row.append(el('span','r',e.rule));
    if(mine)row.append(el('span','me','you'));
    row.append(el('span','n',e.note||''));
    const x=el('button',null,'×');
    x.title='Remove';
    x.onclick=function(){aclDraft.entries.splice(i,1);renderAclRules();};
    row.append(x);
    R.append(row);
  });
  $('#acl-count').textContent=aclDraft.entries.length+' rule'+
    (aclDraft.entries.length===1?'':'s');
}

function aclAdd(sRule,sNote){
  const r=(sRule||'').trim();
  if(!r)return;
  if(aclDraft.entries.some(e=>e.rule===r)){toast('already listed','warn');return;}
  aclDraft.entries.push({rule:r,note:(sNote||'').trim()});
  renderAclRules();
}

async function openAcl(){
  try{aclNow=await api('/acl');}
  catch(e){toast('could not read the access list: '+e.message,'bad');return;}
  aclDraft={enabled:!!aclNow.enabled,entries:(aclNow.entries||[]).map(e=>({rule:e.rule,note:e.note||''}))};
  $('#acl-enabled').checked=aclDraft.enabled;
  $('#acl-caller').textContent=aclNow.caller+(aclNow.caller_is_loopback?' (this machine)':'');
  /* Loopback is always allowed, so offering to add it would list a rule that changes nothing. */
  $('#acl-addme').style.display=aclNow.caller_is_loopback?'none':'';
  $('#acl-err').innerHTML='';
  $('#acl-input').value='';$('#acl-note').value='';
  renderAclRules();
  drawShield();
  $('#acl-dialog').showModal();
}

async function saveAcl(bForce){
  $('#acl-err').innerHTML='';
  const body={enabled:$('#acl-enabled').checked,entries:aclDraft.entries};
  try{
    await api('/acl'+(bForce?'?force=1':''),
              {method:'PUT',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});
    $('#acl-dialog').close();
    await refreshAcl();
    toast(aclNow.enabled?'access list on - '+aclNow.entries.length+' rule'+
          (aclNow.entries.length===1?'':'s'):'access list off');
  }catch(e){
    const box=el('div','aclerr');
    box.append(el('div',null,e.message));
    /* Only a refusal the server says is overridable gets an override button. A 500 does not. */
    if(e.status===403||e.status===400){
      const row=el('div','row');
      const f=el('button','btn tiny danger','Apply anyway');
      f.onclick=function(){saveAcl(true);};
      const c=el('button','btn tiny ghost','Back');
      c.onclick=function(){$('#acl-err').innerHTML='';};
      row.append(f);row.append(c);box.append(row);
    }
    $('#acl-err').innerHTML='';$('#acl-err').append(box);
  }
}

$('#acl-btn').addEventListener('click',openAcl);
$('#acl-cancel').addEventListener('click',()=>$('#acl-dialog').close());
$('#acl-save').addEventListener('click',()=>saveAcl(false));
$('#acl-add').addEventListener('click',function(){
  aclAdd($('#acl-input').value,$('#acl-note').value);
  $('#acl-input').value='';$('#acl-note').value='';$('#acl-input').focus();
});
$('#acl-input').addEventListener('keydown',function(e){
  if(e.key==='Enter'){e.preventDefault();$('#acl-add').click();}
});
$('#acl-addme').addEventListener('click',function(){
  aclAdd(aclNow.caller,'this machine');
});
$('#acl-dialog').addEventListener('click',function(e){if(e.target===this)this.close();});

/* Same shape as the ACL editor above (openAcl/renderAclRules/saveAcl): a draft array edited in
   the dialog, saved whole with PUT on Save. No "am I locking myself out" guard here - unlike the
   access list, a bad watch-list entry just never shows anything pending, which is a much smaller
   way to be wrong. */
let watchDraft=[];

function renderWatchRules(){
  const R=$('#watch-rules');R.innerHTML='';
  if(!watchDraft.length){
    R.append(el('div','aclempty','Nothing watched yet.'));
  }
  watchDraft.forEach(function(sPath,i){
    const row=el('div','aclrule');
    row.append(el('span','r',sPath));
    // Copy the path so it can be opened by hand (a terminal, a file manager) - the durable place
    // for this, unlike the Needs Attention card where a file's row only exists while it's pending.
    const c=el('button','copy','Copy');
    c.type='button';c.title='Copy this path';
    c.onclick=function(){copyText(sPath,c);};
    row.append(c);
    const x=el('button',null,'×');
    x.title='Remove';
    x.onclick=function(){watchDraft.splice(i,1);renderWatchRules();};
    row.append(x);
    R.append(row);
  });
}

function watchAdd(sPath){
  const p=(sPath||'').trim();
  if(!p)return;
  if(watchDraft.includes(p)){toast('already listed','warn');return;}
  watchDraft.push(p);
  renderWatchRules();
}

async function openWatch(){
  try{
    const cur=await api('/watch');
    watchDraft=(cur.paths||[]).slice();
  }catch(e){toast('could not read the watch list: '+e.message,'bad');return;}
  $('#watch-err').innerHTML='';
  $('#watch-input').value='';
  renderWatchRules();
  $('#watch-dialog').showModal();
}

async function saveWatch(){
  $('#watch-err').innerHTML='';
  try{
    await api('/watch',{method:'PUT',headers:{'Content-Type':'application/json'},
      body:JSON.stringify({paths:watchDraft})});
    $('#watch-dialog').close();
    if(view==='dashboard'||view==='todos')render();
  }catch(e){
    const box=el('div','aclerr');box.append(el('div',null,e.message));
    $('#watch-err').innerHTML='';$('#watch-err').append(box);
  }
}

$('#watch-btn').addEventListener('click',openWatch);
$('#watch-cancel').addEventListener('click',()=>$('#watch-dialog').close());
$('#watch-save').addEventListener('click',saveWatch);
$('#watch-add').addEventListener('click',function(){
  watchAdd($('#watch-input').value);
  $('#watch-input').value='';$('#watch-input').focus();
});
$('#watch-input').addEventListener('keydown',function(e){
  if(e.key==='Enter'){e.preventDefault();$('#watch-add').click();}
});
$('#watch-dialog').addEventListener('click',function(e){if(e.target===this)this.close();});

/* dialog#about IS its own scroll container, and a <dialog> keeps whatever scroll offset it had
   when it was closed. Reset it after showModal() so a reopen starts at the top - the autofocus in
   the markup stops the browser scrolling it down in the first place, this keeps a reopen honest. */
$('#about-btn').addEventListener('click',function(){
  const d=$('#about');d.showModal();d.scrollTop=0;
});
$('#about-close').addEventListener('click',()=>$('#about').close());
$('#about').addEventListener('click',function(e){if(e.target===this)this.close();});

/* Both open the same new-jot editor - a TODO is just a jot with task fields showing. New TODO
   pre-arms detailOpenedKey/detailForceTodo the way clicking "Make this a TODO" inside the dialog
   does, so those fields are already open on first paint instead of a second click to reveal them.
   Each states the TODO mode it wants rather than leaving it to renderDetail's reset, because that
   reset fires on a change of KEY and every new jot has the same one ('__new'). New TODO followed
   by New jot is therefore not a change of key, and the plain jot used to inherit TODO mode -
   visibly, as priority/due controls with no "Make this a TODO" button, and since the save handler
   learned to write the tag, as a `todo` on a jot nobody asked to be one.
   Neither touches detailExpanded: that one is the remembered preference, not a per-open mode. */
$('#new-jot-btn').addEventListener('click',function(){
  sel={__new:true};
  detailForceTodo=false;detailOpenedKey='__new';
  render();
});
$('#new-todo-btn').addEventListener('click',function(){
  sel={__new:true};
  detailForceTodo=true;detailOpenedKey='__new';
  render();
});

/* COPIES STRAIGHT OUT rather than opening the dialog first. The dialog existed to show you the
   prompt so you could press Copy in it - a modal in front of the only thing anyone wanted from it.
   The button flips to "Copied" for a beat (see copyText) and that is the whole interaction.
   THE DIALOG IS STILL REACHABLE, as the blocked-copy fallback, and that is not a theoretical path:
   this page is normally served over plain http on a LAN address, which is NOT a secure context, so
   navigator.clipboard is undefined and the execCommand branch is doing the real work. If that is
   blocked too the text has to be on screen to be selected by hand, which is what the dialog is. */
$('#agent-btn').addEventListener('click',function(){
  const btn=this;
  copyText(agentPrompt(),btn,function(){
    $('#agent-prompt-text').textContent=agentPrompt();
    $('#agent-dialog').showModal();
  });
});
$('#agent-close').addEventListener('click',()=>$('#agent-dialog').close());
$('#agent-dialog').addEventListener('click',function(e){if(e.target===this)this.close();});

/* opened from the "Needs attention" card (see viewDashboard/openAttention) rather than a static
   header button, since its content is a specific batch of jots, not a fixed brief. */
$('#attention-close').addEventListener('click',()=>$('#attention-dialog').close());
$('#attention-dialog').addEventListener('click',function(e){if(e.target===this)this.close();});
$('#attention-dialog').addEventListener('close',function(){if(view==='dashboard')render();});

/* Esc and the backdrop both fire the dialog's native close - sel has to fall back in step so a
   later render() doesn't reopen it. The X button and in-panel Close button just call render()
   after clearing sel; this covers the two paths that don't. */
$('#detail-close-x').addEventListener('click',()=>$('#detail-dialog').close());
/* A backdrop click only counts if the press started there too: dragging a textarea's resize grip
   (or a text selection) out past the dialog edge releases on the backdrop, and the click that
   follows lands on the dialog itself. */
let detailDownOnBackdrop=false;
$('#detail-dialog').addEventListener('pointerdown',function(e){detailDownOnBackdrop=e.target===this;});
$('#detail-dialog').addEventListener('click',function(e){if(e.target===this&&detailDownOnBackdrop)this.close();});
$('#detail-dialog').addEventListener('close',function(){
  if(detailTrail.length){trailUnwind=true;history.go(-detailTrail.length);detailTrail=[];}
  detailShowLinked=false;
  if(sel){sel=null;render();}
});
/* Back while a trail exists reopens the previous jot. popstate can't be cancelled, so declining
   the unsaved-changes prompt re-pushes the entry that Back just consumed. */
window.addEventListener('popstate',async function(){
  if(trailUnwind){trailUnwind=false;return;}
  if(!detailTrail.length||!sel)return;
  if(detailDirty()&&!confirm('Discard unsaved changes and go back?')){
    history.pushState({loomTrail:detailTrail.length},'');return;
  }
  const prev=detailTrail.pop();
  try{sel=await api('/jots/'+prev.id);detailShowLinked=prev.linked&&'back';render();}
  catch(e){toast(e.status===404?'That jot is gone':e.message,'err');}
});
$('#agent-copy').addEventListener('click',function(){copyText(agentPrompt(),$('#agent-copy'));});

/* ---------- reminder notifications ----------
   Runs independently of whatever view is on screen - a reminder due while you're in Search
   should still fire. Two events per due TODO: "upcoming" (UPCOMING_LEAD_MS before) and "due now"
   (once the time passes), each fired at most once per due VALUE (loom-notified remembers which
   due timestamp it already fired for, so editing the due date re-arms it instead of staying
   silent, but a page reload doesn't re-fire the same one). Snoozing a jot reschedules its `due`
   tag to later, nothing more - that alone changes dueMs and naturally re-arms both events at the
   new time, so there's no separate suppression state to check here. */
const UPCOMING_LEAD_MS=15*60000;
const NOTIF_KEY='loom-notified';
const fmtLocal=d=>d.toLocaleString(undefined,
  {month:'short',day:'numeric',hour:'2-digit',minute:'2-digit'});
function loadNotified(){try{return JSON.parse(localStorage.getItem(NOTIF_KEY)||'{}');}catch(e){return{};}}
function saveNotified(m){try{localStorage.setItem(NOTIF_KEY,JSON.stringify(m));}catch(e){}}
function fireReminder(title,body,j,tag){
  try{
    const n=new Notification(title,{body:body,tag:tag,icon:location.origin+'/icon.png'});
    n.onclick=function(){
      window.focus();
      (async function(){try{sel=await api('/jots/'+j.id);renderDetail();}catch(e){}})();
      n.close();
    };
  }catch(e){/* Notification can throw in odd embed contexts - a missed reminder beats a crash */}
}
async function checkReminders(){
  if(!('Notification' in window)||Notification.permission!=='granted')return;
  let jots;
  try{jots=(await api('/jots?order=newest&limit=200&brief=1')).jots;}catch(e){return;}
  const notified=loadNotified(),now=Date.now();let changed=false;
  jots.forEach(function(j){
    if(isDone(j))return;
    const due=dueOf(j);if(!due)return;
    const dueMs=due.getTime(),key=String(j.id),rec=notified[key]||{};
    const label=j.name||j.summary||j.snippet||'Reminder';
    if(now>=dueMs-UPCOMING_LEAD_MS&&now<dueMs&&rec.upcomingFor!==dueMs){
      fireReminder('Upcoming: '+label,dueLabel(due)+' — '+fmtLocal(due),j,'loom-upcoming-'+key);
      rec.upcomingFor=dueMs;notified[key]=rec;changed=true;
    }
    if(now>=dueMs&&rec.dueFor!==dueMs){
      fireReminder('Due now: '+label,'Was due '+fmtLocal(due),j,'loom-due-'+key);
      rec.dueFor=dueMs;notified[key]=rec;changed=true;
    }
  });
  if(changed)saveNotified(notified);
}
(function(){
  const btn=$('#notif-btn'),label=$('#notif-label');
  const paint=function(){
    if(!('Notification' in window)){btn.classList.add('off');label.textContent='Unsupported';return;}
    if(Notification.permission==='granted'){btn.classList.add('on');btn.classList.remove('off');
      label.textContent='Reminders on';}
    else if(Notification.permission==='denied'){btn.classList.add('off');
      label.textContent='Reminders blocked';}
    else{btn.classList.remove('on','off');label.textContent='Enable reminders';}
  };
  paint();
  btn.addEventListener('click',async function(){
    if(!('Notification' in window))return;
    if(Notification.permission==='denied'){
      /* Once a browser has recorded "no," a page can never re-prompt for it - only the user can,
         from the browser's own permission UI. Best this button can do is say so, not sit there
         looking clickable with nothing to click. */
      toast('Reminders were blocked in the browser - click the icon in the address bar (or your '+
        'browser\'s site settings) to allow notifications, then reload.','warn');
      return;
    }
    if(Notification.permission!=='default')return;
    try{await Notification.requestPermission();}catch(e){}
    paint();
    if(Notification.permission==='granted')checkReminders();
  });
  setInterval(checkReminders,60000);
  if('Notification' in window&&Notification.permission==='granted')checkReminders();
})();

document.addEventListener('keydown',function(e){
  const typing=/^(INPUT|TEXTAREA|SELECT)$/.test(document.activeElement.tagName);
  if(e.key==='/'&&!typing){e.preventDefault();$('#navsearch-input').focus();}
  if(e.key==='Escape'){
    if(sel){sel=null;render();}
    else if(typing)document.activeElement.blur();
  }
});

(async function(){
  drawNav();
  try{allTags=(await api('/tags')).tags;}catch(e){}
  await refreshStats();
  await refreshAcl();
  await render();
  setInterval(refreshStats,4000);
})();
</script>
</body>
</html>
)HTML";
}
