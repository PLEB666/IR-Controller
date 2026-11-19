#pragma once
// Tools page served at "/tools" (no link to it from the remote page): all saved buttons with
// Edit/delete, learn a new button, send a NEC code by hand, and the log.
// Plain HTML + JS, no external files (works without internet in AP mode).

static const char TOOLS_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>IR Remote tools</title>
<style>
:root{--bg:#f3f4f7;--card:#fff;--fg:#1c2230;--muted:#687083;--line:#e2e5eb;--key:#eef1f6;--accent:#2f6fec;--accent-fg:#fff;--danger:#d93a3a}
@media (prefers-color-scheme:dark){:root{--bg:#0e1117;--card:#171b23;--fg:#e7e9ef;--muted:#98a0b0;--line:#2a303b;--key:#222833;--accent:#5d8dff;--accent-fg:#fff;--danger:#f06c6c}}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--fg);font:16px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
main{max-width:640px;margin:0 auto;padding:16px}
header{display:flex;align-items:baseline;justify-content:space-between;gap:12px;margin:4px 0 14px}
h1{font-size:1.35rem;margin:0}
section{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:14px;margin-bottom:14px}
h2{font-size:.95rem;margin:0 0 10px;display:flex;align-items:center;justify-content:space-between;gap:8px}
button,input{font:inherit;color:inherit}
button{border:1px solid var(--line);background:var(--key);border-radius:10px;padding:9px 14px;cursor:pointer;touch-action:manipulation}
button:active{transform:scale(.97)}
button:disabled{opacity:.5;cursor:default}
.primary{background:var(--accent);border-color:var(--accent);color:var(--accent-fg)}
.small{padding:4px 10px;font-size:.85rem}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(104px,1fr));gap:10px}
.key{position:relative}
.key>button:first-child{width:100%;min-height:58px;font-weight:600;word-break:break-word}
.del{position:absolute;top:-7px;right:-7px;width:26px;height:26px;padding:0;border-radius:50%;background:var(--danger);border-color:var(--danger);color:#fff;font-size:15px;line-height:1}
input{width:100%;min-width:0;padding:9px 11px;border:1px solid var(--line);border-radius:10px;background:var(--bg)}
.row{display:flex;gap:8px;margin-top:10px}
.row button{flex:none}
.muted{color:var(--muted);font-size:.88rem;margin:0}
.code{font-family:ui-monospace,Consolas,monospace;padding:10px 12px;border-radius:10px;background:var(--bg);border:1px dashed var(--line);margin-top:10px;word-break:break-word}
.code.has{border-style:solid}
#log{font:12px/1.5 ui-monospace,Consolas,monospace;color:var(--muted);white-space:pre-wrap;max-height:200px;overflow:auto;margin:0}
.flash{animation:flash .7s ease-out}
@keyframes flash{from{background:var(--accent);color:var(--accent-fg)}}
#toast{position:fixed;left:50%;bottom:18px;transform:translateX(-50%);background:var(--fg);color:var(--bg);padding:8px 14px;border-radius:9px;font-size:.9rem;opacity:0;transition:opacity .2s;pointer-events:none;max-width:90vw}
[hidden]{display:none!important}
a{color:var(--accent)}
</style>
</head>
<body>
<main>
<header><h1>IR Remote tools</h1><a href="/">&larr; Remote</a></header>
<p id="net" class="muted" style="margin:-8px 0 14px"></p>

<section>
<h2>Buttons <button id="edit" class="small">Edit</button></h2>
<div id="grid" class="grid"></div>
<p id="empty" class="muted">No buttons yet. Learn them from the original remote below.</p>
</section>

<section>
<h2>Learn a button</h2>
<p class="muted">Point the original remote at the TSOP38238 (10&ndash;30&nbsp;cm) and press one button.</p>
<div id="last" class="code">Waiting for a signal&hellip;</div>
<div class="row"><input id="name" maxlength="23" placeholder="Name, e.g. ON, Red, Bright +" autocomplete="off"><button id="save" class="primary" disabled>Save</button></div>
</section>

<section>
<h2>Send a NEC code by hand (hex)</h2>
<div class="row"><input id="addr" placeholder="Address, e.g. 00" autocomplete="off"><input id="cmd" placeholder="Command, e.g. 45" autocomplete="off"><button id="nec">Send</button></div>
<p class="muted" style="margin-top:8px">A code you send here also shows up under &ldquo;Learn a button&rdquo;, so you can save it.</p>
</section>

<section>
<h2>Log</h2>
<pre id="log"></pre>
</section>
</main>
<div id="toast"></div>
<script>
const $ = id => document.getElementById(id);
let state = null, editing = false, gridKey = '', seenSeq = null;

async function api(path, params) {
  const r = await fetch(path + '?' + new URLSearchParams(params || {}), {method: 'POST'});
  let j = {};
  try { j = await r.json(); } catch (e) {}
  if (!r.ok || !j.ok) throw new Error(j.msg || 'Request failed (' + r.status + ')');
  return j;
}
function toast(msg) {
  const t = $('toast'); t.textContent = msg; t.style.opacity = 1;
  clearTimeout(toast.h); toast.h = setTimeout(() => t.style.opacity = 0, 2000);
}
function flash(el) { el.classList.remove('flash'); void el.offsetWidth; el.classList.add('flash'); }

function renderGrid() {
  if (!state) return;
  const g = $('grid'); g.replaceChildren();
  for (const b of state.buttons) {
    const key = document.createElement('div'); key.className = 'key';
    const btn = document.createElement('button');
    btn.textContent = b.name; btn.title = b.desc;
    btn.onclick = async () => {
      if (editing) return;
      flash(btn);
      try { await api('/api/send', {id: b.id}); } catch (e) { toast(e.message); }
    };
    key.append(btn);
    if (editing) {
      const del = document.createElement('button');
      del.className = 'del'; del.textContent = '×'; del.title = 'Delete ' + b.name;
      del.onclick = async () => {
        if (!confirm('Delete "' + b.name + '"?')) return;
        try { await api('/api/delete', {id: b.id}); await refresh(); } catch (e) { toast(e.message); }
      };
      key.append(del);
    }
    g.append(key);
  }
  $('empty').hidden = state.buttons.length > 0;
}

async function refresh() {
  try {
    const r = await fetch('/api/state', {cache: 'no-store'});
    state = await r.json();
  } catch (e) { $('net').textContent = 'offline, retrying…'; return; }
  $('net').textContent = state.mode + ' · ' + state.ip;
  const k = JSON.stringify(state.buttons) + editing;
  if (k !== gridKey) { gridKey = k; renderGrid(); }
  const L = state.last, box = $('last');
  if (L.seq > 0) {
    box.textContent = L.desc + (L.match ? '   (already saved as “' + L.match + '”)' : '');
    box.classList.add('has');
    $('save').disabled = false;
    if (seenSeq !== null && L.seq !== seenSeq) flash(box);
  }
  seenSeq = L.seq;
  $('log').textContent = state.log.slice().reverse().join('\n');
}

$('save').onclick = async () => {
  const name = $('name').value.trim();
  if (!name) { $('name').focus(); toast('Type a name first'); return; }
  try {
    await api('/api/save', {name, seq: state.last.seq});
    $('name').value = ''; toast('Saved “' + name + '”'); await refresh();
  } catch (e) { toast(e.message); }
};
$('name').onkeydown = e => { if (e.key === 'Enter') $('save').click(); };
$('nec').onclick = async () => {
  try { await api('/api/nec', {addr: $('addr').value, cmd: $('cmd').value}); toast('Sent'); await refresh(); }
  catch (e) { toast(e.message); }
};
$('edit').onclick = () => {
  editing = !editing; $('edit').textContent = editing ? 'Done' : 'Edit';
  gridKey = JSON.stringify(state ? state.buttons : []) + editing; renderGrid();
};
refresh(); setInterval(refresh, 1000);
</script>
</body>
</html>
)HTML";
