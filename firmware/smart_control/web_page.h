// صفحة التطبيق اللي بتفتح على الموبايل (متخزنة جوه الـ ESP32)
#pragma once
#include <pgmspace.h>

const char MANIFEST_JSON[] PROGMEM = R"rawliteral({
  "name": "Smart Control",
  "short_name": "تحكم",
  "start_url": "/",
  "display": "standalone",
  "background_color": "#0f172a",
  "theme_color": "#0f172a",
  "dir": "rtl",
  "lang": "ar"
})rawliteral";

const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="ar" dir="rtl">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="theme-color" content="#0f172a">
<meta name="apple-mobile-web-app-capable" content="yes">
<link rel="manifest" href="/manifest.json">
<title>تحكم في البيت</title>
<style>
  :root { --bg:#0f172a; --card:#1e293b; --muted:#94a3b8; --on:#22c55e; --text:#f1f5f9; }
  * { box-sizing:border-box; -webkit-tap-highlight-color:transparent; }
  body { margin:0; font-family:system-ui,"Segoe UI",Tahoma,sans-serif; background:var(--bg); color:var(--text); }
  header { padding:24px 20px 8px; }
  h1 { margin:0; font-size:26px; }
  #status { color:var(--muted); font-size:14px; margin-top:4px; }
  #status.err { color:#f87171; }
  main { padding:12px 16px 32px; display:grid; gap:14px; grid-template-columns:repeat(auto-fill,minmax(150px,1fr)); }
  .card { background:var(--card); border-radius:20px; padding:18px; display:flex; flex-direction:column; gap:14px;
          border:2px solid transparent; transition:border-color .2s, background .2s; cursor:pointer; user-select:none; }
  .card.on { border-color:var(--on); background:#14301f; }
  .top { display:flex; justify-content:space-between; align-items:center; }
  .icon { font-size:30px; }
  .edit { background:none; border:none; color:var(--muted); font-size:18px; cursor:pointer; padding:4px; }
  .name { font-size:18px; font-weight:600; word-break:break-word; }
  .state { font-size:14px; color:var(--muted); }
  .card.on .state { color:var(--on); }
  .switch { width:52px; height:30px; border-radius:15px; background:#334155; position:relative; transition:background .2s; }
  .switch::after { content:""; position:absolute; top:3px; right:3px; width:24px; height:24px; border-radius:50%;
                   background:#fff; transition:right .2s; }
  .card.on .switch { background:var(--on); }
  .card.on .switch::after { right:25px; }
  .card.busy { opacity:.6; pointer-events:none; }
  footer { padding:0 16px 32px; }
  #alloff { width:100%; padding:16px; font-size:17px; border:none; border-radius:16px; background:#7f1d1d; color:#fff; cursor:pointer; }
</style>
</head>
<body>
<header>
  <h1>🏠 تحكم في البيت</h1>
  <div id="status">جاري التحميل…</div>
</header>
<main id="list"></main>
<footer><button id="alloff">⏻ اطفي كل حاجة</button></footer>

<script>
const list = document.getElementById('list');
const statusEl = document.getElementById('status');

function setStatus(msg, err) {
  statusEl.textContent = msg;
  statusEl.className = err ? 'err' : '';
}

function iconFor(name) {
  const n = name.toLowerCase();
  if (/لمب|نور|light|lamp/.test(n)) return '💡';
  if (/مرو|fan/.test(n)) return '🌀';
  if (/تكي|ac|air/.test(n)) return '❄️';
  if (/سخان|heater|boiler/.test(n)) return '🔥';
  if (/تليف|tv|شاش/.test(n)) return '📺';
  if (/موتور|مضخ|موتو|pump/.test(n)) return '💧';
  return '🔌';
}

function render(devices) {
  list.innerHTML = '';
  devices.forEach(d => {
    const card = document.createElement('div');
    card.className = 'card' + (d.on ? ' on' : '');
    card.innerHTML =
      '<div class="top"><span class="icon"></span><button class="edit" title="تغيير الاسم">✏️</button></div>' +
      '<div class="name"></div>' +
      '<div class="top"><span class="state"></span><div class="switch"></div></div>';
    card.querySelector('.icon').textContent = iconFor(d.name);
    card.querySelector('.name').textContent = d.name;
    card.querySelector('.state').textContent = d.on ? 'شغّال' : 'مطفي';
    card.onclick = () => post('/api/toggle', { id: d.id }, card);
    card.querySelector('.edit').onclick = e => {
      e.stopPropagation();
      const name = prompt('اسم الجهاز الجديد:', d.name);
      if (name && name.trim()) post('/api/rename', { id: d.id, name: name.trim() });
    };
    list.appendChild(card);
  });
}

async function post(url, data, card) {
  if (card) card.classList.add('busy');
  try {
    const r = await fetch(url, { method: 'POST', body: new URLSearchParams(data) });
    if (!r.ok) throw new Error(r.status);
    render(await r.json());
    setStatus('متصل ✓');
  } catch (e) {
    setStatus('مش قادر أوصل للجهاز، اتأكد إنك على نفس الواي فاي', true);
    if (card) card.classList.remove('busy');
  }
}

async function refresh() {
  try {
    const r = await fetch('/api/devices', { cache: 'no-store' });
    if (!r.ok) throw new Error(r.status);
    render(await r.json());
    setStatus('متصل ✓');
  } catch (e) {
    setStatus('مش قادر أوصل للجهاز، اتأكد إنك على نفس الواي فاي', true);
  }
}

document.getElementById('alloff').onclick = () => {
  if (confirm('تطفي كل الأجهزة؟')) post('/api/all-off', {});
};

refresh();
setInterval(() => { if (!document.hidden) refresh(); }, 3000);
</script>
</body>
</html>
)rawliteral";
