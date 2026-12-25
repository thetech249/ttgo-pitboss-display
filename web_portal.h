#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Update.h>
#include "config_store.h"
#include "pitboss_proto.h"
#include "cook_tracker.h"
#include "ui_views.h"

static const char WEB_UI_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Pit Boss T-Display</title>
<style>
  :root{--bg:#111216;--card:#1b1d24;--card2:#232630;--border:#313544;--orange:#ff5722;--amber:#ffb300;--green:#34c759;--red:#ff3b30;--cyan:#38bdf8;--txt:#fafafa;--muted:#9095a8}
  *{box-sizing:border-box;font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif}
  body{margin:0;background:var(--bg);color:var(--txt);padding:14px 16px 32px;max-width:800px;margin-inline:auto}
  header{display:flex;justify-content:space-between;align-items:center;margin-bottom:12px;flex-wrap:wrap;gap:8px}
  h1{font-size:1.18rem;margin:0;display:flex;align-items:center;gap:8px}
  .dot{width:10px;height:10px;border-radius:50%;background:var(--red);display:inline-block;box-shadow:0 0 8px currentColor}
  .badges{display:flex;gap:6px;flex-wrap:wrap}
  .badge{font-size:.73rem;padding:4px 9px;border-radius:7px;background:var(--card);border:1px solid var(--border);color:var(--cyan);font-weight:700}

  /* Top Navigation Menu Tabs */
  .nav-tabs{display:grid;grid-template-columns:1fr 1fr;gap:8px;background:var(--card);padding:5px;border-radius:12px;border:1px solid var(--border);margin-bottom:16px}
  .tab-btn{background:transparent;color:var(--muted);border:none;padding:10px 14px;border-radius:9px;font-weight:700;font-size:.93rem;cursor:pointer;display:flex;align-items:center;justify-content:center;gap:7px;transition:all .15s}
  .tab-btn:hover{color:var(--txt)}
  .tab-btn.active{background:var(--orange);color:#fff;box-shadow:0 2px 10px rgba(255,87,34,.32)}
  .tab-pane{display:none}
  .tab-pane.active{display:block}

  .err{background:rgba(255,59,48,.16);border:1px solid var(--red);color:#ff9088;padding:11px 14px;border-radius:11px;font-weight:700;margin-bottom:14px;display:none;justify-content:space-between;align-items:center;gap:10px}
  .grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(220px,1fr));gap:12px;margin-bottom:14px}
  .probes-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(175px,1fr));gap:12px;margin-bottom:14px}
  .card{background:var(--card);border:1px solid var(--border);border-radius:14px;padding:14px}
  .card.setup-hi{border-color:var(--orange);box-shadow:0 0 0 1px rgba(255,87,34,.35)}
  .lbl{font-size:.72rem;color:var(--muted);font-weight:700;letter-spacing:.06em;text-transform:uppercase;display:flex;justify-content:space-between;align-items:center}
  .big{font-size:2.35rem;font-weight:800;margin:6px 0 3px;line-height:1.05}
  .sub{font-size:.83rem;color:var(--amber);font-weight:600}
  .prog-track{height:6px;background:#101116;border-radius:99px;overflow:hidden;margin-top:10px;border:1px solid #252834}
  .prog-fill{height:100%;width:0%;background:var(--orange);border-radius:99px;transition:width .35s}
  .relays{display:flex;gap:7px;flex-wrap:wrap;margin-top:11px}
  .pill{font-size:.71rem;padding:4px 9px;border-radius:99px;background:#121319;border:1px solid var(--border);color:var(--muted);font-weight:700}
  .pill.on{border-color:var(--orange);color:var(--orange);background:rgba(255,87,34,.15)}

  h2{font-size:.88rem;color:var(--muted);margin:18px 0 9px;text-transform:uppercase;letter-spacing:.06em}
  .row{display:grid;grid-template-columns:repeat(auto-fit,minmax(185px,1fr));gap:10px;margin-bottom:10px}
  label{display:block;font-size:.77rem;color:var(--muted);margin-bottom:4px;font-weight:600}
  input,select{width:100%;padding:9px 11px;border-radius:8px;border:1px solid var(--border);background:#111218;color:var(--txt);font-size:.92rem}
  select{appearance:auto;-webkit-appearance:menulist;cursor:pointer}
  button{background:var(--orange);color:#fff;border:none;padding:9px 15px;border-radius:9px;font-weight:700;cursor:pointer;font-size:.88rem}
  button.sec{background:var(--card2);color:var(--txt);border:1px solid var(--border)}
  button.danger{background:rgba(255,59,48,.16);color:#ff7b72;border:1px solid rgba(255,59,48,.45)}
  button.chip{padding:6px 10px;font-size:.78rem;border-radius:7px;background:#14161e;border:1px solid var(--border);color:var(--txt);font-weight:600}
  button.chip:hover{border-color:var(--orange);color:var(--amber)}
  .chips{display:flex;gap:6px;flex-wrap:wrap;margin:8px 0 10px}
  .actions{display:flex;gap:8px;flex-wrap:wrap;align-items:center}
  .msg{font-size:.83rem;color:var(--green);font-weight:600}
  .chart-head{display:flex;justify-content:space-between;align-items:center;margin-bottom:8px;flex-wrap:wrap;gap:8px}
  .legend{display:flex;gap:12px;font-size:.76rem;font-weight:700;align-items:center}
  .chart-wrap{position:relative;width:100%;height:195px;background:#13151c;border-radius:10px;border:1px solid #262936;overflow:hidden}
  canvas.chart{width:100%;height:100%;display:block}
  .stall-pill{font-size:.72rem;padding:3px 8px;border-radius:6px;background:rgba(255,179,0,.15);border:1px solid var(--amber);color:var(--amber);font-weight:700}
  .stat-list{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:8px;font-size:.82rem}
  .stat-item{background:#13151c;padding:9px 11px;border-radius:9px;border:1px solid #262936}
  .stat-item span{display:block;color:var(--muted);font-size:.72rem;margin-bottom:2px}
</style>
</head>
<body>
<header>
  <h1><span class="dot" id="dot"></span> <span id="devTitle">Pit Boss Display</span></h1>
  <div class="badges">
    <span class="badge" id="cookBadge">IDLE</span>
    <span class="badge" id="pwrBadge">USB</span>
  </div>
</header>

<div class="nav-tabs">
  <button type="button" class="tab-btn active" id="tabBtnCook" onclick="switchTab('cook')">&#128293; Cooking</button>
  <button type="button" class="tab-btn" id="tabBtnSettings" onclick="switchTab('settings')">&#9881;&#65039; Settings</button>
</div>

<div class="err" id="errBox">
  <span id="errText"></span>
  <button type="button" class="sec" onclick="sendCmd('ack')" style="padding:6px 11px;font-size:.78rem">Dismiss</button>
</div>

<!-- ==================== TAB 1: COOKING MENU ==================== -->
<div class="tab-pane active" id="paneCook">
  <div class="grid">
    <div class="card">
      <div class="lbl"><span>Grill / Pit Temperature</span><span id="grillIpTag" style="color:var(--cyan)"></span></div>
      <div class="big" id="gTemp">---</div>
      <div class="sub" id="gSet">Set: ---</div>
      <div class="prog-track"><div class="prog-fill" id="gProg"></div></div>
      <div class="relays">
        <span class="pill" id="rFan">FAN</span>
        <span class="pill" id="rAug">AUGER</span>
        <span class="pill" id="rIgn">IGNITER</span>
        <span class="pill" id="rLgt">LIGHT</span>
        <span class="pill" id="rPrm">PRIME</span>
      </div>
    </div>

    <div class="card">
      <div class="lbl"><span>Grill Temperature &amp; Hardware Controls</span></div>
      <div class="chips" style="margin-top:10px">
        <button type="button" class="chip" onclick="quickPit(180)">Smoke 180&deg;</button>
        <button type="button" class="chip" onclick="quickPit(225)">225&deg;</button>
        <button type="button" class="chip" onclick="quickPit(250)">250&deg;</button>
        <button type="button" class="chip" onclick="quickPit(275)">275&deg;</button>
        <button type="button" class="chip" onclick="quickPit(350)">350&deg;</button>
        <button type="button" class="chip" onclick="quickPit(400)">400&deg;</button>
      </div>
      <div class="actions" style="margin-top:8px">
        <input type="number" id="quickSet" placeholder="Custom Pit Temp" style="max-width:140px">
        <button type="button" onclick="sendSetTemp()">Set Pit</button>
        <button type="button" class="sec" onclick="sendCmd('light')">Light</button>
        <button type="button" class="sec" id="btnPrime"
          onmousedown="startPrime(event)" onmouseup="stopPrime()" onmouseleave="stopPrime()"
          ontouchstart="startPrime(event)" ontouchend="stopPrime()" ontouchcancel="stopPrime()"
          style="user-select:none;-webkit-user-select:none">Hold to Prime</button>
      </div>
      <div class="actions" style="margin-top:8px">
        <button type="button" class="sec" style="border-color:var(--green);color:var(--green)" onclick="confirmRelight()">Power On / Relight</button>
        <button type="button" class="danger" onclick="confirmPowerOff()">Power Off Grill</button>
      </div>
      <div class="msg" id="cmdMsg" style="margin-top:7px"></div>
    </div>
  </div>

  <div class="probes-grid">
    <div class="card" style="cursor:pointer" onclick="editProbe(1)">
      <div class="lbl"><span>Meat Probe 1</span><span id="stallTag" style="color:var(--amber)"></span></div>
      <div class="big" id="p1Temp">---</div>
      <div class="sub" id="p1Tgt">Tap to set alert</div>
      <div class="sub" id="p1Grill" style="color:var(--muted);font-size:.74rem"></div>
      <div class="prog-track"><div class="prog-fill" id="p1Prog" style="background:var(--cyan)"></div></div>
    </div>
    <div class="card" style="cursor:pointer" onclick="editProbe(2)">
      <div class="lbl"><span>Meat Probe 2</span></div>
      <div class="big" id="p2Temp">---</div>
      <div class="sub" id="p2Tgt">Alert: Off</div>
      <div class="prog-track"><div class="prog-fill" id="p2Prog" style="background:var(--green)"></div></div>
    </div>
    <div class="card" id="p3Card" style="display:none;cursor:pointer" onclick="editProbe(3)">
      <div class="lbl"><span>Meat Probe 3</span></div>
      <div class="big" id="p3Temp">---</div>
      <div class="sub" id="p3Tgt">Alert: Off</div>
    </div>
    <div class="card" id="p4Card" style="display:none;cursor:pointer" onclick="editProbe(4)">
      <div class="lbl"><span>Meat Probe 4</span></div>
      <div class="big" id="p4Temp">---</div>
      <div class="sub" id="p4Tgt">Alert: Off</div>
    </div>
  </div>

  <div class="card" style="margin-bottom:14px">
    <div class="lbl" style="margin-bottom:8px"><span>Cook Alert Targets &amp; Meat Presets</span></div>
    <div class="chips">
      <span style="font-size:.76rem;color:var(--muted);align-self:center;margin-right:2px">Probe 1 Quick Preset:</span>
      <button type="button" class="chip" onclick="applyPreset(203)">Brisket / Pork Butt 203&deg;</button>
      <button type="button" class="chip" onclick="applyPreset(195)">Ribs 195&deg;</button>
      <button type="button" class="chip" onclick="applyPreset(165)">Poultry 165&deg;</button>
      <button type="button" class="chip" onclick="applyPreset(145)">Pork Loin 145&deg;</button>
      <button type="button" class="chip" onclick="applyPreset(135)">Steak Med-Rare 135&deg;</button>
      <button type="button" class="chip" onclick="applyPreset(0)">Off</button>
    </div>
    <form onsubmit="saveCookTargets(event)">
      <div class="row" style="margin-top:10px">
        <div><label>Probe 1 Target (0 = Off)</label><input id="targetP1" type="number" min="0" max="400"></div>
        <div><label>Probe 2 Target (0 = Off)</label><input id="targetP2" type="number" min="0" max="400"></div>
        <div><label>Low Pit Flameout Alarm</label><input id="lowGrillAlarm" type="number" min="0" max="450"></div>
        <div><label>High Pit Overtemp Alarm</label><input id="highGrillAlarm" type="number" min="0" max="600"></div>
      </div>
      <div class="actions">
        <button type="submit">Save Cook Alerts</button>
        <button type="button" class="sec" onclick="sendCmd('ack')">Silence Active Alarm</button>
        <span class="msg" id="cookSaveMsg"></span>
      </div>
    </form>
  </div>

  <div class="card">
    <div class="chart-head">
      <div class="lbl"><span>Temperature Trend &amp; Stall Graph</span></div>
      <div class="legend">
        <span style="color:var(--orange)">&#9644; Pit</span>
        <span style="color:var(--cyan)">&#9644; Probe 1</span>
        <span style="color:var(--green)">&#9644; Probe 2</span>
        <span id="chartSlopeTag" style="color:var(--muted)"></span>
      </div>
      <div class="actions">
        <button type="button" class="chip" id="span0" onclick="setSpan(0)">30m</button>
        <button type="button" class="chip" id="span1" onclick="setSpan(1)" style="border-color:var(--orange)">2h</button>
        <button type="button" class="chip" id="span2" onclick="setSpan(2)">6h</button>
      </div>
    </div>
    <div class="chart-wrap">
      <canvas class="chart" id="trendCanvas"></canvas>
    </div>
  </div>
</div>

<!-- ==================== TAB 2: SETTINGS MENU ==================== -->
<div class="tab-pane" id="paneSettings">
  <form id="settingsForm" onsubmit="saveSettings(event)">
    <div class="card" id="wifiSetupCard" style="margin-bottom:14px">
      <div class="lbl" style="margin-bottom:10px"><span id="wifiCardTitle">Wi-Fi &amp; Network Configuration</span></div>
      <div class="row">
        <div>
          <label>2.4 GHz Wi-Fi Network</label>
          <select id="wifiSelect" onchange="onSsidSelect()">
            <option value="">Loading nearby Wi-Fi networks...</option>
          </select>
          <input id="wifiSsidManual" placeholder="Enter Wi-Fi SSID manually" style="margin-top:8px;display:none">
        </div>
        <div>
          <label>Wi-Fi Password</label>
          <input id="wifiPass" type="password" placeholder="Leave blank to keep current password">
        </div>
      </div>
      <div class="row">
        <div><label>Device Hostname (.local)</label><input id="deviceName" placeholder="pitboss-display"></div>
        <div style="display:flex;align-items:flex-end">
          <button type="button" class="sec" onclick="scanWifi(true)" style="width:100%">Rescan Nearby 2.4 GHz Wi-Fi</button>
        </div>
      </div>
    </div>

    <div class="card" style="margin-bottom:14px">
      <div class="lbl" style="margin-bottom:10px"><span>Pit Boss Connection &amp; Auto-Discovery</span></div>
      <div class="row">
        <div>
          <label>Pit Boss Smoker IP (Blank = Auto-Discover)</label>
          <div style="display:flex;gap:6px">
            <input id="smokerIp" placeholder="Auto-discover on LAN">
            <button type="button" class="sec" onclick="findSmoker()" style="white-space:nowrap">Find Grill</button>
          </div>
        </div>
        <div><label>Pit Boss Password</label><input id="smokerPass" type="password" placeholder="Your grill password (leave blank to keep current)"></div>
      </div>
      <div class="row">
        <div><label>Auto-Scan LAN if Grill IP Changes</label>
          <select id="autoDiscover">
            <option value="1">Enabled (Auto-find Pit Boss on LAN)</option>
            <option value="0">Disabled (Fixed IP Only)</option>
          </select>
        </div>
        <div><label>RPC Poll Interval (ms)</label><input id="pollMs" type="number" min="1500" max="30000" step="500"></div>
      </div>
    </div>

    <div class="card" style="margin-bottom:14px">
      <div class="lbl" style="margin-bottom:10px"><span>TTGO T-Display Screen &amp; Power</span></div>
      <div class="row">
        <div><label>Screen Brightness (20-255)</label><input id="brightness" type="number" min="20" max="255"></div>
        <div><label>Battery Auto-Sleep (sec, 0 = Never)</label><input id="battSleepSec" type="number" min="0" max="3600"></div>
        <div><label>Screen Orientation</label>
          <select id="orient">
            <option value="0">USB-C Right (Standard)</option>
            <option value="1">USB-C Left (Flipped 180&deg;)</option>
          </select>
        </div>
      </div>
      <div class="row">
        <div><label>ST7789 Color Order</label>
          <select id="bgrColor">
            <option value="1">BGR (Original TTGO T-Display Default)</option>
            <option value="0">RGB (Alternate Panel)</option>
          </select>
        </div>
        <div><label>Grill Control Safety Lock</label>
          <select id="allowControls">
            <option value="1">Enabled (Hold-to-Confirm on Buttons)</option>
            <option value="0">Read-Only Monitor Lock</option>
          </select>
        </div>
      </div>
      <div class="actions" style="margin-top:6px">
        <button type="submit">Save All Settings</button>
        <span class="msg" id="saveMsg"></span>
      </div>
    </div>
  </form>

  <div class="card" style="margin-bottom:14px">
    <div class="lbl" style="margin-bottom:10px"><span>Device Diagnostics</span></div>
    <div class="stat-list">
      <div class="stat-item"><span>Display LAN IP</span><strong id="stIp">---</strong></div>
      <div class="stat-item"><span>Connected Wi-Fi</span><strong id="stWifi">---</strong></div>
      <div class="stat-item"><span>Discovered Grill IP</span><strong id="stGrillIp">---</strong></div>
      <div class="stat-item"><span>Power Source</span><strong id="stPwr">---</strong></div>
    </div>
  </div>

  <div class="card">
    <div class="lbl" style="margin-bottom:8px"><span>Wireless OTA Firmware Update (16MB Dual-OTA)</span></div>
    <form method="POST" action="/update" enctype="multipart/form-data">
      <div class="actions">
        <input type="file" name="update" accept=".bin" required style="max-width:310px">
        <button type="submit" class="sec">Upload &amp; Flash .bin</button>
      </div>
    </form>
  </div>
</div>

<script>
let cfgLoaded = false;
let autoTabChosen = false;
let savedSsid = '';
let chartSpan = 1;
let latestTargetP1 = 0;
let latestTargets = [0,0,0,0,0];
let latestConnected = false;
let lastHistData = {g:[], p1:[], p2:[], stepSec:10};
let hoverIdx = -1;

function switchTab(tab) {
  const isCook = (tab === 'cook');
  document.getElementById('tabBtnCook').classList.toggle('active', isCook);
  document.getElementById('tabBtnSettings').classList.toggle('active', !isCook);
  document.getElementById('paneCook').classList.toggle('active', isCook);
  document.getElementById('paneSettings').classList.toggle('active', !isCook);
  if (isCook) loadHistory();
}

function fmtElapsed(sec) {
  if (!sec || sec <= 0) return 'IDLE';
  const h = Math.floor(sec / 3600);
  const m = Math.floor((sec % 3600) / 60);
  return 'COOK ' + String(h).padStart(2,'0') + 'h ' + String(m).padStart(2,'0') + 'm';
}

function onSsidSelect() {
  const sel = document.getElementById('wifiSelect');
  const man = document.getElementById('wifiSsidManual');
  if (sel.value === '__manual__') {
    man.style.display = 'block';
    man.focus();
  } else {
    man.style.display = 'none';
  }
}

function populateSsidDropdown(networks) {
  const sel = document.getElementById('wifiSelect');
  const man = document.getElementById('wifiSsidManual');
  const currentChoice = (sel.value && sel.value !== '__manual__') ? sel.value : savedSsid;
  sel.innerHTML = '';

  const seen = new Set();
  if (currentChoice) {
    const o = document.createElement('option');
    o.value = currentChoice;
    o.textContent = currentChoice + ' (saved)';
    sel.appendChild(o);
    seen.add(currentChoice);
  } else {
    const ph = document.createElement('option');
    ph.value = '';
    ph.textContent = networks.length ? '-- Select your 2.4 GHz Wi-Fi --' : '-- No 2.4 GHz networks found --';
    sel.appendChild(ph);
  }

  networks.forEach(n => {
    if (!n.ssid || seen.has(n.ssid)) return;
    seen.add(n.ssid);
    const o = document.createElement('option');
    o.value = n.ssid;
    o.textContent = n.ssid + ' (' + n.rssi + ' dBm)';
    sel.appendChild(o);
  });

  const manualOpt = document.createElement('option');
  manualOpt.value = '__manual__';
  manualOpt.textContent = 'Other / Hidden Network (type manually)...';
  sel.appendChild(manualOpt);

  if (!networks.length && !currentChoice) {
    sel.value = '__manual__';
    man.style.display = 'block';
  } else {
    man.style.display = 'none';
  }
}

async function scanWifi(forceLive) {
  document.getElementById('saveMsg').textContent = forceLive ? 'Scanning 2.4 GHz Wi-Fi (~2s)...' : '';
  try {
    const r = await fetch(forceLive ? '/api/scan?live=1' : '/api/scan');
    const list = await r.json();
    populateSsidDropdown(list);
    if (forceLive) document.getElementById('saveMsg').textContent = 'Found ' + list.length + ' network(s)';
  } catch (e) {
    populateSsidDropdown([]);
  }
}

function setBar(id, val, target, minBase) {
  const el = document.getElementById(id);
  if (!val || val <= 0 || !target || target <= 0) { el.style.width = '0%'; return; }
  const pct = Math.max(3, Math.min(100, ((val - minBase) / Math.max(1, target - minBase)) * 100));
  el.style.width = pct.toFixed(1) + '%';
}

async function refresh() {
  try {
    const r = await fetch('/api/state');
    const d = await r.json();
    const u = d.isF ? '°F' : '°C';
    const minBase = d.isF ? 40 : 4;

    document.getElementById('devTitle').textContent = d.deviceName + (d.ip ? ' (' + d.ip + ')' : '');
    document.getElementById('dot').style.color = !d.connected ? '#ff3b30' : (d.moduleOn ? '#34c759' : '#ffb300');
    document.getElementById('dot').style.background = !d.connected ? '#ff3b30' : (d.moduleOn ? '#34c759' : '#ffb300');
    document.getElementById('cookBadge').textContent = d.apMode ? 'WIFI SETUP' : fmtElapsed(d.cookSec);
    const pwrTxt = d.onBattery ? ('BAT ' + d.batPct + '% (' + d.batV.toFixed(2) + 'V)') : 'USB POWER';
    document.getElementById('pwrBadge').textContent = pwrTxt;

    // On initial load: open Settings tab automatically if in Wi-Fi Setup AP mode, otherwise Cooking tab!
    if (!autoTabChosen) {
      autoTabChosen = true;
      if (d.apMode) {
        switchTab('settings');
        document.getElementById('wifiSetupCard').classList.add('setup-hi');
        document.getElementById('wifiCardTitle').textContent = 'Step 1: Connect T-Display to Home 2.4 GHz Wi-Fi';
      } else {
        switchTab('cook');
      }
    } else if (!d.apMode) {
      document.getElementById('wifiSetupCard').classList.remove('setup-hi');
      document.getElementById('wifiCardTitle').textContent = 'Wi-Fi & Network Configuration';
    }

    document.getElementById('grillIpTag').textContent = d.scanning ? ('SCAN ' + d.scanPct + '%') : (d.smokerIp || 'AUTO');
    document.getElementById('gTemp').textContent = (d.connected && d.grill > 0) ? (d.grill + u) : '---';
    document.getElementById('gSet').textContent = (d.connected && d.set > 0) ? ('Target Set: ' + d.set + u)
      : (d.scanning ? ('Scanning LAN for Pit Boss (' + d.scanPct + '%)...') : (d.smokerIp ? ('Smoker Offline (' + d.smokerIp + ')') : 'Waiting for Pit Boss Auto-Scan...'));
    setBar('gProg', d.connected ? d.grill : 0, d.set, minBase);

    document.getElementById('p1Temp').textContent = (d.connected && d.p1 > 0) ? (d.p1 + u) : '---';
    document.getElementById('p2Temp').textContent = (d.connected && d.p2 > 0) ? (d.p2 + u) : '---';
    document.getElementById('p1Tgt').textContent = d.tgtP1 > 0 ? ('Target: ' + d.tgtP1 + u + (d.slope !== null ? ' | ' + (d.slope>=0?'+':'') + d.slope + '°/hr' : '')) : 'Alert: Off';
    document.getElementById('p2Tgt').textContent = d.tgtP2 > 0 ? ('Target: ' + d.tgtP2 + u) : 'Alert: Off';
    document.getElementById('stallTag').textContent = d.stall ? 'STALL DETECTED' : '';
    setBar('p1Prog', d.connected ? d.p1 : 0, d.tgtP1, minBase);
    setBar('p2Prog', d.connected ? d.p2 : 0, d.tgtP2, minBase);
    latestTargetP1 = d.tgtP1 || 0;
    latestTargets = [0, d.tgtP1||0, d.tgtP2||0, d.tgtP3||0, d.tgtP4||0];
    [1,2,3,4].forEach(n => {
      const t = latestTargets[n];
      const el = document.getElementById('p' + n + 'Tgt');
      if (n >= 2 || t <= 0) el.textContent = t > 0 ? ('Alert: ' + t + u) : 'Tap to set alert';
    });
    document.getElementById('p1Grill').textContent = (d.gP1T > 0) ? ('Grill own probe target: ' + d.gP1T + u) : '';
    latestConnected = !!d.connected;
    const slopeEl = document.getElementById('chartSlopeTag');
    if (d.stall) {
      slopeEl.innerHTML = '<span class="stall-pill">STALL (' + (d.slope>=0?'+':'') + (d.slope||0) + '°/hr)</span>';
    } else if (d.slope !== null && d.connected) {
      slopeEl.textContent = 'P1: ' + (d.slope>=0?'+':'') + d.slope + '°/hr';
    } else {
      slopeEl.textContent = '';
    }

    if (d.connected && (d.p3 > 0 || d.p4 > 0)) {
      document.getElementById('p3Card').style.display = 'block';
      document.getElementById('p4Card').style.display = 'block';
      document.getElementById('p3Temp').textContent = d.p3 > 0 ? (d.p3 + u) : '---';
      document.getElementById('p4Temp').textContent = d.p4 > 0 ? (d.p4 + u) : '---';
    }

    const setPill = (id, on) => document.getElementById(id).className = 'pill' + (d.connected && on ? ' on' : '');
    setPill('rFan', d.fan); setPill('rAug', d.motor); setPill('rIgn', d.hot); setPill('rLgt', d.light); setPill('rPrm', d.prime);

    const eb = document.getElementById('errBox');
    if (d.alarm || d.err) {
      eb.style.display = 'flex';
      document.getElementById('errText').textContent = d.alarm || d.err;
    } else {
      eb.style.display = 'none';
    }

    // Diagnostics in Settings
    document.getElementById('stIp').textContent = d.ip || '---';
    document.getElementById('stWifi').textContent = (d.wifiSsid || 'Unconfigured') + (d.rssi ? (' (' + d.rssi + ' dBm)') : '');
    document.getElementById('stGrillIp').textContent = d.smokerIp || (d.scanning ? 'Scanning...' : 'Auto-Discover');
    document.getElementById('stPwr').textContent = pwrTxt;

    if (!cfgLoaded) {
      cfgLoaded = true;
      savedSsid = d.wifiSsid || '';
      document.getElementById('smokerIp').value = d.smokerIp || '';
      document.getElementById('autoDiscover').value = d.autoDisc ? '1' : '0';
      document.getElementById('deviceName').value = d.deviceName || '';
      document.getElementById('pollMs').value = d.pollMs || 3000;
      document.getElementById('targetP1').value = d.tgtP1;
      document.getElementById('targetP2').value = d.tgtP2;
      document.getElementById('lowGrillAlarm').value = d.lowPit;
      document.getElementById('highGrillAlarm').value = d.hiPit;
      document.getElementById('brightness').value = d.bright;
      document.getElementById('battSleepSec').value = d.bsleep;
      document.getElementById('orient').value = d.flip ? '1' : '0';
      document.getElementById('bgrColor').value = d.bgr ? '1' : '0';
      document.getElementById('allowControls').value = d.ctrls ? '1' : '0';
      scanWifi(false);
    } else if (d.smokerIp && !document.getElementById('smokerIp').value) {
      document.getElementById('smokerIp').value = d.smokerIp;
    }
    loadHistory();
  } catch (e) {}
}

function setSpan(s) {
  chartSpan = s;
  [0,1,2].forEach(i => {
    document.getElementById('span'+i).style.borderColor = (i === s) ? 'var(--orange)' : 'var(--border)';
  });
  loadHistory();
}

async function loadHistory() {
  if (!document.getElementById('paneCook').classList.contains('active')) return;
  try {
    const r = await fetch('/api/history?span=' + chartSpan);
    lastHistData = await r.json();
    drawCanvasChart();
  } catch (e) {
    drawCanvasChart();
  }
}

function fmtAgo(sec) {
  if (sec <= 5) return 'Now';
  if (sec < 90) return '-' + Math.round(sec) + 's';
  if (sec < 5400) return '-' + Math.round(sec / 60) + 'm';
  return '-' + (sec / 3600).toFixed(1) + 'h';
}

function drawCanvasChart() {
  const canvas = document.getElementById('trendCanvas');
  if (!canvas) return;
  const rect = canvas.parentElement.getBoundingClientRect();
  const W = Math.max(300, Math.floor(rect.width || 600));
  const H = Math.max(150, Math.floor(rect.height || 195));
  const dpr = window.devicePixelRatio || 1;
  if (canvas.width !== W * dpr || canvas.height !== H * dpr) {
    canvas.width = W * dpr;
    canvas.height = H * dpr;
  }
  const ctx = canvas.getContext('2d');
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  ctx.clearRect(0, 0, W, H);

  const g = lastHistData.g || [];
  const p1 = lastHistData.p1 || [];
  const p2 = lastHistData.p2 || [];
  const stepSec = lastHistData.stepSec || 10;
  const padL = 44, padR = 18, padT = 16, padB = 26;
  const plotW = W - padL - padR, plotH = H - padT - padB;

  const hasAnyValue = [g, p1, p2].some(arr => arr.some(v => v > 0));
  if (!hasAnyValue) {
    // Draw subtle background grid + helpful status message
    ctx.strokeStyle = '#232634';
    ctx.lineWidth = 1;
    for (let k = 0; k <= 2; k++) {
      const y = padT + (k * plotH) / 2;
      ctx.beginPath(); ctx.moveTo(padL, y); ctx.lineTo(W - padR, y); ctx.stroke();
    }
    ctx.fillStyle = '#9095a8';
    ctx.font = '600 13px -apple-system,Segoe UI,sans-serif';
    ctx.textAlign = 'center';
    ctx.fillText(latestConnected ? 'Collecting initial temperature readings...' : 'Smoker Offline — Graph starts automatically when Pit Boss connects', W / 2, H / 2 - 4);
    ctx.fillStyle = '#5e6378';
    ctx.font = '12px -apple-system,Segoe UI,sans-serif';
    ctx.fillText('Pit, Probe 1 & Probe 2 trends + Brisket Stall detection will plot here live', W / 2, H / 2 + 16);
    return;
  }

  let minV = 999, maxV = 0;
  [g, p1, p2].forEach(arr => arr.forEach(v => { if (v > 0) { minV = Math.min(minV, v); maxV = Math.max(maxV, v); } }));
  if (latestTargetP1 > 0) maxV = Math.max(maxV, latestTargetP1);
  if (minV > maxV) { minV = 70; maxV = 275; }
  minV = Math.max(0, Math.floor(minV / 25) * 25 - 10);
  maxV = Math.ceil(maxV / 25) * 25 + 15;
  if (maxV - minV < 50) maxV = minV + 50;

  const n = g.length;
  const mapX = i => (n <= 1) ? (padL + plotW) : (padL + (i / (n - 1)) * plotW);
  const mapY = v => padT + plotH - ((v - minV) / (maxV - minV)) * plotH;

  // Horizontal grid lines + Y temperature labels
  ctx.font = '11px -apple-system,Segoe UI,sans-serif';
  ctx.textAlign = 'right';
  for (let k = 0; k <= 3; k++) {
    const val = Math.round(minV + ((maxV - minV) * (3 - k)) / 3);
    const y = padT + (k * plotH) / 3;
    ctx.strokeStyle = '#252836';
    ctx.setLineDash([4, 4]);
    ctx.beginPath(); ctx.moveTo(padL, y); ctx.lineTo(W - padR, y); ctx.stroke();
    ctx.setLineDash([]);
    ctx.fillStyle = '#9095a8';
    ctx.fillText(val + '°', padL - 7, y + 4);
  }

  // X-axis elapsed time labels
  const totalSec = Math.max(stepSec, (n - 1) * stepSec);
  ctx.textAlign = 'center';
  ctx.fillStyle = '#757a90';
  [0, 0.5, 1].forEach(frac => {
    const x = padL + frac * plotW;
    const ago = (1 - frac) * totalSec;
    ctx.fillText(fmtAgo(ago), x, H - 7);
  });

  // Probe 1 Target dashed line
  if (latestTargetP1 >= minV && latestTargetP1 <= maxV) {
    const ty = mapY(latestTargetP1);
    ctx.strokeStyle = 'rgba(56,189,248,0.5)';
    ctx.lineWidth = 1.5;
    ctx.setLineDash([6, 4]);
    ctx.beginPath(); ctx.moveTo(padL, ty); ctx.lineTo(W - padR, ty); ctx.stroke();
    ctx.setLineDash([]);
  }

  // Plot series helper (handles single initial sample cleanly as a full horizontal live trace + dot)
  const plotSeries = (arr, color) => {
    ctx.strokeStyle = color;
    ctx.fillStyle = color;
    ctx.lineWidth = 2.6;
    ctx.lineJoin = 'round';
    ctx.lineCap = 'round';

    if (arr.length === 1 && arr[0] > 0) {
      const y = mapY(arr[0]);
      ctx.beginPath(); ctx.moveTo(padL, y); ctx.lineTo(padL + plotW, y); ctx.stroke();
      ctx.beginPath(); ctx.arc(padL + plotW, y, 4, 0, Math.PI * 2); ctx.fill();
      return;
    }

    let started = false;
    let lastX = 0, lastY = 0;
    ctx.beginPath();
    for (let i = 0; i < arr.length; i++) {
      if (arr[i] <= 0) { started = false; continue; }
      const x = mapX(i), y = mapY(arr[i]);
      if (!started) { ctx.moveTo(x, y); started = true; }
      else { ctx.lineTo(x, y); }
      lastX = x; lastY = y;
    }
    ctx.stroke();
    if (lastX > 0) {
      ctx.beginPath(); ctx.arc(lastX, lastY, 3.8, 0, Math.PI * 2); ctx.fill();
    }
  };

  plotSeries(g, '#ff5722');
  plotSeries(p2, '#34c759');
  plotSeries(p1, '#38bdf8');

  // Interactive hover/touch crosshair & readout banner
  if (hoverIdx >= 0 && hoverIdx < n) {
    const hx = mapX(hoverIdx);
    ctx.strokeStyle = 'rgba(255,255,255,0.28)';
    ctx.lineWidth = 1;
    ctx.beginPath(); ctx.moveTo(hx, padT); ctx.lineTo(hx, padT + plotH); ctx.stroke();

    const ago = (n - 1 - hoverIdx) * stepSec;
    let tip = fmtAgo(ago);
    if (g[hoverIdx] > 0)  tip += '  Pit: ' + g[hoverIdx] + '°';
    if (p1[hoverIdx] > 0) tip += '  P1: ' + p1[hoverIdx] + '°';
    if (p2[hoverIdx] > 0) tip += '  P2: ' + p2[hoverIdx] + '°';

    ctx.font = '600 11px -apple-system,Segoe UI,sans-serif';
    const tw = ctx.measureText(tip).width + 14;
    const tx = Math.min(W - padR - tw, Math.max(padL, hx - tw / 2));
    ctx.fillStyle = 'rgba(27,29,36,0.92)';
    ctx.strokeStyle = '#ff5722';
    ctx.beginPath();
    if (ctx.roundRect) ctx.roundRect(tx, 4, tw, 20, 5); else ctx.rect(tx, 4, tw, 20);
    ctx.fill(); ctx.stroke();
    ctx.fillStyle = '#fafafa';
    ctx.textAlign = 'left';
    ctx.fillText(tip, tx + 7, 18);
  }
}

(function initChartEvents() {
  const cv = document.getElementById('trendCanvas');
  if (!cv) return;
  const onMove = (clientX) => {
    const g = lastHistData.g || [];
    if (g.length < 1) return;
    const r = cv.getBoundingClientRect();
    const padL = 44, padR = 18;
    const plotW = Math.max(1, r.width - padL - padR);
    const frac = Math.min(1, Math.max(0, (clientX - r.left - padL) / plotW));
    hoverIdx = Math.round(frac * Math.max(0, g.length - 1));
    drawCanvasChart();
  };
  cv.addEventListener('mousemove', e => onMove(e.clientX));
  cv.addEventListener('mouseleave', () => { hoverIdx = -1; drawCanvasChart(); });
  cv.addEventListener('touchstart', e => { if (e.touches[0]) onMove(e.touches[0].clientX); }, {passive:true});
  cv.addEventListener('touchmove', e => { if (e.touches[0]) onMove(e.touches[0].clientX); }, {passive:true});
})();

window.addEventListener('resize', drawCanvasChart);

async function editProbe(n) {
  const cur = latestTargets[n] || '';
  const v = prompt('Probe ' + n + ' alert temperature.\n\nThis only sets an alert on this display. It does NOT change the grill.\nEnter 0 to turn the alert off:', cur);
  if (v === null) return;
  const t = parseInt(v, 10);
  if (isNaN(t) || t < 0 || t > 500) { alert('Enter a number from 0 to 500'); return; }
  await fetch('/api/config', {method:'POST', body: new URLSearchParams({['tgt_p' + n]: t})});
  refresh();
}

function applyPreset(temp) {
  document.getElementById('targetP1').value = temp;
  saveCookTargets();
}

async function saveCookTargets(ev) {
  if (ev) ev.preventDefault();
  const body = new URLSearchParams({
    tgt_p1: document.getElementById('targetP1').value,
    tgt_p2: document.getElementById('targetP2').value,
    low_grl: document.getElementById('lowGrillAlarm').value,
    hi_grl: document.getElementById('highGrillAlarm').value
  });
  const r = await fetch('/api/config', {method:'POST', body});
  const res = await r.json();
  document.getElementById('cookSaveMsg').textContent = res.msg || 'Cook alerts updated!';
  setTimeout(() => document.getElementById('cookSaveMsg').textContent = '', 2500);
  refresh();
}

async function saveSettings(ev) {
  ev.preventDefault();
  const sel = document.getElementById('wifiSelect').value;
  const ssid = (sel === '__manual__') ? document.getElementById('wifiSsidManual').value.trim() : sel.trim();
  if (!ssid) {
    document.getElementById('saveMsg').textContent = 'Please select or enter a Wi-Fi SSID';
    return;
  }
  savedSsid = ssid;
  const body = new URLSearchParams({
    ssid,
    wpass: document.getElementById('wifiPass').value,
    smk_ip: document.getElementById('smokerIp').value,
    smk_pw: document.getElementById('smokerPass').value,
    autodisc: document.getElementById('autoDiscover').value,
    dev_name: document.getElementById('deviceName').value,
    poll_ms: document.getElementById('pollMs').value,
    bright: document.getElementById('brightness').value,
    bsleep: document.getElementById('battSleepSec').value,
    flip: document.getElementById('orient').value,
    bgr: document.getElementById('bgrColor').value,
    ctrls: document.getElementById('allowControls').value
  });
  document.getElementById('saveMsg').textContent = 'Saving settings...';
  const r = await fetch('/api/config', {method:'POST', body});
  const res = await r.json();
  document.getElementById('saveMsg').textContent = res.msg || 'Saved!';
  document.getElementById('wifiPass').value = '';
  document.getElementById('smokerPass').value = '';
}

async function findSmoker() {
  document.getElementById('saveMsg').textContent = 'Scanning LAN for Pit Boss (~5s)...';
  await fetch('/api/discover', {method:'POST'});
}

async function sendCmd(action, val=0) {
  const r = await fetch('/api/cmd', {method:'POST', body: new URLSearchParams({action, val})});
  const res = await r.json();
  document.getElementById('cmdMsg').textContent = res.msg || 'Sent';
  setTimeout(() => document.getElementById('cmdMsg').textContent = '', 2500);
}

function quickPit(temp) {
  document.getElementById('quickSet').value = temp;
  sendCmd('set_temp', temp);
}

function sendSetTemp() {
  const v = parseInt(document.getElementById('quickSet').value, 10);
  if (v >= 80 && v <= 500) sendCmd('set_temp', v);
}

function confirmRelight() {
  const ok = confirm(
    'SAFETY WARNING BEFORE RELIGHTING:\n\n' +
    '1. Open the grill lid and inspect the firepot first! Relighting an overflowing firepot after a flameout can cause a dense-smoke flash/backdraft.\n' +
    '2. Note: Newer UL-locked Pit Boss control boards may ignore remote Power-On (FE0101FF) and require pressing the physical button.\n\n' +
    'Confirm firepot is clear & lid is open — send Power On / Relight signal?'
  );
  if (ok) sendCmd('power_on');
}

function confirmPowerOff() {
  if (confirm('Send Power-Off command to the Pit Boss smoker?')) {
    sendCmd('power_off');
  }
}

let primingActive = false;
function startPrime(ev) {
  if (ev) ev.preventDefault();
  if (primingActive) return;
  primingActive = true;
  const btn = document.getElementById('btnPrime');
  btn.style.borderColor = 'var(--orange)';
  btn.style.color = 'var(--amber)';
  btn.textContent = 'Priming Auger...';
  sendCmd('prime_on');
}

function stopPrime() {
  if (!primingActive) return;
  primingActive = false;
  const btn = document.getElementById('btnPrime');
  btn.style.borderColor = '';
  btn.style.color = '';
  btn.textContent = 'Hold to Prime';
  sendCmd('prime_off');
}

setInterval(refresh, 2500);
refresh();
</script>
</body>
</html>
)rawliteral";

class WebPortalManager {
public:
  WebServer server{80};
  DNSServer dnsServer;
  bool apActive = false;
  bool mdnsStarted = false;
  String cachedScanJson = "[]";

  bool wifiChanged = false;
  bool displayChanged = false;
  bool pendingMcuCmd = false;
  bool pendingLanScan = false;
  bool primeDeadmanActive = false;
  uint32_t primeStopDeadlineMs = 0;
  char pendingMcuCmdHex[20] = {0};

  void begin(ConfigStore& store, SmokerState& stateRef,
             CookTracker& trackerRef, PowerAndButtons& pbRef,
             volatile bool& scanningRef, volatile uint8_t& scanPctRef) {
    pStore = &store;
    pState = &stateRef;
    pTracker = &trackerRef;
    pPb = &pbRef;
    pScanning = &scanningRef;
    pScanPct = &scanPctRef;

    server.on("/", HTTP_GET, [this]() {
      server.send_P(200, "text/html", WEB_UI_HTML);
    });

    auto redirectRoot = [this]() {
      server.sendHeader("Location", "http://192.168.4.1/", true);
      server.send(302, "text/plain", "");
    };
    server.on("/generate_204", redirectRoot);
    server.on("/hotspot-detect.html", redirectRoot);
    server.on("/connecttest.txt", redirectRoot);
    server.on("/ncsi.txt", redirectRoot);

    server.on("/api/state", HTTP_GET, [this]() { handleApiState(); });
    server.on("/api/history", HTTP_GET, [this]() { handleApiHistory(); });
    server.on("/api/scan", HTTP_GET, [this]() { handleApiScan(); });
    server.on("/api/config", HTTP_POST, [this]() { handleApiConfig(); });
    server.on("/api/cmd", HTTP_POST, [this]() { handleApiCmd(); });
    server.on("/api/discover", HTTP_POST, [this]() {
      pendingLanScan = true;
      server.send(200, "application/json", "{\"ok\":true,\"msg\":\"Scanning LAN for Pit Boss...\"}");
    });

    server.on("/update", HTTP_POST, [this]() {
      bool ok = !Update.hasError();
      server.sendHeader("Connection", "close");
      server.send(200, "text/html",
                  ok ? "<h3>OTA Update Successful! Rebooting T-Display...</h3><script>setTimeout(()=>location.href='/',6000)</script>"
                     : "<h3>OTA Update Failed!</h3><a href='/'>Back</a>");
      delay(400);
      if (ok) ESP.restart();
    }, [this]() {
      HTTPUpload& upload = server.upload();
      if (upload.status == UPLOAD_FILE_START) {
        Update.begin(UPDATE_SIZE_UNKNOWN);
      } else if (upload.status == UPLOAD_FILE_WRITE) {
        Update.write(upload.buf, upload.currentSize);
      } else if (upload.status == UPLOAD_FILE_END) {
        Update.end(true);
      }
    });

    server.onNotFound([this, redirectRoot]() {
      if (apActive && WiFi.status() != WL_CONNECTED) redirectRoot();
      else server.send(404, "text/plain", "Not Found");
    });

    server.begin();
  }

  void performWifiScan() {
    int n = WiFi.scanNetworks(false, false);
    if (n <= 0) {
      WiFi.scanDelete();
      return;
    }
    int order[48];
    int count = min(n, 48);
    for (int i = 0; i < count; ++i) order[i] = i;
    for (int i = 0; i < count - 1; ++i) {
      for (int j = i + 1; j < count; ++j) {
        if (WiFi.RSSI(order[j]) > WiFi.RSSI(order[i])) {
          int tmp = order[i]; order[i] = order[j]; order[j] = tmp;
        }
      }
    }
    String json = "[";
    bool first = true;
    for (int k = 0; k < count; ++k) {
      int i = order[k];
      String ssid = WiFi.SSID(i);
      if (ssid.length() == 0) continue;
      if (!first) json += ",";
      first = false;
      json += "{\"ssid\":\"" + jsonEscape(ssid.c_str()) + "\",\"rssi\":" + String(WiFi.RSSI(i)) + "}";
    }
    json += "]";
    WiFi.scanDelete();
    cachedScanJson = json;
  }

  void startSetupAp() {
    if (apActive) return;
    WiFi.mode(WIFI_AP_STA);
    WiFi.disconnect(false);
    delay(60);
    performWifiScan();

    char apName[32];
    snprintf(apName, sizeof(apName), "PitBoss-Setup-%04X", (unsigned)((ESP.getEfuseMac() >> 24) & 0xFFFF));
    WiFi.softAP(apName);
    delay(100);
    dnsServer.start(53, "*", IPAddress(192, 168, 4, 1));
    apActive = true;
  }

  void stopSetupAp() {
    if (!apActive) return;
    dnsServer.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    apActive = false;
  }

  void handle() {
    if (apActive) dnsServer.processNextRequest();
    server.handleClient();

    // Deadman safety shutoff: never allow web Auger Prime to stay latched > 12 seconds
    if (primeDeadmanActive && (int32_t)(millis() - primeStopDeadlineMs) >= 0) {
      primeDeadmanActive = false;
      strlcpy(pendingMcuCmdHex, PitBossCommands::makePrimeCmd(false), sizeof(pendingMcuCmdHex));
      pendingMcuCmd = true;
    }

    if (!mdnsStarted && WiFi.status() == WL_CONNECTED && pStore) {
      if (MDNS.begin(pStore->cfg.deviceName)) {
        MDNS.addService("http", "tcp", 80);
        mdnsStarted = true;
      }
    }
  }

private:
  ConfigStore* pStore = nullptr;
  SmokerState* pState = nullptr;
  CookTracker* pTracker = nullptr;
  PowerAndButtons* pPb = nullptr;
  volatile bool* pScanning = nullptr;
  volatile uint8_t* pScanPct = nullptr;

  static String jsonEscape(const char* s) {
    String out;
    while (s && *s) {
      char c = *s++;
      if (c == '"' || c == '\\') { out += '\\'; out += c; }
      else if ((uint8_t)c >= 0x20) out += c;
    }
    return out;
  }

  void handleApiHistory() {
    int span = server.hasArg("span") ? server.arg("span").toInt() : 1;
    uint32_t stepSec = 10;
    const HistoryRing& ring = pTracker->activeRingForSpan(span, &stepSec);
    String g = "[", p1 = "[", p2 = "[";
    int n = ring.count;
    for (int i = 0; i < n; ++i) {
      if (i > 0) { g += ","; p1 += ","; p2 += ","; }
      const TempSample& s = ring.getOldestToNewest(i);
      g  += String(s.grill);
      p1 += String(s.p1);
      p2 += String(s.p2);
    }
    // Always append current live smoker reading so the rightmost point is instant
    if (pState && pState->isConnected && (pState->grillTemp > 0 || pState->p1Temp > 0 || pState->p2Temp > 0)) {
      if (n > 0) { g += ","; p1 += ","; p2 += ","; }
      g  += String(pState->grillTemp);
      p1 += String(pState->p1Temp);
      p2 += String(pState->p2Temp);
    }
    g += "]"; p1 += "]"; p2 += "]";
    server.send(200, "application/json",
                "{\"stepSec\":" + String(stepSec) + ",\"g\":" + g + ",\"p1\":" + p1 + ",\"p2\":" + p2 + "}");
  }

  void handleApiState() {
    const AppConfig& c = pStore->cfg;
    const SmokerState& s = *pState;
    bool wifiOk = (WiFi.status() == WL_CONNECTED);
    bool inPureSetup = (apActive && !wifiOk);
    String ipStr = wifiOk ? WiFi.localIP().toString() : String("192.168.4.1");

    String alarmTxt = "";
    if (pTracker->alarmActive) {
      alarmTxt = String(pTracker->alarmTitle) + " - " + String(pTracker->alarmDetail);
      alarmTxt.replace("\x7F", "°");
    }
    const char* errTxt = s.isConnected ? s.primaryErrorText() : nullptr;
    uint32_t cookSec = (s.isConnected && s.recipeTimeSec > 0) ? s.recipeTimeSec : pTracker->elapsedCookSeconds();

    String json = "{";
    json += "\"apMode\":" + String(inPureSetup ? "true" : "false") + ",";
    json += "\"scanning\":" + String((pScanning && *pScanning) ? "true" : "false") + ",";
    json += "\"scanPct\":" + String(pScanPct ? (int)(*pScanPct) : 0) + ",";
    json += "\"autoDisc\":" + String(c.autoDiscover ? "true" : "false") + ",";
    json += "\"connected\":" + String(s.isConnected ? "true" : "false") + ",";
    json += "\"moduleOn\":" + String(s.moduleIsOn ? "true" : "false") + ",";
    json += "\"isF\":" + String(s.isFahrenheit ? "true" : "false") + ",";
    json += "\"grill\":" + String(s.grillTemp) + ",";
    json += "\"set\":" + String(s.grillSetTemp) + ",";
    json += "\"p1\":" + String(s.p1Temp) + ",";
    json += "\"p2\":" + String(s.p2Temp) + ",";
    json += "\"p3\":" + String(s.p3Temp) + ",";
    json += "\"p4\":" + String(s.p4Temp) + ",";
    json += "\"fan\":" + String(s.fanState ? "true" : "false") + ",";
    json += "\"hot\":" + String(s.hotState ? "true" : "false") + ",";
    json += "\"motor\":" + String(s.motorState ? "true" : "false") + ",";
    json += "\"light\":" + String(s.lightState ? "true" : "false") + ",";
    json += "\"prime\":" + String(s.primeState ? "true" : "false") + ",";
    json += "\"cookSec\":" + String(cookSec) + ",";
    json += "\"onBattery\":" + String(pPb->isOnBattery ? "true" : "false") + ",";
    json += "\"batPct\":" + String(pPb->batteryPct) + ",";
    json += "\"batV\":" + String(pPb->batteryVolts, 2) + ",";
    json += "\"rssi\":" + String(wifiOk ? WiFi.RSSI() : 0) + ",";
    json += "\"stall\":" + String(pTracker->isInStall ? "true" : "false") + ",";
    json += "\"slope\":" + (pTracker->hasP1Slope ? String(pTracker->p1SlopePerHr) : String("null")) + ",";
    json += "\"alarm\":\"" + jsonEscape(alarmTxt.c_str()) + "\",";
    json += "\"err\":\"" + jsonEscape(errTxt ? errTxt : "") + "\",";
    json += "\"ip\":\"" + ipStr + "\",";
    json += "\"wifiSsid\":\"" + jsonEscape(c.wifiSsid) + "\",";
    json += "\"smokerIp\":\"" + jsonEscape(c.smokerIp) + "\",";
    json += "\"deviceName\":\"" + jsonEscape(c.deviceName) + "\",";
    json += "\"pollMs\":" + String(c.pollIntervalMs) + ",";
    json += "\"tgtP1\":" + String(c.targetP1) + ",";
    json += "\"tgtP2\":" + String(c.targetP2) + ",";
    json += "\"tgtP3\":" + String(c.targetP3) + ",";
    json += "\"tgtP4\":" + String(c.targetP4) + ",";
    json += "\"gP1T\":" + String(s.p1Target) + ",";
    json += "\"lowPit\":" + String(c.lowGrillAlarm) + ",";
    json += "\"hiPit\":" + String(c.highGrillAlarm) + ",";
    json += "\"bright\":" + String(c.brightness) + ",";
    json += "\"bsleep\":" + String(c.battSleepSec) + ",";
    json += "\"flip\":" + String(c.flipScreen ? "true" : "false") + ",";
    json += "\"bgr\":" + String(c.bgrColor ? "true" : "false") + ",";
    json += "\"ctrls\":" + String(c.allowControls ? "true" : "false");
    json += "}";

    server.send(200, "application/json", json);
  }

  void handleApiScan() {
    bool forceLive = server.hasArg("live") || (cachedScanJson == "[]");
    if (forceLive) {
      performWifiScan();
    }
    server.send(200, "application/json", cachedScanJson);
  }

  void handleApiConfig() {
    AppConfig& c = pStore->cfg;
    if (server.hasArg("ssid")) {
      String newSsid = server.arg("ssid");
      newSsid.trim();
      if (newSsid.length() > 0) {
        if (newSsid != String(c.wifiSsid) || WiFi.status() != WL_CONNECTED) {
          strlcpy(c.wifiSsid, newSsid.c_str(), sizeof(c.wifiSsid));
          wifiChanged = true;
        }
      }
    }
    if (server.hasArg("wpass") && server.arg("wpass").length() > 0) {
      strlcpy(c.wifiPass, server.arg("wpass").c_str(), sizeof(c.wifiPass));
      wifiChanged = true;
    }
    if (server.hasArg("smk_ip")) {
      String ip = server.arg("smk_ip");
      ip.trim();
      strlcpy(c.smokerIp, ip.c_str(), sizeof(c.smokerIp));
      if (ip.length() == 0) pendingLanScan = true;
    }
    if (server.hasArg("autodisc")) c.autoDiscover = (server.arg("autodisc").toInt() == 1);
    if (server.hasArg("smk_pw") && server.arg("smk_pw").length() > 0) {
      strlcpy(c.smokerPass, server.arg("smk_pw").c_str(), sizeof(c.smokerPass));
    }
    if (server.hasArg("dev_name") && server.arg("dev_name").length() > 0) {
      String dn = server.arg("dev_name");
      dn.trim();
      strlcpy(c.deviceName, dn.c_str(), sizeof(c.deviceName));
    }
    if (server.hasArg("poll_ms")) c.pollIntervalMs = (uint16_t)constrain(server.arg("poll_ms").toInt(), 1500, 30000);
    if (server.hasArg("tgt_p1"))  c.targetP1 = (int16_t)server.arg("tgt_p1").toInt();
    if (server.hasArg("tgt_p2"))  c.targetP2 = (int16_t)server.arg("tgt_p2").toInt();
    if (server.hasArg("tgt_p3"))  c.targetP3 = (int16_t)server.arg("tgt_p3").toInt();
    if (server.hasArg("tgt_p4"))  c.targetP4 = (int16_t)server.arg("tgt_p4").toInt();
    if (server.hasArg("low_grl")) c.lowGrillAlarm = (int16_t)server.arg("low_grl").toInt();
    if (server.hasArg("hi_grl"))  c.highGrillAlarm = (int16_t)server.arg("hi_grl").toInt();
    if (server.hasArg("bright"))  c.brightness = (uint8_t)constrain(server.arg("bright").toInt(), 20, 255);
    if (server.hasArg("bsleep"))  c.battSleepSec = (uint16_t)constrain(server.arg("bsleep").toInt(), 0, 3600);
    if (server.hasArg("flip"))    c.flipScreen = (server.arg("flip").toInt() == 1);
    if (server.hasArg("bgr"))     c.bgrColor = (server.arg("bgr").toInt() == 1);
    if (server.hasArg("ctrls"))   c.allowControls = (server.arg("ctrls").toInt() == 1);

    pStore->save();
    displayChanged = true;

    server.send(200, "application/json",
                wifiChanged ? "{\"ok\":true,\"msg\":\"Saved! Connecting to Wi-Fi...\"}"
                            : "{\"ok\":true,\"msg\":\"Saved!\"}");
  }

  void handleApiCmd() {
    String action = server.arg("action");
    if (action == "ack") {
      pTracker->acknowledgeAlarm();
      server.send(200, "application/json", "{\"ok\":true,\"msg\":\"Alarm dismissed\"}");
      return;
    }
    if (!pStore->cfg.allowControls) {
      server.send(403, "application/json", "{\"ok\":false,\"msg\":\"Controls are locked in Settings\"}");
      return;
    }
    if (!pState->isConnected) {
      server.send(400, "application/json", "{\"ok\":false,\"msg\":\"Smoker offline\"}");
      return;
    }
    if (action == "light") {
      strlcpy(pendingMcuCmdHex, PitBossCommands::makeLightCmd(!pState->lightState), sizeof(pendingMcuCmdHex));
      pendingMcuCmd = true;
      server.send(200, "application/json", "{\"ok\":true,\"msg\":\"Light toggle queued\"}");
      return;
    }
    if (action == "set_temp") {
      int temp = server.arg("val").toInt();
      PitBossCommands::makeSetGrillTemp(temp, pendingMcuCmdHex);
      pendingMcuCmd = true;
      server.send(200, "application/json", "{\"ok\":true,\"msg\":\"Set temperature queued\"}");
      return;
    }
    if (action == "power_on") {
      strlcpy(pendingMcuCmdHex, PitBossCommands::makePowerOnCmd(), sizeof(pendingMcuCmdHex));
      pendingMcuCmd = true;
      server.send(200, "application/json", "{\"ok\":true,\"msg\":\"Power-on / Relight (FE0101FF) sent\"}");
      return;
    }
    if (action == "power_off") {
      primeDeadmanActive = false;
      strlcpy(pendingMcuCmdHex, PitBossCommands::makePowerOffCmd(), sizeof(pendingMcuCmdHex));
      pendingMcuCmd = true;
      server.send(200, "application/json", "{\"ok\":true,\"msg\":\"Power-off command queued\"}");
      return;
    }
    if (action == "prime_on") {
      primeDeadmanActive = true;
      primeStopDeadlineMs = millis() + 12000UL; // 12s max deadman cutoff
      strlcpy(pendingMcuCmdHex, PitBossCommands::makePrimeCmd(true), sizeof(pendingMcuCmdHex));
      pendingMcuCmd = true;
      server.send(200, "application/json", "{\"ok\":true,\"msg\":\"Auger prime ON (release to stop)\"}");
      return;
    }
    if (action == "prime_off") {
      primeDeadmanActive = false;
      strlcpy(pendingMcuCmdHex, PitBossCommands::makePrimeCmd(false), sizeof(pendingMcuCmdHex));
      pendingMcuCmd = true;
      server.send(200, "application/json", "{\"ok\":true,\"msg\":\"Auger prime stopped\"}");
      return;
    }
    server.send(400, "application/json", "{\"ok\":false,\"msg\":\"Unknown command\"}");
  }
};
