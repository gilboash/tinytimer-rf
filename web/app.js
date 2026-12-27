// Shared client: SSE connection, formatting, header status chips.
const App = { cal: {}, local: false, base: null, link: [], cfg: null, race: null, devices: {}, gate: {}, status: {}, sim: false, handlers: [], offset: 0 };
const PCOL = n => `var(--p${n})`;
const RACEBAND = [5658, 5695, 5732, 5769, 5806, 5843, 5880, 5917];
const $ = (s, el = document) => el.querySelector(s);
const fmt = ms => {
  if (ms == null) return '–';
  const s = ms / 1000, m = Math.floor(s / 60);
  return (m ? m + ':' + (s % 60).toFixed(2).padStart(5, '0') : s.toFixed(2));
};
// Level codes are 0.25 dB steps. SNR mode (the gate's default): dB above the channel's own noise floor;
// otherwise absolute dBFS. The gate says which in its GATE reply / status packets.
function isSnr() {
  const g = App.gate && App.gate.gate; if (g && g.metric) return g.metric === 'snr';
  const s = Object.values(App.status || {})[0]; return !!(s && s.metric === 'snr');
}
const dbfs = code => isSnr() ? code / 4 : code / 4 - 63.75;
// Thresholds are shown and typed in the graph's unit and stored as codes.
const fromDb = v => Math.round(isSnr() ? v * 4 : (v + 63.75) * 4);
const dbShow = code => +dbfs(code).toFixed(2);
const levelShort = () => isSnr() ? 'dB' : 'dBFS';
const levelUnit = () => isSnr() ? 'dB over noise' : 'dBFS';
const esc = s => String(s).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
const store = {
  get(k, d) { try { const v = localStorage.getItem(k); return v === null ? d : JSON.parse(v); } catch { return d; } },
  set(k, v) { try { localStorage.setItem(k, JSON.stringify(v)); } catch {} },
};
async function post(path, body = {}) {
  const r = await fetch(path, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) });
  return r.json().catch(() => ({}));
}
function onMsg(fn) { App.handlers.push(fn); }

function connect() {
  const es = new EventSource('/events');
  es.onopen = () => setConn(true);
  es.onerror = () => setConn(false);
  es.onmessage = e => {
    const m = JSON.parse(e.data);
    switch (m.type) {
      case 'snapshot':
        App.cfg = m.cfg; App.race = m.race; App.devices = m.devices; App.gate = m.gate || {};
        App.status = m.status || {}; App.base = m.base; App.link = m.link || []; App.sim = m.sim; App.local = !!m.local; App.cal = m.cal || {}; App.offset = m.now - Date.now() / 1000; break;
      case 'cfg': App.cfg = m.cfg; break;
      case 'race': App.race = m.race; App.offset = m.race.now - Date.now() / 1000; break;
      case 'devices': App.devices = m.d; break;
      case 'gate': App.gate.gate = m.d; break;
      case 'lora': App.gate.lora = m.d; break;
      case 'status': App.status[m.d.gate] = m.d; break;
      case 'base': App.base = m.d; break;
      case 'cal': App.cal[m.d.kind] = m.d; break;
      case 'link': App.link.push(m.d); if (App.link.length > 300) App.link.shift(); break;
    }
    renderChips();
    App.handlers.forEach(h => h(m));
  };
}
let connected = false;
function setConn(v) { connected = v; renderChips(); }
function serverNow() { return Date.now() / 1000 + App.offset; }
// Server timestamps are epoch seconds on the Mac server and seconds since boot on the base; this maps either to a browser time.
const wall = t => Date.now() - (serverNow() - t) * 1000;

function renderChips() {
  const el = $('#chips'); if (!el) return;
  const d = App.devices || {};
  const chip = (label, state, title) => `<span class="chip" title="${esc(title || '')}"><span class="dot ${state}"></span>${label}</span>`;
  const b = App.base || {}, heard = b.last_rx && serverNow() - b.last_rx < 40;
  el.innerHTML =
    chip(App.local ? 'Base' : 'Server', connected ? 'ok' : 'bad', App.local ? 'this device (WiFi hotspot)' : '') +
    (App.sim ? chip('Simulator', 'warn', 'No hardware: synthetic gate') : '') +
    (App.local ? chip('Gate (LoRa)', heard ? 'ok' : 'warn', heard ? 'heard a packet in the last 40 s' : 'no packet from the gate lately')
      : chip('Gate USB', d.gate ? 'ok' : 'warn', d.gate || 'not connected') + chip('Base', d.base ? 'ok' : 'warn', d.base || 'not connected')) +
    (d.unknown && d.unknown.length ? chip('Unrecognised port', 'warn', d.unknown.join(', ') + ' (not running our firmware)') : '');
}

// Spoken call-outs (browser speech synthesis). Needs one click to unlock.
let voiceOn = store.get('voice', false);
function setVoice(v) { voiceOn = v; store.set('voice', v); }
onMsg(m => {
  if (m.type !== 'callout' || !voiceOn || !('speechSynthesis' in window)) return;
  const u = new SpeechSynthesisUtterance(m.text); u.rate = 1.1; speechSynthesis.speak(u);
});

function header(active) {
  document.body.insertAdjacentHTML('afterbegin', `<div class="wrap" style="padding-bottom:0"><header>
    <img class="logo" src="/breaking_carbon.jpg" alt="Breaking Carbon"><h1>tinytimer</h1>
    <nav><a href="/" class="${active === 'race' ? 'on' : ''}">Race</a><a href="/gate" class="${active === 'gate' ? 'on' : ''}">Gate debug</a><a href="/base" class="${active === 'base' ? 'on' : ''}">Base station</a></nav>
    <div class="chips" id="chips"></div></header></div>`);
}

// ---------------------------------------------------------------- receivers ----
// Shared by /base and /gate. Internally a pilot's receiver is 0 (the gate's own radio) or 1..4 (a
// receiver node on the gate's I2C bus); the pages number them 1..5: Receiver 1 is the gate.
const rxName = r => r ? `Receiver ${r + 1}` : 'Receiver 1 · in the gate';
// Dropdown options: Receiver 1 always, the others only while connected, plus the current choice
// even if it is not connected right now (so the page never hides where a pilot is assigned).
function rxOptions(cur, online) {
  const rs = [0, 1, 2, 3, 4].filter(r => r === 0 || online.has(r) || r === cur);
  return rs.map(r => `<option value="${r}" ${r === cur ? 'selected' : ''}>${rxName(r)}${r && !online.has(r) ? ' (not connected)' : ''}</option>`).join('');
}
// One row per receiver. rx: {r, online, detail}; pilots: App.cfg.pilots; level(n): level code or null.
const rxTests = {};  // pilot -> {t, row}: a test pass in flight
function receiversHtml(list, level, canTest) {
  return list.map(x => {
    const ps = (App.cfg ? App.cfg.pilots : []).filter(p => (p.rx || 0) === x.r && p.enabled);
    const state = x.online === null ? '' : x.online ? '<span class="tag good">connected</span>' : '<span class="tag" style="color:var(--bad)">not answering</span>';
    const rows = ps.map(p => {
      const lv = level(p.n), en = p.enter || 64;
      const pct = lv == null ? 0 : Math.min(100, lv / Math.max(en, 1) * 75);
      const t = rxTests[p.n];
      return `<div class="row" style="gap:10px;margin-top:6px;align-items:center">
        <span style="min-width:150px"><span class="swatch" style="background:${PCOL(p.n)}"></span>P${p.n} ${esc(p.name)} <span class="muted">${p.freq}</span></span>
        <span class="mono" style="min-width:64px;text-align:right">${lv == null ? '–' : dbShow(lv).toFixed(1) + ' dB'}</span>
        <span style="flex:1;min-width:80px;height:8px;border-radius:4px;background:var(--grid);position:relative;overflow:hidden">
          <span style="position:absolute;left:0;top:0;bottom:0;width:${pct}%;background:${PCOL(p.n)}"></span>
          <span title="enter" style="position:absolute;left:75%;top:0;bottom:0;width:2px;background:var(--ink2)"></span></span>
        ${canTest ? `<button data-rxtest="${p.n}">Test pass</button>` : ''}
        <span class="muted" style="min-width:120px">${t ? t.text : ''}</span></div>`;
    }).join('');
    return `<div style="padding:10px 0;border-top:1px solid var(--grid)">
      <div class="row" style="justify-content:space-between"><b>${rxName(x.r)}</b><span>${state}</span></div>
      ${x.detail ? `<div class="muted mono" style="margin-top:2px">${x.detail}${trimText(x.r)}</div>` : ''}
      ${rows || '<div class="muted" style="margin-top:6px">No pilots on this receiver. Pick it in the pilot table\'s Receiver column.</div>'}</div>`;
  }).join('');
}
// ----- calibration, on both the base page and the gate page -----
const trimDb = v => (v > 0 ? '+' : '') + (v / 4).toFixed(2) + ' dB';
function trimText(r) {
  const c = App.cal && App.cal.rx, v = c && c.trim && c.trim[r];
  return v ? ` · trim ${trimDb(v)}` : '';
}
function rxCalText(c) {
  if (c.reset) return 'Trims cleared: every receiver reads its own raw level.';
  if (!c.freq) return 'No transmitter found, nothing was changed. Is the VTX on, on an analog channel, and about 1 m from the gate?';
  const bad = [], old = [], deaf = [];
  const rows = c.raw.map((v, r) => {
    if (!v) { if ((c.online >> r) & 1) old.push(rxName(r)); return ''; }
    if (!((c.ok >> r) & 1)) { bad.push(rxName(r)); return `${rxName(r)}: ${(v / 4).toFixed(1)} dB, not trimmed`; }
    if (c.trim[r] >= 24) deaf.push(rxName(r));  // 6 dB under the average
    return `${rxName(r)}: ${(v / 4).toFixed(1)} dB, trim ${trimDb(c.trim[r])}`;
  }).filter(Boolean);
  return `Done at ${c.freq} MHz. ${rows.join(' · ')}.` + (bad.length ? ` ${bad.join(', ')} hears far less or more than the others: check its antenna.` : '') +
    (deaf.length ? ` ${deaf.join(', ')} hears much less than the others: trimmed, but check its antenna and connector.` : '') +
    (old.length ? ` ${old.join(', ')} gave no measurement: is it running the current firmware?` : '');
}
function flyText(c, pilot) {
  const seen = [], none = [];
  (App.cfg ? App.cfg.pilots : []).forEach(p => {
    if (!p.enabled || (pilot && p.n !== pilot)) return;
    const i = p.n - 1;
    if (c.avg[i]) seen.push(`P${p.n} ${p.name}: quiet ${dbShow(c.lo[i]).toFixed(1)}, peak ${dbShow(c.hi[i]).toFixed(1)} dB`);
    else none.push('P' + p.n);
  });
  return (seen.length ? `Thresholds set. ${seen.join(' · ')}.` : '') + (none.length ? ` No pass seen: ${none.join(', ')} (thresholds kept).` : '');
}
// The one-time setup of a new box: trims all at 0 on a gate with more than one receiver = not done yet.
function rxCalNote(el, receivers) {
  if (calRun || el.dataset.done) return;
  const c = App.cal && App.cal.rx;
  el.textContent = !c || !c.trim || receivers < 2 ? '' : c.trim.some(v => v) ? 'Calibrated. Repeat only after changing an antenna or a board.'
    : 'Not calibrated yet. Do this once for a new gate, before setting thresholds with a fly-by.';
}
let calRun = null;   // { kind, pilot, seq (null: not known), el, end, timer }
function calButtons(off) { document.querySelectorAll('[data-cal]').forEach(b => { b.disabled = off; }); }
function calEnd(text) {
  clearInterval(calRun.timer);
  calRun.el.textContent = text;
  calRun.el.dataset.done = '1';  // keep the result on screen
  calRun = null;
  calButtons(false);
}
/* kind: 'rx', 'rxreset' or 'auto' (pilot 0 = all). el shows the progress and the result. */
async function calStart(kind, pilot, el) {
  if (calRun) return;
  const secs = kind === 'auto' ? 60 : kind === 'rx' ? 14 : 1;
  const who = pilot ? App.cfg.pilots[pilot - 1].name : 'each pilot';
  const run = calRun = { kind, pilot, seq: null, el, end: Date.now() + secs * 1000 };
  const tick = () => {
    const left = Math.ceil((run.end - Date.now()) / 1000);
    if (left < -8) { calEnd('No answer from the gate. Is it on and linked?'); return; }
    el.textContent = left <= 0 ? 'waiting for the result…' : kind === 'auto' ? `Fly ${who} through the gate once, then away from it… ${left} s` : `Measuring: keep the VTX on and still… ${left} s`;
  };
  calButtons(true); tick();
  run.timer = setInterval(tick, 500);
  const r = await post('/api/gate/cal', { kind, pilot });
  if (calRun !== run) return;  // the result came before the reply
  if (!r || r.error) calEnd((r && r.error) || 'could not start'); else run.seq = r.seq ?? null;
}
onMsg(m => {
  if (m.type !== 'cal' || !calRun || m.d.kind !== (calRun.kind === 'auto' ? 'auto' : 'rx') || m.d.result === false) return;
  if (calRun.seq != null && m.d.seq != null && calRun.seq !== m.d.seq) return;
  calEnd(m.d.kind === 'rx' ? rxCalText(m.d) : flyText(m.d, calRun.pilot));
});
// A test pass: remember when it was asked for; the pass event for that pilot closes it.
function rxTestStart(n, rerender) {
  rxTests[n] = { t: Date.now(), text: 'waiting…' };
  rerender();
  setTimeout(() => { const t = rxTests[n]; if (t && t.text === 'waiting…') { t.text = 'no pass seen'; rerender(); } }, 8000);
}
function rxTestSeen(n, rerender) {
  const t = rxTests[n];
  if (t && t.text === 'waiting…') { t.text = `✓ pass after ${((Date.now() - t.t) / 1000).toFixed(1)} s`; rerender(); }
}
