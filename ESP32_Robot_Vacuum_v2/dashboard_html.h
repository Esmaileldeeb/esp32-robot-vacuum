// Wi-Fi console page, served by the robot at http://192.168.4.1
// Generated from dashboard.html by tools/embed_dashboard.py. Edit the HTML, then run the script.
#pragma once
#include <Arduino.h>

const char DASHBOARD_HTML[] PROGMEM = R"HTMLPAGE(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<meta name="theme-color" content="#070a0f">
<title>Robot Vacuum Console</title>
<style>
:root{
  --bg:#070a0f; --panel:#0e131c; --panel2:#121926; --line:#1c2635;
  --txt:#e6edf6; --dim:#8296ae; --faint:#55657a;
  --cyan:#22d3ee; --green:#34d399; --amber:#fbbf24; --red:#f87171; --violet:#a78bfa;
  --mono:ui-monospace,"SF Mono",Menlo,Consolas,monospace;
}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;padding:0;background:var(--bg);color:var(--txt);
  font-family:system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;font-size:15px}
body{padding:0 0 106px}
h2{font-size:11px;letter-spacing:.14em;text-transform:uppercase;color:var(--faint);
  margin:0 0 12px;font-weight:600}

/* ---------- header ---------- */
header{position:sticky;top:0;z-index:30;background:rgba(7,10,15,.88);
  backdrop-filter:blur(14px);border-bottom:1px solid var(--line);padding:11px 14px}
.hrow{display:flex;align-items:center;gap:10px;flex-wrap:wrap}
.brand{font-weight:700;font-size:15px;letter-spacing:-.01em;margin-right:auto;
  display:flex;align-items:center;gap:9px}
.dot{width:8px;height:8px;border-radius:50%;background:var(--red);flex:0 0 auto}
.dot.live{background:var(--green);box-shadow:0 0 0 4px rgba(52,211,153,.16);
  animation:pulse 2s infinite}
@keyframes pulse{50%{box-shadow:0 0 0 8px rgba(52,211,153,0)}}
.pill{font:600 11px/1 var(--mono);letter-spacing:.06em;padding:6px 10px;border-radius:999px;
  background:var(--panel2);border:1px solid var(--line);color:var(--dim);white-space:nowrap}
.pill.on{color:var(--cyan);border-color:rgba(34,211,238,.4);background:rgba(34,211,238,.1)}
.pill.ok{color:var(--green);border-color:rgba(52,211,153,.4);background:rgba(52,211,153,.1)}
.pill.warn{color:var(--amber);border-color:rgba(251,191,36,.4);background:rgba(251,191,36,.1)}
.pill.bad{color:var(--red);border-color:rgba(248,113,113,.45);background:rgba(248,113,113,.12)}

/* ---------- layout ---------- */
.wrap{max-width:1180px;margin:0 auto;padding:14px;display:grid;gap:14px;
  grid-template-columns:minmax(0,1fr)}
.grid2{display:grid;gap:14px;grid-template-columns:minmax(0,1fr)}
@media(min-width:900px){.grid2{grid-template-columns:minmax(0,340px) minmax(0,1fr)}}
.card{background:var(--panel);border:1px solid var(--line);border-radius:14px;padding:16px}

/* ---------- radar ---------- */
.radar{display:block;width:100%;height:auto;max-height:330px}

/* ---------- sensor bars ---------- */
.sens{display:grid;gap:11px;grid-template-columns:minmax(0,1fr)}
.srow{display:grid;grid-template-columns:40px minmax(0,1fr) 74px;align-items:center;gap:10px}
.slab{font:700 12px/1 var(--mono);color:var(--dim);letter-spacing:.08em}
.track{height:10px;border-radius:6px;background:#0a0f17;border:1px solid var(--line);
  overflow:hidden;position:relative}
.fill{height:100%;width:0%;border-radius:5px;transition:width .18s linear,background .2s}
.sval{font:700 15px/1 var(--mono);text-align:right;color:var(--txt)}
.sval small{font-size:10px;color:var(--faint);font-weight:500;margin-left:2px}
.sval.stale{color:var(--red)}

/* ---------- stat tiles ---------- */
.tiles{display:grid;gap:10px;grid-template-columns:repeat(2,minmax(0,1fr))}
@media(min-width:640px){.tiles{grid-template-columns:repeat(4,minmax(0,1fr))}}
.tile{background:var(--panel2);border:1px solid var(--line);border-radius:11px;padding:12px}
.tk{font:600 10px/1 var(--mono);letter-spacing:.1em;color:var(--faint);
  text-transform:uppercase;margin-bottom:7px}
.tv{font:700 19px/1.1 var(--mono);word-break:break-all}
.tv.ok{color:var(--green)} .tv.warn{color:var(--amber)} .tv.bad{color:var(--red)}
.tv.dim{color:var(--faint)} .tv.cy{color:var(--cyan)}
.ts{font-size:11px;color:var(--faint);margin-top:5px;font-weight:500}

/* ---------- motors ---------- */
.mot{display:grid;gap:14px;grid-template-columns:minmax(0,1fr)}
.mhead{display:flex;justify-content:space-between;align-items:baseline;margin-bottom:7px}
.mname{font:700 12px/1 var(--mono);letter-spacing:.08em;color:var(--dim)}
.mpwm{font:700 17px/1 var(--mono)}
.bipol{height:26px;border-radius:7px;background:#0a0f17;border:1px solid var(--line);
  position:relative;overflow:hidden}
.bipol::after{content:"";position:absolute;left:50%;top:0;bottom:0;width:1px;
  background:var(--line)}
.bfill{position:absolute;top:0;bottom:0;left:50%;width:0%;background:var(--cyan);
  transition:width .15s linear,left .15s linear,background .2s}
.btgt{position:absolute;top:0;bottom:0;width:2px;background:var(--violet);
  opacity:.85;transition:left .15s linear}
.mmeta{display:flex;gap:8px;margin-top:7px;flex-wrap:wrap}
canvas{width:100%;height:92px;display:block;border-radius:9px;background:#0a0f17;
  border:1px solid var(--line)}

/* ---------- controls ---------- */
.seg{display:flex;gap:6px;background:var(--panel2);border:1px solid var(--line);
  border-radius:11px;padding:4px;margin-bottom:14px}
.seg button{flex:1;border:0;background:transparent;color:var(--dim);font:600 13px/1 inherit;
  padding:11px 6px;border-radius:8px;cursor:pointer;transition:.15s}
.seg button.sel{background:var(--cyan);color:#041018}
.seg button:disabled{opacity:.4;cursor:not-allowed}

.sld{margin-bottom:15px}
.sldh{display:flex;justify-content:space-between;align-items:baseline;margin-bottom:9px}
.sldh span:first-child{font:600 12px/1 var(--mono);letter-spacing:.07em;color:var(--dim)}
.sldh span:last-child{font:700 16px/1 var(--mono);color:var(--cyan)}
input[type=range]{-webkit-appearance:none;appearance:none;width:100%;height:30px;
  background:transparent;margin:0}
input[type=range]::-webkit-slider-runnable-track{height:8px;border-radius:5px;
  background:#1a2433;border:1px solid var(--line)}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:26px;height:26px;
  border-radius:50%;background:var(--cyan);border:3px solid #061018;margin-top:-10px;
  box-shadow:0 2px 10px rgba(0,0,0,.6)}
input[type=range]::-moz-range-track{height:8px;border-radius:5px;background:#1a2433}
input[type=range]::-moz-range-thumb{width:22px;height:22px;border-radius:50%;
  background:var(--cyan);border:3px solid #061018}
input[type=range]:disabled::-webkit-slider-thumb{background:var(--faint)}

.btns{display:grid;gap:8px;grid-template-columns:repeat(2,minmax(0,1fr))}
@media(min-width:620px){.btns{grid-template-columns:repeat(3,minmax(0,1fr))}}
button.b{border:1px solid var(--line);background:var(--panel2);color:var(--txt);
  font:600 13px/1 inherit;padding:13px 8px;border-radius:10px;cursor:pointer;transition:.15s}
button.b:active{transform:scale(.97)}
button.b:disabled{opacity:.4;cursor:not-allowed}
button.b.cy{border-color:rgba(34,211,238,.4);color:var(--cyan)}
button.b.gr{border-color:rgba(52,211,153,.4);color:var(--green)}
button.b.am{border-color:rgba(251,191,36,.4);color:var(--amber)}

/* ---------- min pwm finder ---------- */
.finder{background:var(--panel2);border:1px solid var(--line);border-radius:11px;
  padding:15px;margin-top:14px}
.fbig{font:700 42px/1 var(--mono);color:var(--amber);text-align:center;margin:10px 0}
.fnote{font-size:12px;color:var(--dim);line-height:1.55;text-align:center}

/* ---------- calibration ---------- */
.cal{display:grid;gap:12px;grid-template-columns:repeat(2,minmax(0,1fr))}
@media(min-width:720px){.cal{grid-template-columns:repeat(4,minmax(0,1fr))}}
.cfield label{display:block;font:600 10px/1 var(--mono);letter-spacing:.09em;
  color:var(--faint);text-transform:uppercase;margin-bottom:7px}
.cfield input{width:100%;background:#0a0f17;border:1px solid var(--line);color:var(--txt);
  font:700 16px/1 var(--mono);padding:11px 10px;border-radius:9px}
.cfield input:focus{outline:0;border-color:var(--cyan)}
pre{max-width:100%;background:#0a0f17;border:1px solid var(--line);border-radius:10px;padding:13px;
  font:500 12px/1.65 var(--mono);color:var(--green);overflow-x:auto;margin:13px 0 0;
  white-space:pre;-webkit-overflow-scrolling:touch}

/* ---------- stop bar ---------- */
.stopbar{position:fixed;left:0;right:0;bottom:0;z-index:40;padding:11px 14px 16px;
  background:linear-gradient(to top,rgba(7,10,15,.99) 55%,rgba(7,10,15,0));
  display:flex;gap:10px;align-items:center;max-width:1180px;margin:0 auto}
#stop{flex:1;background:var(--red);color:#2a0606;border:0;font:800 16px/1 inherit;
  padding:17px;border-radius:12px;cursor:pointer;letter-spacing:.04em}
#stop:active{transform:scale(.98)}
.banner{margin:0 0 14px;padding:12px 14px;border-radius:11px;font-size:13px;
  border:1px solid rgba(251,191,36,.4);background:rgba(251,191,36,.1);color:var(--amber)}
[hidden]{display:none!important}
</style>
</head>
<body>

<header>
  <div class="hrow">
    <div class="brand"><span class="dot" id="dot"></span>Robot Vacuum</div>
    <span class="pill" id="pState">--</span>
    <span class="pill" id="pMode">--</span>
    <span class="pill" id="pNavMode">--</span>
    <span class="pill" id="pUp">--</span>
  </div>
</header>

<div class="wrap">

  <div class="banner" id="demoBanner" hidden>
    Demo data &mdash; the robot is not reachable. Join the Wi-Fi hotspot
    <b>RobotVacuum</b> (password <b>vacuum123</b>) and open <b>http://192.168.4.1</b>
  </div>

  <div class="grid2">
    <section class="card">
      <h2>Proximity</h2>
      <svg class="radar" id="radar" viewBox="0 0 300 300" aria-label="Ultrasonic radar"></svg>
    </section>

    <section class="card">
      <h2>Ultrasonic &mdash; cm</h2>
      <div class="sens">
        <div class="srow"><span class="slab">FRONT</span>
          <div class="track"><div class="fill" id="fF"></div></div>
          <div class="sval" id="vF">--</div></div>
        <div class="srow"><span class="slab">LEFT</span>
          <div class="track"><div class="fill" id="fL"></div></div>
          <div class="sval" id="vL">--</div></div>
        <div class="srow"><span class="slab">RIGHT</span>
          <div class="track"><div class="fill" id="fR"></div></div>
          <div class="sval" id="vR">--</div></div>
        <div class="srow"><span class="slab">REAR</span>
          <div class="track"><div class="fill" id="fB"></div></div>
          <div class="sval" id="vB">--</div></div>
      </div>
      <h2 style="margin:18px 0 10px">Front distance &mdash; last 30 s</h2>
      <canvas id="cDist"></canvas>
    </section>
  </div>

  <section class="card">
    <h2>Safety &amp; environment</h2>
    <div class="tiles">
      <div class="tile"><div class="tk">IR left</div><div class="tv" id="tIrL">--</div>
        <div class="ts">floor detector</div></div>
      <div class="tile"><div class="tk">IR right</div><div class="tv" id="tIrR">--</div>
        <div class="ts">floor detector</div></div>
      <div class="tile"><div class="tk">Lift flag</div><div class="tv" id="tLift">--</div>
        <div class="ts" id="tLiftS">debounced</div></div>
      <div class="tile"><div class="tk">IR flips / s</div><div class="tv" id="tGl">--</div>
        <div class="ts">0 = clean signal</div></div>
      <div class="tile"><div class="tk">Flame</div><div class="tv" id="tFlame">--</div>
        <div class="ts" id="tFlameS">&nbsp;</div></div>
      <div class="tile"><div class="tk">Fan</div><div class="tv" id="tFan">--</div>
        <div class="ts">suction motor</div></div>
      <div class="tile"><div class="tk">Light</div><div class="tv" id="tLdr">--</div>
        <div class="ts" id="tLdrS">LDR</div></div>
      <div class="tile"><div class="tk">Heading</div><div class="tv" id="tHdg">--</div>
        <div class="ts" id="tHdgS">dead-reckoned</div></div>
    </div>
  </section>

  <section class="card">
    <h2>Motor power</h2>
    <div class="mot">
      <div>
        <div class="mhead"><span class="mname">LEFT WHEEL</span>
          <span class="mpwm" id="mpL">0</span></div>
        <div class="bipol"><div class="bfill" id="bfL"></div><div class="btgt" id="btL"></div></div>
        <div class="mmeta"><span class="pill" id="mdL">duty --</span>
          <span class="pill" id="mvL">-- V</span><span class="pill" id="mkL">kick</span></div>
      </div>
      <div>
        <div class="mhead"><span class="mname">RIGHT WHEEL</span>
          <span class="mpwm" id="mpR">0</span></div>
        <div class="bipol"><div class="bfill" id="bfR"></div><div class="btgt" id="btR"></div></div>
        <div class="mmeta"><span class="pill" id="mdR">duty --</span>
          <span class="pill" id="mvR">-- V</span><span class="pill" id="mkR">kick</span></div>
      </div>
      <div>
        <h2 style="margin:4px 0 10px">PWM &mdash; last 30 s
          <span style="color:var(--cyan)">&#9644; left</span>
          <span style="color:var(--violet)">&#9644; right</span></h2>
        <canvas id="cPwm"></canvas>
      </div>
    </div>
  </section>

  <section class="card">
    <h2>Control</h2>
    <div class="seg">
      <button id="mAuto" class="sel">Auto clean</button>
      <button id="mMan">Manual</button>
    </div>

    <div id="autoPanel">
      <div class="seg" style="margin-bottom:10px">
        <button id="nBounce" class="sel">Bounce</button>
        <button id="nZig">Zigzag lanes</button>
      </div>
      <div class="btns">
        <button class="b gr" id="bResume">Resume</button>
        <button class="b am" id="bPause">Pause</button>
        <button class="b" id="bZz">Restart zigzag</button>
        <button class="b" id="bFire" style="border-color:rgba(248,113,113,.45);color:var(--red)">Reset fire alarm</button>
      </div>
      <div class="fnote" style="text-align:left;margin:12px 0 16px">Bounce mode: stop at 20 cm, turn toward the most free space, move 3 cm, continue. For zigzag, place the robot in a room corner facing along a wall; the first lane shift goes right.</div>
    </div>

    <div id="manPanel" style="opacity:.4;pointer-events:none">
      <div class="sld">
        <div class="sldh"><span>LEFT PWM</span><span id="sLv">0</span></div>
        <input type="range" id="sL" min="-255" max="255" step="5" value="0">
      </div>
      <div class="sld">
        <div class="sldh"><span>RIGHT PWM</span><span id="sRv">0</span></div>
        <input type="range" id="sR" min="-255" max="255" step="5" value="0">
      </div>
      <label style="display:flex;align-items:center;gap:9px;font-size:13px;color:var(--dim);
        margin-bottom:14px;cursor:pointer">
        <input type="checkbox" id="lockBoth" checked style="width:19px;height:19px;accent-color:var(--cyan)">
        Link both sliders
      </label>

      <div class="btns">
        <button class="b cy" data-l="150" data-r="0">Left only</button>
        <button class="b cy" data-l="0" data-r="150">Right only</button>
        <button class="b gr" data-l="150" data-r="150">Both forward</button>
        <button class="b am" data-l="-150" data-r="-150">Both reverse</button>
        <button class="b" data-l="160" data-r="-160">Spin right</button>
        <button class="b" data-l="-160" data-r="160">Spin left</button>
      </div>

      <div class="btns" style="margin-top:8px">
        <button class="b" id="fanToggle">Toggle fan</button>
        <button class="b am" id="findL">Find min &mdash; left</button>
        <button class="b am" id="findR">Find min &mdash; right</button>
      </div>

      <h2 style="margin:18px 0 10px">Calibration moves</h2>
      <div class="btns">
        <button class="b cy" data-c="f 3">Forward 3 cm</button>
        <button class="b" data-c="b 3">Back 3 cm</button>
        <button class="b cy" data-c="c 2000">Straight 2 s</button>
        <button class="b" data-c="l 90">Left 90&deg;</button>
        <button class="b" data-c="r 90">Right 90&deg;</button>
        <button class="b" data-c="u">Turn 180&deg;</button>
        <button class="b am" data-c="l 360">Left 360&deg;</button>
        <button class="b am" data-c="r 360">Right 360&deg;</button>
        <button class="b" data-c="i">Re-learn IR floor</button>
        <button class="b gr" data-c="t">Wheel test</button>
      </div>
      <div class="fnote" style="text-align:left;margin-top:10px">Measure the result, then use the formulas in the build guide and enter the numbers below.</div>

      <div class="finder" id="finder" hidden>
        <div class="fnote" id="fTitle">Finding minimum PWM</div>
        <div class="fbig" id="fVal">0</div>
        <div class="fnote">Watch the wheel. The moment it starts turning steadily,
          tap the button below.</div>
        <div class="btns" style="margin-top:12px;grid-template-columns:1fr 1fr">
          <button class="b gr" id="fGot">It moved</button>
          <button class="b" id="fCancel">Cancel</button>
        </div>
      </div>
    </div>
  </section>

  <section class="card">
    <h2>Calibration</h2>
    <div class="cal">
      <div class="cfield"><label>Left min PWM</label>
        <input type="number" id="cLmin" min="0" max="255" step="1"></div>
      <div class="cfield"><label>Right min PWM</label>
        <input type="number" id="cRmin" min="0" max="255" step="1"></div>
      <div class="cfield"><label>Left trim</label>
        <input type="number" id="cLtrim" min="0.5" max="1.5" step="0.01"></div>
      <div class="cfield"><label>Right trim</label>
        <input type="number" id="cRtrim" min="0.5" max="1.5" step="0.01"></div>
      <div class="cfield"><label>ms per cm</label>
        <input type="number" id="cMspcm" min="1" max="500" step="0.01"></div>
      <div class="cfield"><label>Move comp, ms</label>
        <input type="number" id="cMcomp" min="0" max="999" step="1"></div>
      <div class="cfield"><label>ms per deg, left</label>
        <input type="number" id="cDegl" min="0.5" max="50" step="0.01"></div>
      <div class="cfield"><label>ms per deg, right</label>
        <input type="number" id="cDegr" min="0.5" max="50" step="0.01"></div>
      <div class="cfield"><label>Turn comp, ms</label>
        <input type="number" id="cTcomp" min="0" max="999" step="1"></div>
      <div class="cfield"><label>Lane width, cm</label>
        <input type="number" id="cLane" min="5" max="60" step="0.5"></div>
    </div>
    <div class="btns" style="margin-top:14px">
      <button class="b cy" id="calApply">Apply now</button>
      <button class="b gr" id="calSave">Save to flash</button>
      <button class="b" id="calCopy">Copy code</button>
    </div>
    <pre id="calCode">// tap "Copy code" to generate the constexpr lines</pre>
    <div class="fnote" style="text-align:left;margin-top:10px">
      <b>Apply now</b> takes effect instantly but is lost on reset.
      <b>Save to flash</b> keeps it across reboots.
      <b>Copy code</b> gives you the <span style="color:var(--green)">constexpr</span> lines
      to paste into the sketch so the defaults match.
    </div>
  </section>

</div>

<div class="stopbar">
  <button id="stop">STOP ALL</button>
  <span class="pill" id="pNav">--</span>
</div>

<script>
"use strict";
var API = "";
var demo = false;
var liveFail = 0;
var lastStatus = null;
var finder = null;
var fanWanted = null;
var lastCalSig = null;

function $(id){ return document.getElementById(id); }
function clampNum(v,a,b){ return v<a?a:(v>b?b:v); }

/* ============================ radar ============================ */
var RADAR_MAX = 100;                  /* cm shown at the outer ring */
var NS = "http://www.w3.org/2000/svg";
var beams = {};

function buildRadar(){
  var svg = $("radar"), cx = 150, cy = 150;
  function el(t,a){ var e = document.createElementNS(NS,t);
    for(var k in a) e.setAttribute(k,a[k]); return e; }

  [1,0.75,0.5,0.25].forEach(function(f){
    svg.appendChild(el("circle",{cx:cx,cy:cy,r:130*f,fill:"none",
      stroke:"#1c2635","stroke-width":1}));
  });
  /* ring labels sit on the 45 deg diagonal, where no beam is drawn */
  [0.5,1].forEach(function(f){
    var r = 130*f, a = -45*Math.PI/180;
    var t = el("text",{x:cx+r*Math.cos(a),y:cy+r*Math.sin(a)+3,fill:"#55657a",
      "font-size":"9.5","font-family":"monospace","text-anchor":"middle"});
    t.textContent = Math.round(RADAR_MAX*f) + "cm";
    svg.appendChild(t);
  });

  /* four sectors: front up, right, rear down, left */
  var dirs = [
    {k:"F",a:-90,lab:"F",lx:cx,ly:cy-138},
    {k:"R",a:0,  lab:"R",lx:cx+140,ly:cy+4},
    {k:"B",a:90, lab:"B",lx:cx,ly:cy+146},
    {k:"L",a:180,lab:"L",lx:cx-142,ly:cy+4}
  ];

  dirs.forEach(function(d){
    var w = 33;                                   /* half-width of the beam, degrees */
    var p = el("path",{fill:"rgba(34,211,238,.17)",stroke:"#22d3ee",
      "stroke-width":1.4,"stroke-linejoin":"round"});
    svg.appendChild(p);
    beams[d.k] = {path:p, a:d.a, w:w, cx:cx, cy:cy};
    var t = el("text",{x:d.lx,y:d.ly,fill:"#8296ae","font-size":"11",
      "font-weight":"700","font-family":"monospace","text-anchor":"middle"});
    t.textContent = d.lab; svg.appendChild(t);
  });

  /* robot body */
  svg.appendChild(el("circle",{cx:cx,cy:cy,r:19,fill:"#121926",
    stroke:"#2b3a4e","stroke-width":1.5}));
  svg.appendChild(el("path",{d:"M"+cx+" "+(cy-11)+"L"+(cx+7)+" "+(cy+6)+"L"+(cx-7)+" "+(cy+6)+"Z",
    fill:"#22d3ee"}));
}

function setBeam(k,cm,valid){
  var b = beams[k]; if(!b) return;
  if(!valid || cm == null){
    b.path.setAttribute("d","");
    return;
  }
  var r = 19 + (130-19) * clampNum(cm,0,RADAR_MAX)/RADAR_MAX;
  var a0 = (b.a-b.w)*Math.PI/180, a1 = (b.a+b.w)*Math.PI/180;
  var x0 = b.cx + r*Math.cos(a0), y0 = b.cy + r*Math.sin(a0);
  var x1 = b.cx + r*Math.cos(a1), y1 = b.cy + r*Math.sin(a1);
  var i0x = b.cx + 19*Math.cos(a0), i0y = b.cy + 19*Math.sin(a0);
  var i1x = b.cx + 19*Math.cos(a1), i1y = b.cy + 19*Math.sin(a1);
  b.path.setAttribute("d",
    "M"+i0x.toFixed(1)+" "+i0y.toFixed(1)+
    "L"+x0.toFixed(1)+" "+y0.toFixed(1)+
    "A"+r.toFixed(1)+" "+r.toFixed(1)+" 0 0 1 "+x1.toFixed(1)+" "+y1.toFixed(1)+
    "L"+i1x.toFixed(1)+" "+i1y.toFixed(1)+"Z");
  var col = cm < 10 ? "248,113,113" : (cm < 25 ? "251,191,36" : "34,211,238");
  b.path.setAttribute("fill","rgba("+col+",.17)");
  b.path.setAttribute("stroke","rgb("+col+")");
}

/* ============================ sparklines ============================ */
function Spark(canvas,series,ymin,ymax){
  this.c = canvas; this.series = series; this.ymin = ymin; this.ymax = ymax;
  this.data = series.map(function(){ return []; });
  this.cap = 150;
}
Spark.prototype.push = function(vals){
  var self = this;
  vals.forEach(function(v,i){
    var d = self.data[i];
    d.push(v);
    if(d.length > self.cap) d.shift();
  });
  this.draw();
};
Spark.prototype.draw = function(){
  var c = this.c, dpr = window.devicePixelRatio || 1;
  var w = c.clientWidth, h = c.clientHeight;
  if(!w || !h) return;
  if(c.width !== Math.round(w*dpr)){ c.width = Math.round(w*dpr); c.height = Math.round(h*dpr); }
  var g = c.getContext("2d");
  g.setTransform(dpr,0,0,dpr,0,0);
  g.clearRect(0,0,w,h);

  g.strokeStyle = "#1c2635"; g.lineWidth = 1;
  for(var k=1;k<4;k++){
    var y = h*k/4;
    g.beginPath(); g.moveTo(0,y); g.lineTo(w,y); g.stroke();
  }
  if(this.ymin < 0){
    g.strokeStyle = "#2b3a4e";
    var yz = h - ((0-this.ymin)/(this.ymax-this.ymin))*h;
    g.beginPath(); g.moveTo(0,yz); g.lineTo(w,yz); g.stroke();
  }

  var self = this;
  this.series.forEach(function(s,i){
    var d = self.data[i];
    if(d.length < 2) return;
    g.strokeStyle = s.color; g.lineWidth = 2; g.lineJoin = "round";
    g.beginPath();
    d.forEach(function(v,j){
      var x = (j/(self.cap-1))*w;
      var y = h - ((clampNum(v,self.ymin,self.ymax)-self.ymin)/(self.ymax-self.ymin))*h;
      if(j === 0) g.moveTo(x,y); else g.lineTo(x,y);
    });
    g.stroke();
    if(s.fill){
      g.lineTo(((d.length-1)/(self.cap-1))*w, h);
      g.lineTo(0,h); g.closePath();
      g.fillStyle = s.fill; g.fill();
    }
  });
};

var sDist, sPwm;

/* ============================ rendering ============================ */
function pill(e,txt,cls){
  e.textContent = txt;
  e.className = "pill" + (cls ? " " + cls : "");
}
function tv(e,txt,cls){
  e.textContent = txt;
  e.className = "tv" + (cls ? " " + cls : "");
}
function hhmmss(ms){
  var s = Math.floor(ms/1000);
  var h = Math.floor(s/3600), m = Math.floor((s%3600)/60);
  return (h?h+"h ":"") + m + "m " + (s%60) + "s";
}
function bar(fillEl,valEl,cm,valid){
  if(!valid){
    fillEl.style.width = "0%";
    valEl.textContent = "--";
    valEl.className = "sval stale";
    return;
  }
  var pct = clampNum(cm,0,RADAR_MAX)/RADAR_MAX*100;
  fillEl.style.width = pct.toFixed(1) + "%";
  fillEl.style.background = cm < 10 ? "var(--red)" : (cm < 25 ? "var(--amber)" : "var(--cyan)");
  valEl.innerHTML = Math.round(cm) + "<small>cm</small>";
  valEl.className = "sval";
}
function motorRow(pwm,tgt,kick,suffix,vbatt,drop){
  var mag = Math.abs(pwm);
  $("mp"+suffix).textContent = pwm;
  $("mp"+suffix).style.color = mag === 0 ? "var(--faint)"
    : (pwm > 0 ? "var(--cyan)" : "var(--amber)");
  var f = $("bf"+suffix);
  var halfPct = mag/255*50;
  f.style.width = halfPct.toFixed(1) + "%";
  f.style.left = pwm >= 0 ? "50%" : (50-halfPct).toFixed(1) + "%";
  f.style.background = kick ? "var(--green)" : (pwm >= 0 ? "var(--cyan)" : "var(--amber)");
  $("bt"+suffix).style.left = (50 + tgt/255*50).toFixed(1) + "%";
  pill($("md"+suffix), "duty " + Math.round(mag/255*100) + "%", mag ? "on" : "");
  var v = (vbatt > 0) ? ((vbatt - drop) * mag/255) : null;
  pill($("mv"+suffix), v == null ? "-- V" : v.toFixed(2) + " V", v != null && v < 3 && mag ? "bad" : "");
  pill($("mk"+suffix), kick ? "KICK" : "kick", kick ? "ok" : "");
}

function render(d){
  lastStatus = d;
  $("dot").className = "dot" + (demo ? "" : " live");
  $("demoBanner").hidden = !demo;

  var st = d.state || "--";
  var stCls = (st === "FIRE" || st === "US-FAULT") ? "bad"
    : ((st === "LIFTED" || st === "PAUSED" || st === "BOOT") ? "warn" : (st === "MANUAL" ? "on" : "ok"));
  pill($("pState"), st === "RUN" && d.nav ? "RUN · " + d.nav.st : st, stCls);
  pill($("pMode"), d.mode === "manual" ? "MANUAL" : "AUTO", d.mode === "manual" ? "warn" : "");
  pill($("pNavMode"), d.nav && d.nav.mode === "zigzag" ? "ZIGZAG" : "BOUNCE", "on");
  pill($("pUp"), hhmmss(d.t || 0));
  pill($("pNav"), "lane " + (d.nav ? d.nav.lane : 0) + " · edge " + (d.nav ? d.nav.edges : 0) +
    " · blk " + (d.nav ? d.nav.blk : 0) + " · next " + (d.nav && d.nav.turnDir < 0 ? "L" : "R"));

  var u = d.us || [0,0,0,0], uv = d.usValid || [0,0,0,0];
  bar($("fF"),$("vF"),u[0],uv[0]); setBeam("F",u[0],uv[0]);
  bar($("fL"),$("vL"),u[1],uv[1]); setBeam("L",u[1],uv[1]);
  bar($("fR"),$("vR"),u[2],uv[2]); setBeam("R",u[2],uv[2]);
  bar($("fB"),$("vB"),u[3],uv[3]); setBeam("B",u[3],uv[3]);
  sDist.push([uv[0] ? u[0] : 0]);

  var ir = d.ir || {};
  tv($("tIrL"), ir.l ? "FLOOR" : "AIR", ir.l ? "ok" : "warn");
  tv($("tIrR"), ir.r ? "FLOOR" : "AIR", ir.r ? "ok" : "warn");
  if(!ir.armed){
    tv($("tLift"), "OFF", "dim"); $("tLiftS").textContent = "detection disarmed";
  }else{
    tv($("tLift"), ir.lift ? "LIFTED" : "DOWN", ir.lift ? "bad" : "ok");
    $("tLiftS").textContent = "debounced";
  }
  var gl = ir.gl || 0;
  tv($("tGl"), String(gl), gl === 0 ? "ok" : (gl < 10 ? "warn" : "bad"));

  var fl = d.flame || {};
  if(!fl.en){ tv($("tFlame"),"OFF","dim"); $("tFlameS").textContent = "sensors disabled"; }
  else if(fl.latched){ tv($("tFlame"),"LATCHED","bad"); $("tFlameS").textContent = "Reset fire alarm, or EN"; }
  else if(fl.active){ tv($("tFlame"),"ALARM","bad"); $("tFlameS").textContent = "clears 3 s after the flame"; }
  else { tv($("tFlame"), fl.now ? "FLAME" : "CLEAR", fl.now ? "bad" : "ok");
         $("tFlameS").innerHTML = "&nbsp;"; }

  tv($("tFan"), d.fan ? "ON" : "OFF", d.fan ? "cy" : "dim");

  var ldr = d.ldr || {};
  tv($("tLdr"), (ldr.pct == null ? "--" : ldr.pct + "%"));
  $("tLdrS").textContent = "raw " + (ldr.raw == null ? "--" : ldr.raw);

  var bt = d.batt || {};
  var drop = (bt.drop == null) ? 2.0 : bt.drop;
  var nv = d.nav || {};
  tv($("tHdg"), (nv.hdg == null ? "--" : Math.round(nv.hdg) + "\u00b0"), "cy");
  $("tHdgS").textContent = "loop max " + (d.loop == null ? "--" : d.loop + " \u00b5s");

  var m = d.mot || {lc:0,rc:0,lt:0,rt:0};
  motorRow(m.lc, m.lt, m.kl, "L", bt.en ? bt.v : 0, drop);
  motorRow(m.rc, m.rt, m.kr, "R", bt.en ? bt.v : 0, drop);
  sPwm.push([m.lc, m.rc]);

  if(d.cal){
    var sig = JSON.stringify(d.cal);
    var typing = document.activeElement &&
                 document.activeElement.tagName === "INPUT" &&
                 document.activeElement.type === "number";
    /* adopt the robot's numbers only when THEY changed; a local edit stays put
       until it is applied, and we never fight the user mid-keystroke */
    if(sig !== lastCalSig && !typing){
      lastCalSig = sig;
      $("cLmin").value = d.cal.lmin; $("cRmin").value = d.cal.rmin;
      $("cLtrim").value = Number(d.cal.ltrim).toFixed(2);
      $("cRtrim").value = Number(d.cal.rtrim).toFixed(2);
      if(d.cal.mspcm != null){
        $("cMspcm").value = Number(d.cal.mspcm).toFixed(2); $("cMcomp").value = d.cal.mcomp;
        $("cDegl").value = Number(d.cal.degl).toFixed(2);   $("cDegr").value = Number(d.cal.degr).toFixed(2);
        $("cTcomp").value = d.cal.tcomp;                    $("cLane").value = Number(d.cal.lane).toFixed(1);
      }
    }
  }

  var man = d.mode === "manual";
  $("mAuto").className = man ? "" : "sel";
  $("mMan").className = man ? "sel" : "";
  $("manPanel").style.opacity = man ? "1" : ".4";
  $("autoPanel").style.opacity = man ? ".4" : "1";
  $("autoPanel").style.pointerEvents = man ? "none" : "auto";
  var bnc = !(d.nav && d.nav.mode === "zigzag");
  $("nZig").className = bnc ? "" : "sel";
  $("nBounce").className = bnc ? "sel" : "";
  $("bPause").disabled = !!d.paused; $("bResume").disabled = !d.paused;
  $("bFire").disabled = !(d.flame && d.flame.active);
  $("manPanel").style.pointerEvents = man ? "auto" : "none";
}

/* ============================ transport ============================ */
function get(path){
  return fetch(API + path, {cache:"no-store"}).then(function(r){
    if(!r.ok) throw new Error("http " + r.status);
    return r.json();
  });
}
function cmd(path){
  if(demo) return Promise.resolve({});
  return fetch(API + path, {cache:"no-store"}).catch(function(){ return null; });
}

/* ---- demo generator so the page is usable before flashing ---- */
var dt = 0;
function demoStatus(){
  dt += 0.25;
  function w(base,amp,ph){ return Math.max(4, base + amp*Math.sin(dt/3 + ph)); }
  var moving = (dt % 40) < 30;
  var p = moving ? 180 : 0;
  return {
    t: dt*1000, state: "RUN", mode:"auto", paused:0, loop: 2100,
    us:[w(60,45,0), w(34,16,1.3), w(52,22,2.1), w(120,50,4)],
    usValid:[1,1,1,1],
    ir:{l:1,r:1,lift:0,gl:0,armed:1},
    flame:{en:1,now:0,active:0,latched:0},
    ldr:{raw: Math.round(w(900,800,0.4)), pct: Math.round(w(24,22,0.4))},
    mot:{lc:p, rc: moving ? p : -170, lt:p, rt: moving ? p : -170, kl:0, kr:0},
    fan: moving ? 1 : 0,
    cal:{lmin:90, rmin:90, ltrim:1, rtrim:1, mspcm:40, degl:6.8, degr:6.8, mcomp:50, tcomp:40, lane:20},
    nav:{mode:"bounce", st: moving ? "FORWARD" : "TURNING", blk:0, lane: Math.floor(dt/40), edges:0,
         turnDir: Math.floor(dt/40) % 2 ? -1 : 1, hdg: (Math.floor(dt/40) % 2) * 180},
    batt:{en:0}
  };
}

function tick(){
  if(demo){ render(demoStatus()); return; }
  get("/api/status").then(function(d){
    liveFail = 0; demo = false; render(d);
  }).catch(function(){
    liveFail++;
    if(liveFail >= 3){ demo = true; render(demoStatus()); }
    else { $("dot").className = "dot"; }
  });
}

/* ============================ controls ============================ */
function calQuery(){
  return "?lmin=" + (parseInt($("cLmin").value,10) || 0) +
         "&rmin=" + (parseInt($("cRmin").value,10) || 0) +
         "&ltrim=" + (parseFloat($("cLtrim").value) || 1) +
         "&rtrim=" + (parseFloat($("cRtrim").value) || 1) +
         "&mspcm=" + (parseFloat($("cMspcm").value) || 40) +
         "&mcomp=" + (parseInt($("cMcomp").value,10) || 0) +
         "&degl=" + (parseFloat($("cDegl").value) || 6.8) +
         "&degr=" + (parseFloat($("cDegr").value) || 6.8) +
         "&tcomp=" + (parseInt($("cTcomp").value,10) || 0) +
         "&lane=" + (parseFloat($("cLane").value) || 20);
}
function setMotors(l,r){
  $("sL").value = l; $("sR").value = r;
  $("sLv").textContent = l; $("sRv").textContent = r;
  cmd("/api/motor?l=" + l + "&r=" + r);
}
function stopAll(){
  if(finder){ clearInterval(finder.timer); finder = null; $("finder").hidden = true; }
  $("sL").value = 0; $("sR").value = 0;
  $("sLv").textContent = "0"; $("sRv").textContent = "0";
  cmd("/api/motor?l=0&r=0");
  cmd("/api/cmd?c=stop");
}

function wire(){
  $("stop").addEventListener("click", stopAll);

  $("mAuto").addEventListener("click", function(){ stopAll(); cmd("/api/mode?m=auto"); });
  $("mMan").addEventListener("click", function(){ cmd("/api/mode?m=manual"); });

  function slide(which){
    var a = which === "L" ? $("sL") : $("sR");
    var b = which === "L" ? $("sR") : $("sL");
    a.addEventListener("input", function(){
      var v = parseInt(a.value,10);
      if($("lockBoth").checked){ b.value = v; }
      $("sLv").textContent = $("sL").value;
      $("sRv").textContent = $("sR").value;
    });
    a.addEventListener("change", function(){
      cmd("/api/motor?l=" + $("sL").value + "&r=" + $("sR").value);
    });
  }
  slide("L"); slide("R");

  Array.prototype.forEach.call(document.querySelectorAll("button.b[data-l]"), function(b){
    b.addEventListener("click", function(){
      $("lockBoth").checked = false;
      setMotors(parseInt(b.dataset.l,10), parseInt(b.dataset.r,10));
    });
  });

  $("nZig").addEventListener("click", function(){ cmd("/api/mode?m=zigzag"); });
  $("nBounce").addEventListener("click", function(){ cmd("/api/mode?m=bounce"); });
  $("bPause").addEventListener("click", function(){ cmd("/api/mode?m=pause"); });
  $("bResume").addEventListener("click", function(){ cmd("/api/mode?m=resume"); });
  $("bZz").addEventListener("click", function(){ cmd("/api/cmd?c=z"); });
  $("bFire").addEventListener("click", function(){ cmd("/api/cmd?c=x"); });
  Array.prototype.forEach.call(document.querySelectorAll("button.b[data-c]"), function(b){
    b.addEventListener("click", function(){
      $("sL").value = 0; $("sR").value = 0; $("sLv").textContent = "0"; $("sRv").textContent = "0";
      cmd("/api/cmd?c=" + encodeURIComponent(b.dataset.c));
    });
  });

  $("fanToggle").addEventListener("click", function(){
    var now = lastStatus && lastStatus.fan ? 1 : 0;
    fanWanted = now ? 0 : 1;
    cmd("/api/fan?on=" + fanWanted);
  });

  function startFinder(side){
    if(finder) clearInterval(finder.timer);
    $("lockBoth").checked = false;
    finder = { side: side, pwm: 50 };
    $("fTitle").textContent = "Ramping the " + (side === "L" ? "LEFT" : "RIGHT") + " wheel";
    $("finder").hidden = false;
    var step = function(){
      $("fVal").textContent = finder.pwm;
      setMotors(side === "L" ? finder.pwm : 0, side === "R" ? finder.pwm : 0);
      if(finder.pwm >= 255){ clearInterval(finder.timer); return; }
      finder.pwm += 5;
    };
    step();
    finder.timer = setInterval(step, 700);
  }
  $("findL").addEventListener("click", function(){ startFinder("L"); });
  $("findR").addEventListener("click", function(){ startFinder("R"); });

  $("fGot").addEventListener("click", function(){
    if(!finder) return;
    clearInterval(finder.timer);
    var found = clampNum(finder.pwm + 10, 0, 255);
    if(finder.side === "L") $("cLmin").value = found; else $("cRmin").value = found;
    $("fTitle").textContent = "Moved at " + finder.pwm + " \u2192 applied " + found +
      " (+10 margin). Tap Save to flash to keep it.";
    $("fVal").textContent = found;
    finder = null;
    stopAll();
    cmd("/api/cal" + calQuery());      /* push it now, don't risk losing it */
  });
  $("fCancel").addEventListener("click", function(){
    $("finder").hidden = true; stopAll();
  });

  $("calApply").addEventListener("click", function(){ cmd("/api/cal" + calQuery()); });
  $("calSave").addEventListener("click", function(){
    cmd("/api/cal" + calQuery() + "&save=1").then(function(){
      $("calSave").textContent = "Saved";
      setTimeout(function(){ $("calSave").textContent = "Save to flash"; }, 1600);
    });
  });
  $("calCopy").addEventListener("click", function(){
    var f = function(id,d){ return (parseFloat($(id).value)||d).toFixed(2); };
    var i = function(id){ return parseInt($(id).value,10)||0; };
    var txt =
      "// Saved values in flash override these. Paste over section 2 to make them the defaults.\n" +
      "constexpr uint8_t  MIN_PWM                  = " + Math.min(i("cLmin"),i("cRmin")) + ";  // left " + i("cLmin") + ", right " + i("cRmin") + "\n" +
      "constexpr float    DEFAULT_TRIM_LEFT        = " + f("cLtrim",1) + "f;\n" +
      "constexpr float    DEFAULT_TRIM_RIGHT       = " + f("cRtrim",1) + "f;\n" +
      "constexpr float    DEFAULT_MS_PER_CM        = " + f("cMspcm",40) + "f;\n" +
      "constexpr uint16_t DEFAULT_MOVE_COMP_MS     = " + i("cMcomp") + ";\n" +
      "constexpr float    DEFAULT_MS_PER_DEG_LEFT  = " + f("cDegl",6.8) + "f;\n" +
      "constexpr float    DEFAULT_MS_PER_DEG_RIGHT = " + f("cDegr",6.8) + "f;\n" +
      "constexpr uint16_t DEFAULT_TURN_COMP_MS     = " + i("cTcomp") + ";\n" +
      "constexpr float    DEFAULT_LANE_CM          = " + (parseFloat($("cLane").value)||20).toFixed(1) + "f;";
    $("calCode").textContent = txt;
    if(navigator.clipboard) navigator.clipboard.writeText(txt).catch(function(){});
  });

  window.addEventListener("resize", function(){ sDist.draw(); sPwm.draw(); });
}

/* ============================ boot ============================ */
buildRadar();
sDist = new Spark($("cDist"), [{color:"#22d3ee", fill:"rgba(34,211,238,.12)"}], 0, 120);
sPwm  = new Spark($("cPwm"),  [{color:"#22d3ee"},{color:"#a78bfa"}], -255, 255);
wire();
tick();
setInterval(tick, 250);
</script>
</body>
</html>
)HTMLPAGE";
