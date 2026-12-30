// Web page and request parsing. Every button sends one of the serial keys.
#pragma once
#include <stdint.h>
#include <string.h>

enum Route { ROUTE_PAGE, ROUTE_STATE, ROUTE_KEY, ROUTE_SPEED, ROUTE_BRIGHTNESS, ROUTE_NONE };

// Reads a whole number followed by a space.
inline bool parseNumber(const char *p, uint8_t low, uint8_t high, uint8_t &value) {
  uint16_t n = 0;
  for (; *p >= '0' && *p <= '9' && n <= high; p++) n = n * 10 + (*p - '0');
  if (*p != ' ' || n < low || n > high) return false;
  value = n;
  return true;
}

// request must be NUL-terminated. On ROUTE_KEY, key holds the pressed key.
// On ROUTE_SPEED, value holds the seconds for one rainbow loop, 1 to 120.
// On ROUTE_BRIGHTNESS, value holds the percentage, 5 to 100.
inline Route parseRequest(const char *request, char &key, uint8_t &value) {
  if (!strncmp(request, "GET / ", 6)) return ROUTE_PAGE;
  if (!strncmp(request, "GET /state ", 11)) return ROUTE_STATE;
  if (!strncmp(request, "POST /key/", 10) && request[10] && request[11] == ' ' &&
      strchr("rgbwypnsfdcoxa123", request[10])) {
    key = request[10];
    return ROUTE_KEY;
  }
  if (!strncmp(request, "POST /speed/", 12) && parseNumber(request + 12, 1, 120, value)) return ROUTE_SPEED;
  if (!strncmp(request, "POST /brightness/", 17) && parseNumber(request + 17, 5, 100, value)) return ROUTE_BRIGHTNESS;
  return ROUTE_NONE;
}

const char PAGE[] = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>PixMob</title>
<style>
body{margin:0 auto;max-width:28rem;padding:1rem;background:#111;color:#eee;font:1.1rem system-ui,sans-serif}
h1{font-size:1.4rem;margin:.5rem 0}h2{font-size:1rem;margin:1.2rem 0 .5rem;color:#bbb}
div{display:grid;grid-template-columns:repeat(3,1fr);gap:.6rem}.two{grid-template-columns:1fr 1fr}
button{min-height:4rem;border:3px solid transparent;border-radius:.8rem;background:#333;color:#fff;font:inherit;touch-action:manipulation}
button.on{border-color:#fff;box-shadow:0 0 0 3px #4af}
label{display:block;margin-top:1rem}input{width:100%;height:2.5rem;margin:0;accent-color:#4af}
.ends{color:#bbb;font-size:.9rem}.ends span+span{text-align:right}
p{min-height:1.5em;color:#fa8}
</style></head><body>
<h1>PixMob</h1>
<h2>Color</h2><div>
<button data-k="r" style="background:#c00">Red</button>
<button data-k="g" style="background:#070">Green</button>
<button data-k="b" style="background:#22d">Blue</button>
<button data-k="w" style="background:#fff;color:#000">White</button>
<button data-k="y" style="background:#fc0;color:#000">Yellow</button>
<button data-k="p" style="background:#80c">Purple</button>
<button data-k="n" style="grid-column:1/-1;background:linear-gradient(90deg,#c00,#a60,#070,#077,#22d,#80c)">Rainbow</button>
</div>
<label for="v">Rainbow speed: <span id="t"></span></label>
<input id="v" type="range" min="0" max="13" step="1">
<div class="two ends"><span>Slow</span><span>Fast</span></div>
<label for="l">Brightness: <span id="lt"></span></label>
<input id="l" type="range" min="5" max="100" step="5">
<div class="two ends"><span>Dim</span><span>Bright</span></div>
<h2>Effect</h2><div class="two">
<button data-k="s">Solid</button><button data-k="f">Flashing</button>
<button data-k="d">Slow fade</button><button data-k="c">Color cycle</button>
</div>
<h2>Save to wristband</h2><div>
<button data-k="1">Slow rainbow</button><button data-k="2">Medium rainbow</button><button data-k="3">Fast rainbow</button>
</div>
<h2>Other</h2><div>
<button data-k="o">Off</button><button data-k="a">Demo</button><button data-k="x">Own effect</button>
</div>
<p id="m" role="status"></p>
<script>
var bs=document.querySelectorAll('button'),m=document.getElementById('m'),v=document.getElementById('v'),t=document.getElementById('t'),l=document.getElementById('l'),lt=document.getElementById('lt');
var speeds=[120,90,60,45,30,24,18,12,9,6,4,3,2,1];
function label(){var s=speeds[v.value]+(v.value==13?' second':' seconds')+' per loop';t.textContent=s;v.setAttribute('aria-valuetext',s);lt.textContent=l.value+'%'}
function show(r){var q=r.split(' '),s=q[0],i=speeds.indexOf(+q[1]);if(i>=0)v.value=i;l.value=q[2];label();bs.forEach(function(b){var on=s.indexOf(b.dataset.k)>=0;b.className=on?'on':'';b.setAttribute('aria-pressed',on)})}
function call(u,o){return fetch(u,o).then(function(r){if(!r.ok)throw 0;return r.text()}).then(function(s){show(s);m.textContent=''}).catch(function(){m.textContent='Could not reach the Arduino. Try again.'})}
bs.forEach(function(b){b.onclick=function(){var k=b.dataset.k,save='123'.indexOf(k)>=0;
if(save&&!confirm('Save '+b.textContent.toLowerCase()+' to the wristband? It replaces the effect saved there now.'))return;
call('/key/'+k,{method:'POST'}).then(function(){if(save&&!m.textContent){m.textContent='Saving. Keep the wristband in the beam for 10 seconds.';setTimeout(function(){call('/state')},10000)}})}});
v.oninput=l.oninput=label;
l.onchange=function(){call('/brightness/'+l.value,{method:'POST'})};
v.onchange=function(){call('/speed/'+speeds[v.value],{method:'POST'})};
call('/state');
</script></body></html>)HTML";
