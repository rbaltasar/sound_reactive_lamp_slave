#if !defined LAMPWEBPAGE_H
#define LAMPWEBPAGE_H

#include <Arduino.h>

/* Web page of the lamp. It is static: the values come from /status */
static const char LAMP_WEB_PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Lamp</title>
<style>
:root { color-scheme: light dark; --bg: #f6f3ee; --card: #fff; --text: #2a2622; --soft: #756c62; --line: #e4ddd3; --accent: #a85f00; --on-accent: #fff; --bad: #b3261e; --good: #2e6b34; }
@media (prefers-color-scheme: dark) { :root { --bg: #1a1714; --card: #26221e; --text: #f1ebe3; --soft: #aa9f92; --line: #3b352f; --accent: #ffc56b; --on-accent: #2a1c00; --bad: #ff9d94; --good: #9bd6a0; } }
* { box-sizing: border-box; }
body { margin: 0 auto; max-width: 30rem; padding: 1.5rem 1rem 3rem; background: var(--bg); color: var(--text); font: 1rem/1.45 system-ui, sans-serif; }
h1 { margin: 0; font-size: 1.6rem; overflow-wrap: anywhere; }
h2 { margin: 0 0 .75rem; font-size: 1.05rem; }
section { margin-top: 1rem; padding: 1.1rem; background: var(--card); border: 1px solid var(--line); border-radius: .8rem; }
dl { display: grid; grid-template-columns: auto 1fr; gap: .35rem 1rem; margin: 0; }
dt { color: var(--soft); }
dd { margin: 0; text-align: right; overflow-wrap: anywhere; }
label { display: block; margin-bottom: .8rem; color: var(--soft); }
input { display: block; width: 100%; margin-top: .25rem; padding: .6rem; font: inherit; color: var(--text); background: var(--bg); border: 1px solid var(--line); border-radius: .5rem; }
button { width: 100%; min-height: 2.75rem; font: inherit; font-weight: 600; color: var(--on-accent); background: var(--accent); border: 0; border-radius: .5rem; cursor: pointer; }
button.quiet { margin-top: 1rem; color: var(--text); background: none; border: 1px solid var(--line); }
button:disabled { opacity: .5; cursor: default; }
progress { width: 100%; height: .6rem; margin-top: .9rem; accent-color: var(--accent); }
.message { margin: .7rem 0 0; }
.message:empty { display: none; }
.bad { color: var(--bad); }
.good { color: var(--good); }
.soft { color: var(--soft); }
</style>
</head>
<body>
<h1 id="name">Lamp</h1>
<p id="connection" class="message soft" role="status">Loading...</p>

<section>
<h2>State</h2>
<dl id="state"></dl>
</section>

<section>
<h2>Update</h2>
<form id="update">
<label>Firmware file (firmware.bin)<input type="file" name="update" accept=".bin" required></label>
<button>Install</button>
<progress id="progress" max="100" value="0" hidden></progress>
<p id="update_result" class="message" role="status"></p>
</form>
</section>

<section>
<h2>Settings</h2>
<form id="settings">
<label>Name<input name="name" maxlength="32" required></label>
<label>Room, suggested to Home Assistant<input name="area" maxlength="32"></label>
<label>Number of LEDs<input name="leds" type="number" min="10" max="255" required></label>
<label>Power supply, in mA (1 A = 1000). Never more than its label says<input name="supply" type="number" min="500" max="20000" required></label>
<button>Save and restart</button>
<p id="settings_result" class="message" role="status"></p>
</form>
</section>
<button id="restart" class="quiet">Restart the lamp</button>

<script>
const $ = id => document.getElementById(id);
const HEADERS = {'X-OTA-Update': '1'};
let busy = false, filled = false;

function show(id, text, kind) { $(id).textContent = text; $(id).className = 'message ' + (kind || ''); }

function duration(s) {
  const d = Math.floor(s / 86400), h = Math.floor(s / 3600) % 24, m = Math.floor(s / 60) % 60;
  return d ? `${d} d ${h} h` : h ? `${h} h ${m} min` : m ? `${m} min` : `${s} s`;
}

function signal(rssi) { return `${rssi > -60 ? 'good' : rssi > -72 ? 'fair' : 'weak'} (${rssi} dBm)`; }

async function getStatus() {
  const answer = await fetch('/status', {cache: 'no-store', signal: AbortSignal.timeout(4000)});
  if (!answer.ok) throw new Error(answer.status);
  return answer.json();
}

function render(s) {
  $('name').textContent = document.title = s.name;
  const rows = [
    ['Version', s.version + (s.on_trial ? ' (on trial)' : '')], ['LEDs', s.leds], ['Power supply', s.supply + ' mA'], ['WiFi', signal(s.rssi)],
    ['MQTT', s.mqtt ? 'connected' : 'not connected'], ['Address', `${s.host}.local, ${s.ip}`],
    ['Running for', duration(s.uptime)], ['Last start', s.reset_reason], ['Free memory', Math.round(s.free_memory / 1024) + ' KB']];
  $('state').replaceChildren(...rows.flatMap(([label, value]) => {
    const dt = document.createElement('dt'), dd = document.createElement('dd');
    dt.textContent = label; dd.textContent = value;
    return [dt, dd];
  }));
  if (!filled) {
    for (const key of ['name', 'area', 'leds', 'supply']) $('settings').elements[key].value = s[key];
    filled = true;
  }
  if (s.reset_reason === 'low voltage' && !s.rolled_back) return show('connection', 'The lamp restarted because its power supply is too weak. The light is dimmed until the next start. Check the supply, its cable and the value below.', 'bad');
  show('connection', s.rolled_back ? 'The last update did not work. The lamp went back to this version.' : '', 'bad');
}

async function refresh() {
  if (busy) return;
  try { render(await getStatus()); } catch (e) { if (!busy) show('connection', 'The lamp does not answer', 'bad'); }
}

/* Wait until the lamp is back. Returns its status, or null */
async function waitForRestart(test) {
  const end = Date.now() + 240000;
  await new Promise(r => setTimeout(r, 3000));
  while (Date.now() < end) {
    try { const s = await getStatus(); if (test(s)) return s; } catch (e) {}
    await new Promise(r => setTimeout(r, 1500));
  }
  return null;
}

function lock(value) { busy = value; document.querySelectorAll('button').forEach(b => b.disabled = value); }

$('update').addEventListener('submit', event => {
  event.preventDefault();
  const form = new FormData(event.target);
  lock(true);
  $('progress').hidden = false;
  $('progress').value = 0;
  show('update_result', 'Uploading. Do not switch off the lamp.');
  const xhr = new XMLHttpRequest();
  const fail = text => { show('update_result', text, 'bad'); $('progress').hidden = true; lock(false); };
  xhr.upload.onprogress = e => { if (e.lengthComputable) $('progress').value = e.loaded / e.total * 100; };
  xhr.onerror = () => fail('The connection was lost. The lamp keeps its current version. Try again.');
  xhr.onload = async () => {
    if (xhr.status !== 200) return fail(xhr.responseText || 'Update failed');
    show('update_result', 'Installed. Restarting and checking the new version...');
    const s = await waitForRestart(s => s.uptime < 230 && !s.on_trial);
    if (!s) return fail('The lamp has not come back yet. Reload this page in a minute.');
    if (s.rolled_back) fail('The new version did not work. The lamp went back to the previous one.');
    else { show('update_result', 'Updated. Running version ' + s.version, 'good'); $('progress').hidden = true; lock(false); }
    render(s);
  };
  xhr.open('POST', '/update');
  xhr.setRequestHeader('X-OTA-Update', '1');
  xhr.send(form);
});

$('settings').addEventListener('submit', async event => {
  event.preventDefault();
  const body = new URLSearchParams(new FormData(event.target));
  lock(true);
  try {
    const answer = await fetch('/settings', {method: 'POST', headers: HEADERS, body});
    const text = await answer.text();
    if (!answer.ok) { show('settings_result', text, 'bad'); lock(false); return; }
    show('settings_result', 'Saved. If you changed the name, the address of this page changed too.', 'good');
    setTimeout(() => { lock(false); refresh(); }, 8000);
  } catch (e) { show('settings_result', 'The lamp does not answer', 'bad'); lock(false); }
});

$('restart').addEventListener('click', async () => {
  lock(true);
  try { await fetch('/restart', {method: 'POST', headers: HEADERS}); show('connection', 'Restarting...', 'soft'); } catch (e) {}
  setTimeout(() => { lock(false); refresh(); }, 8000);
});

refresh();
setInterval(refresh, 5000);
</script>
</body>
</html>
)HTML";

#endif
/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
