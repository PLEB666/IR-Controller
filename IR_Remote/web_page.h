#pragma once
// Remote page served at "/". Two layouts, switched at the top (the choice is remembered on the phone):
//   Simple      - On/Off, brightness, all 16 colours and the four effects (default)
//   Full remote - all 24 buttons where they are on the Tween Light remote, same panels and colours
// Auto / Light / Dark theme in the header, like the CO2 monitor's page (also remembered).
// Each button sends the saved button with the same name (not case-sensitive), e.g. "On", "r1",
// "Brightness Up". A button whose name isn't saved is greyed out.
// Plain HTML + JS, no external files (works without internet in AP mode).

static const char INDEX_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="color-scheme" content="light dark">
<title>IR Remote</title>
<script>
// Light or dark before anything is drawn: the saved choice, otherwise the phone's setting
var themeChoice = 'auto';
try { themeChoice = localStorage.getItem('theme') || 'auto'; } catch (e) {}
function applyTheme() {
  var dark = themeChoice === 'dark' || (themeChoice === 'auto' && matchMedia('(prefers-color-scheme: dark)').matches);
  document.documentElement.dataset.theme = dark ? 'dark' : 'light';
}
applyTheme();
</script>
<style>
:root{--bg:#eef0f3;--card:#fff;--fg:#15171c;--muted:#5d6474;--line:#e2e5eb;--key:#eef1f6;--keyline:#dfe3ea;--accent:#1f5bd6;
--segbg:#e1e4e9;--segon:#fff;--off:#1d1f24;--offline:#1d1f24;--swline:#d5d8de;
--rbody:#f6f6f3;--redge:#1e2025;--rpanel:#4b4f55;--rbtn:#fff;--rbtnline:#c9cdd4;--rir:#2b2e35;--rshadow:rgba(20,23,28,.18);color-scheme:light}
:root[data-theme=dark]{--bg:#0f1216;--card:#171b21;--fg:#e6e8eb;--muted:#9aa2ad;--line:#2a3039;--key:#222831;--keyline:#2f3640;--accent:#4b93ea;
--segbg:#1d2229;--segon:#2a3039;--off:#07090b;--offline:#3a414c;--swline:#3a414c;
--rbody:#1c2026;--redge:#2a3039;--rpanel:#111418;--rbtn:#e6e8eb;--rbtnline:#e6e8eb;--rir:#07090b;--rshadow:rgba(0,0,0,.5);color-scheme:dark}
*{box-sizing:border-box}
html{-webkit-text-size-adjust:100%}
body{margin:0;background:var(--bg);color:var(--fg);font:16px/1.4 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
main{max-width:480px;margin:0 auto;padding:16px;display:flex;flex-direction:column;gap:14px}
header{display:flex;align-items:center;justify-content:space-between;gap:12px;padding-top:4px}
h1{margin:0;font-size:22px;letter-spacing:-.01em}
button{font:inherit;color:inherit;cursor:pointer;touch-action:manipulation;-webkit-tap-highlight-color:transparent;transition:transform .08s}
button:active{transform:scale(.95)}
button:disabled{opacity:.35;cursor:default;transform:none}
button:focus-visible{outline:3px solid var(--accent);outline-offset:2px}
svg{fill:none;stroke:currentColor;stroke-width:1.9;stroke-linecap:round;stroke-linejoin:round;flex:none}
[hidden]{display:none!important}

/* Auto / Light / Dark, as on the CO2 monitor's page */
.theme{display:inline-flex;background:var(--bg);border:1px solid var(--line);border-radius:10px;padding:2px;gap:2px}
.theme button{height:34px;padding:0 10px;border:0;border-radius:8px;background:none;color:var(--muted);font-size:13px;font-weight:600}
.theme button[aria-pressed=true]{background:var(--card);color:var(--fg);box-shadow:0 0 0 1px var(--line)}

.seg{display:grid;grid-template-columns:1fr 1fr;gap:4px;padding:4px;background:var(--segbg);border-radius:12px}
.seg button{height:40px;border:0;border-radius:9px;background:transparent;color:var(--muted);font-size:14px;font-weight:600}
.seg button[aria-pressed=true]{background:var(--segon);color:var(--fg);box-shadow:0 1px 3px rgba(20,23,28,.14)}
.view{display:flex;flex-direction:column;gap:14px}

/* Simple */
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:14px}
h2{margin:0 0 10px;font-size:12px;font-weight:700;letter-spacing:.07em;text-transform:uppercase;color:var(--muted)}
.last{display:flex;align-items:center;gap:12px;padding:12px 14px}
.last i{width:34px;height:34px;border-radius:10px;border:1px solid var(--swline);background:var(--key);flex:none}
.last small{display:block;font-size:12px;color:var(--muted)}
.last b{font-size:16px;font-weight:600}
.g2,.g3,.g4{display:grid;gap:8px}
.g2{grid-template-columns:1fr 1fr;gap:10px}
.g3{grid-template-columns:repeat(3,1fr)}
.g4{grid-template-columns:repeat(4,1fr)}
.k{height:52px;border-radius:12px;border:1px solid var(--keyline);background:var(--key);font-size:15px;font-weight:600;display:flex;align-items:center;justify-content:center;gap:8px;padding:0}
.k svg{width:20px;height:20px}
.k.off{background:var(--off);border-color:var(--offline);color:#fff;font-size:16px}
.k.on{background:#d32f27;border-color:#d32f27;color:#fff;font-size:16px}
.k.fx{height:66px;flex-direction:column;gap:5px;font-size:13px}
.k.fx svg{width:22px;height:22px}
.c{height:52px;border-radius:12px;border:0;background:var(--c);color:var(--t,#fff);font-size:14px;font-weight:600;display:flex;align-items:flex-end;padding:0 10px 8px}
.c.s{height:44px}
.c.w{width:100%;margin-top:8px;height:46px;border:1px solid var(--swline);padding-bottom:7px}
#simple .sel{box-shadow:0 0 0 2px var(--card),0 0 0 4px var(--accent)}

/* Full remote: the Tween Light remote - same places, panels and colours as the original.
   4 columns x 6 rows; the dark panels (.pn) sit behind the buttons in the same grid:
   brightness | OFF ON, then an L-shaped colour panel (R G B W, and the 12 shades below R G B).
   FLASH..SMOOTH sit on the white body under W. */
.rv{align-items:center;padding-top:8px}
.status{margin:0;display:flex;align-items:center;gap:8px;font-size:15px;min-height:24px}
.status i{width:14px;height:14px;border-radius:50%;border:1px solid var(--swline);background:transparent}
.rc{--b:clamp(40px,calc((100vw - 146px) / 4),54px);background:var(--rbody);border:9px solid var(--redge);border-radius:34px;padding:16px 26px 26px;box-shadow:0 18px 40px var(--rshadow);display:flex;flex-direction:column;gap:14px}
.ir{align-self:center;width:46px;height:8px;border-radius:4px;background:var(--rir);transition:background .1s,box-shadow .1s}
.ir.lit{background:#ff5a4a;box-shadow:0 0 14px 4px rgba(255,90,74,.7)}
.rg{position:relative;display:grid;grid-template-columns:repeat(4,var(--b));grid-auto-rows:var(--b);gap:12px;padding:4px;--gap:var(--rpanel);--ring:#fff}
.pn{position:absolute;inset:-4px;background:var(--rpanel);border-radius:calc(var(--b) * .3)}
.p1{grid-area:1/1/2/3}.p2{grid-area:1/3/2/5}.p3{grid-area:2/1/3/5}.p4{grid-area:2/1/7/4}
.p4::after{content:"";position:absolute;left:100%;top:calc(var(--b) + 8px);width:12px;height:12px;background:radial-gradient(circle at 100% 100%,transparent 11.5px,var(--rpanel) 12px)}
.r{position:relative;width:var(--b);height:var(--b);border-radius:50%;border:0;padding:0;background:var(--c);color:var(--t,#fff);font-size:calc(var(--b) * .35);font-weight:700;display:flex;align-items:center;justify-content:center;flex:none}
.r.txt{font-size:calc(var(--b) * .3);font-weight:800;letter-spacing:.02em}
.r.ob{border:1px solid var(--offline)}
.r.m{font-size:max(8px,calc(var(--b) * .19));letter-spacing:-.02em;--t:#15171c;--gap:var(--rbody);--ring:var(--accent)}
.r.wb{border:1px solid #c9cdd4}
.r.br{background:var(--rbtn);border:1px solid var(--rbtnline);color:#15171c}
.r.br svg{width:calc(var(--b) * .62);height:calc(var(--b) * .62);stroke-width:1.7}
.rc .sel{box-shadow:0 0 0 3px var(--gap),0 0 0 5px var(--ring)}

#toast{position:fixed;left:50%;bottom:18px;transform:translateX(-50%);background:var(--fg);color:var(--bg);padding:8px 14px;border-radius:9px;font-size:14px;opacity:0;transition:opacity .2s;pointer-events:none;max-width:90vw}
</style>
</head>
<body>
<main>
<header>
<h1>IR Remote</h1>
<div class="theme" id="theme" role="group" aria-label="Colour theme">
<button type="button" data-v="auto">Auto</button><button type="button" data-v="light">Light</button><button type="button" data-v="dark">Dark</button>
</div>
</header>

<div class="seg" role="group" aria-label="Layout">
<button type="button" id="vSimple" aria-pressed="true">Simple</button>
<button type="button" id="vRemote" aria-pressed="false">Full remote</button>
</div>

<div id="simple" class="view">
<div class="card last" aria-live="polite"><i id="lastDot"></i><div><small>Last sent</small><b id="lastName">Nothing yet</b></div></div>

<section class="card">
<h2>Power &amp; brightness</h2>
<div class="g2">
<button type="button" class="k off" data-n="Off"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 3v8M6.3 6.3a8 8 0 1 0 11.4 0"/></svg>Off</button>
<button type="button" class="k on" data-n="On"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 3v8M6.3 6.3a8 8 0 1 0 11.4 0"/></svg>On</button>
<button type="button" class="k" data-n="Brightness Down"><svg viewBox="0 0 24 24" aria-hidden="true"><circle cx="12" cy="12" r="3.5"/><path d="M12 5v1M12 18v1M5 12h1M18 12h1M7 7l.7.7M16.3 16.3l.7.7M7 17l.7-.7M16.3 7.7l.7-.7"/></svg>Dimmer</button>
<button type="button" class="k" data-n="Brightness Up"><svg viewBox="0 0 24 24" aria-hidden="true"><circle cx="12" cy="12" r="4"/><path d="M12 2v2.5M12 19.5V22M2 12h2.5M19.5 12H22M4.9 4.9l1.8 1.8M17.3 17.3l1.8 1.8M4.9 19.1l1.8-1.8M17.3 6.7l1.8-1.8"/></svg>Brighter</button>
</div>
</section>

<section class="card">
<h2>Colors</h2>
<div class="g3">
<button type="button" class="c" data-n="Red" style="--c:#d32f27">Red</button>
<button type="button" class="c" data-n="Green" style="--c:#23893f">Green</button>
<button type="button" class="c" data-n="Blue" style="--c:#1f4aa8">Blue</button>
<button type="button" class="c s" data-n="r1" aria-label="r1, red-orange" style="--c:#ef4b1d"></button>
<button type="button" class="c s" data-n="g1" aria-label="g1, green" style="--c:#2ea044"></button>
<button type="button" class="c s" data-n="b1" aria-label="b1, blue" style="--c:#2366cc"></button>
<button type="button" class="c s" data-n="r2" aria-label="r2, orange" style="--c:#f6721f"></button>
<button type="button" class="c s" data-n="g2" aria-label="g2, turquoise" style="--c:#27b6c6"></button>
<button type="button" class="c s" data-n="b2" aria-label="b2, purple" style="--c:#75307c"></button>
<button type="button" class="c s" data-n="r3" aria-label="r3, light orange" style="--c:#f8a127"></button>
<button type="button" class="c s" data-n="g3" aria-label="g3, teal blue" style="--c:#1690ae"></button>
<button type="button" class="c s" data-n="b3" aria-label="b3, magenta" style="--c:#b2398f"></button>
<button type="button" class="c s" data-n="r4" aria-label="r4, yellow" style="--c:#f5d02a"></button>
<button type="button" class="c s" data-n="g4" aria-label="g4, dark teal" style="--c:#0f6870"></button>
<button type="button" class="c s" data-n="b4" aria-label="b4, pink" style="--c:#ec5c9b"></button>
</div>
<button type="button" class="c w" data-n="White" style="--c:#fff;--t:#15171c">White</button>
</section>

<section class="card">
<h2>Effects</h2>
<div class="g4">
<button type="button" class="k fx" data-n="Flash"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M13 2L4.5 13.5H11L10 22l8.5-11.5H12L13 2z"/></svg>Flash</button>
<button type="button" class="k fx" data-n="Strobe"><svg viewBox="0 0 24 24" aria-hidden="true"><circle cx="12" cy="12" r="2.5"/><path d="M12 3v3M12 18v3M3 12h3M18 12h3M5.6 5.6l2.1 2.1M16.3 16.3l2.1 2.1M5.6 18.4l2.1-2.1M16.3 7.7l2.1-2.1"/></svg>Strobe</button>
<button type="button" class="k fx" data-n="Fade"><svg viewBox="0 0 24 24" aria-hidden="true"><circle cx="12" cy="12" r="8"/><path d="M12 4a8 8 0 0 0 0 16z" fill="currentColor"/></svg>Fade</button>
<button type="button" class="k fx" data-n="Smooth"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M3 9c2.5-3.5 5.5-3.5 8 0s5.5 3.5 8 0M3 15c2.5-3.5 5.5-3.5 8 0s5.5 3.5 8 0"/></svg>Smooth</button>
</div>
</section>
</div>

<div id="remote" class="view rv" hidden>
<p class="status" aria-live="polite"><i id="dot"></i><span id="status">Tap a button to send it</span></p>
<div class="rc">
<div class="ir" id="ir"></div>
<div class="rg">
<i class="pn p1"></i><i class="pn p2"></i><i class="pn p3"></i><i class="pn p4"></i>
<button type="button" class="r br" data-n="Brightness Up" aria-label="Brightness up"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M9 5.4l3-2.6 3 2.6"/><circle cx="12" cy="14.5" r="3.2"/><path d="M12 8v1.5M12 19.5v1.6M5.4 14.5H7M17 14.5h1.6M7.4 9.9l1.1 1.1M15.5 18l1.1 1.1M7.4 19.1l1.1-1.1M15.5 11l1.1-1.1"/></svg></button>
<button type="button" class="r br" data-n="Brightness Down" aria-label="Brightness down"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M9 18.6l3 2.6 3-2.6"/><circle cx="12" cy="9.5" r="3.2"/><path d="M12 2.9v1.6M12 14.5V16M5.4 9.5H7M17 9.5h1.6M7.4 4.9L8.5 6M15.5 13l1.1 1.1M7.4 14.1L8.5 13M15.5 6l1.1-1.1"/></svg></button>
<button type="button" class="r txt ob" data-n="Off" aria-label="Off" style="--c:var(--off)">OFF</button>
<button type="button" class="r txt" data-n="On" aria-label="On" style="--c:#d32f27">ON</button>
<button type="button" class="r" data-n="Red" aria-label="Red" style="--c:#d32f27;--t:#15171c">R</button>
<button type="button" class="r" data-n="Green" aria-label="Green" style="--c:#23893f;--t:#15171c">G</button>
<button type="button" class="r" data-n="Blue" aria-label="Blue" style="--c:#1f4aa8;--t:#15171c">B</button>
<button type="button" class="r wb" data-n="White" aria-label="White" style="--c:#fff;--t:#15171c">W</button>
<button type="button" class="r" data-n="r1" aria-label="r1, red-orange" style="--c:#ef4b1d"></button>
<button type="button" class="r" data-n="g1" aria-label="g1, green" style="--c:#2ea044"></button>
<button type="button" class="r" data-n="b1" aria-label="b1, blue" style="--c:#2366cc"></button>
<button type="button" class="r m" data-n="Flash" style="--c:#8d9295">FLASH</button>
<button type="button" class="r" data-n="r2" aria-label="r2, orange" style="--c:#f6721f"></button>
<button type="button" class="r" data-n="g2" aria-label="g2, turquoise" style="--c:#27b6c6"></button>
<button type="button" class="r" data-n="b2" aria-label="b2, purple" style="--c:#75307c"></button>
<button type="button" class="r m" data-n="Strobe" style="--c:#8d9295">STROBE</button>
<button type="button" class="r" data-n="r3" aria-label="r3, light orange" style="--c:#f8a127"></button>
<button type="button" class="r" data-n="g3" aria-label="g3, teal blue" style="--c:#1690ae"></button>
<button type="button" class="r" data-n="b3" aria-label="b3, magenta" style="--c:#b2398f"></button>
<button type="button" class="r m" data-n="Fade" style="--c:#8d9295">FADE</button>
<button type="button" class="r" data-n="r4" aria-label="r4, yellow" style="--c:#f5d02a"></button>
<button type="button" class="r" data-n="g4" aria-label="g4, dark teal" style="--c:#0f6870"></button>
<button type="button" class="r" data-n="b4" aria-label="b4, pink" style="--c:#ec5c9b"></button>
<button type="button" class="r m" data-n="Smooth" style="--c:#8d9295">SMOOTH</button>
</div>
</div>
</main>
<div id="toast" role="status"></div>
<script>
const $ = id => document.getElementById(id);
const keys = [...document.querySelectorAll('[data-n]')];
const DOT = {'off': '#1d1f24', 'on': '#d32f27', 'brightness up': '#fff', 'brightness down': '#fff'};
let ids = new Map(), irTimer = 0;

function toast(msg) {
  const t = $('toast'); t.textContent = msg; t.style.opacity = 1;
  clearTimeout(toast.h); toast.h = setTimeout(() => t.style.opacity = 0, 2500);
}

function setView(v) {
  const remote = v === 'remote';
  $('simple').hidden = remote; $('remote').hidden = !remote;
  $('vSimple').setAttribute('aria-pressed', !remote);
  $('vRemote').setAttribute('aria-pressed', remote);
  try { localStorage.setItem('view', remote ? 'remote' : 'simple'); } catch (e) {}
}

const showTheme = () => document.querySelectorAll('#theme button').forEach(b => b.setAttribute('aria-pressed', b.dataset.v === themeChoice));
document.querySelectorAll('#theme button').forEach(b => b.onclick = () => {
  themeChoice = b.dataset.v;
  try { localStorage.setItem('theme', themeChoice); } catch (e) {}
  applyTheme();
  showTheme();
});
matchMedia('(prefers-color-scheme: dark)').addEventListener('change', applyTheme);

// Button names and numbers from the ESP32; buttons with no saved code are greyed out
async function load() {
  try {
    const r = await fetch('/api/state', {cache: 'no-store'});
    const s = await r.json();
    ids = new Map();
    for (const b of s.buttons) { const n = b.name.toLowerCase(); if (!ids.has(n)) ids.set(n, b.id); }
    for (const k of keys) {
      const saved = ids.has(k.dataset.n.toLowerCase());
      k.disabled = !saved;
      k.title = saved ? k.dataset.n : k.dataset.n + ' (not saved)';
    }
  } catch (e) {}  // no connection: the buttons stay usable and say so when tapped
}

function showSent(k) {
  const n = k.dataset.n, c = k.style.getPropertyValue('--c') || DOT[n.toLowerCase()] || '#5b5f67';
  const dot = c.indexOf('var(') === 0 ? DOT[n.toLowerCase()] : c;
  $('lastName').textContent = n; $('lastDot').style.background = dot;
  $('status').textContent = 'Sent “' + n + '”'; $('dot').style.background = dot;
  for (const x of keys) x.classList.toggle('sel', x.dataset.n === n);
  const ir = $('ir'); ir.classList.add('lit');
  clearTimeout(irTimer); irTimer = setTimeout(() => ir.classList.remove('lit'), 260);
}

async function send(k) {
  if (!ids.size) await load();
  const id = ids.get(k.dataset.n.toLowerCase());
  if (id === undefined) { toast(ids.size ? '“' + k.dataset.n + '” is not saved' : 'No connection to the IR remote'); return; }
  try {
    const r = await fetch('/api/send?id=' + id, {method: 'POST'});
    let j = {};
    try { j = await r.json(); } catch (e) {}
    if (!r.ok || !j.ok) throw new Error(j.msg || 'Request failed (' + r.status + ')');
    showSent(k);
  } catch (e) {
    toast(e instanceof TypeError ? 'No connection to the IR remote' : e.message);
    load();  // the saved buttons may have changed
  }
}

document.addEventListener('click', e => {
  const k = e.target.closest('[data-n]');
  if (k && !k.disabled) send(k);
});
$('vSimple').onclick = () => setView('simple');
$('vRemote').onclick = () => setView('remote');
document.addEventListener('visibilitychange', () => { if (!document.hidden) load(); });

let view = 'simple';
try { view = localStorage.getItem('view') || 'simple'; } catch (e) {}
setView(view);
showTheme();
load();
</script>
</body>
</html>
)HTML";
