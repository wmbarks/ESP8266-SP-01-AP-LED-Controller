#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <FS.h>
#include <ArduinoJson.h>
#include <Adafruit_NeoPixel.h>

#define LED_PIN     2
#define MAX_BULBS   50
#define AP_SSID     "WS2811_Controller"
#define AP_PASS     "led12345"
#define CONFIG_FILE "/config.json"

ESP8266WebServer server(80);
//Adafruit_NeoPixel strip(MAX_BULBS, LED_PIN, NEO_GRB + NEO_KHZ800); //GRB
Adafruit_NeoPixel strip(MAX_BULBS, LED_PIN, NEO_RGB + NEO_KHZ800); //RGB

// ===== Stored parameters =====
String effect   = "solid";
String color1   = "#ff0000";
String color2   = "#00ff00";
String color3   = "#0000ff";
int brightness  = 100;   // 0..100
int speed       = 50;    // 10..200 (UI scale)
int bulbs       = 50;    // 1..50
int chaseWidth  = 3;     // 1..10 (also used by Explosion)
String chaseDir = "forward"; // "forward" or "reverse"
int explosionCount = 1;  // 1..5

// ===== Twinkle state =====
unsigned long lastTwinkleUpdate = 0;
int  twinkleDelay  = 100;
bool twinkleActive = false;

// ===== Chase state =====
unsigned long lastChaseUpdate = 0;
int  chaseDelay   = 100;
bool chaseActive  = false;
int  chaseIndex   = 0;     // moving pointer

// ===== Explosion state =====
struct Explosion {
  bool active;
  int origin;
  int radius;     // expands outward each tick
  uint32_t color;
};
Explosion explosions[5]; // up to 5 simultaneous
unsigned long lastExplosionUpdate = 0;
int explosionDelay = 100;
bool explosionActive = false;

// ===== HTML PAGE (UI locked + live preview added below button) =====
const char PAGE_INDEX[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head>
<title>WS2811 Controller</title>
<meta name='viewport' content='width=device-width,initial-scale=1'>
<style>
body{font-family:Arial;text-align:center;background:#222;color:#eee;margin:0}
.container{max-width:340px;margin:20px auto;padding:20px;background:#333;border-radius:10px}
label{display:block;margin-top:10px;font-weight:bold}
input[type=color]{width:100%;height:60px;border:none;margin:5px 0}
.slider{width:100%}
input[type=number]{width:80px;text-align:center;margin-top:5px}
select{width:100%;padding:8px;border:none;border-radius:5px;margin-top:5px;font-size:15px}
button{width:100%;margin-top:20px;padding:12px;background:#28a745;color:#fff;border:none;border-radius:5px;font-size:16px;cursor:pointer}
button:hover{background:#218838}
.hidden{display:none}
/* Live preview */
#previewLabel{margin-top:18px}
#previewStrip{display:flex;flex-wrap:wrap;gap:6px;justify-content:center;margin-top:10px}
.preview-led{width:14px;height:14px;border-radius:50%;background:#111;box-shadow:0 0 4px rgba(0,0,0,0.6)}
</style></head><body>
<div class="container">
<h2>WS2811 Controller</h2>

<label>Effect Mode</label>
<select id="effect">
  <option value="solid">Solid</option>
  <option value="twinkle1">Twinkle 1</option>
  <option value="twinkle2">Twinkle 2</option>
  <option value="twinkle3">Twinkle 3</option>
  <option value="chase1">Chase 1</option>
  <option value="chase2">Chase 2</option>
  <option value="chase3">Chase 3</option>
  <option value="explosion1">Explosion 1</option>
  <option value="explosion2">Explosion 2</option>
  <option value="explosion3">Explosion 3</option>
</select>

<!-- Chase-only controls -->
<div id="chaseControls" class="hidden">
  <label>Chase Width: <span id="widthVal">3</span></label>
  <input type="range" id="width" min="1" max="10" value="3" class="slider">
  <input type="number" id="widthNum" min="1" max="10" value="3">

  <label>Direction</label>
  <select id="direction">
    <option value="forward">Forward</option>
    <option value="reverse">Reverse</option>
  </select>
</div>

<!-- Explosion-only controls -->
<div id="explosionControls" class="hidden">
  <label>Explosion Width: <span id="widthExpVal">3</span></label>
  <input type="range" id="widthExp" min="1" max="10" value="3" class="slider">
  <input type="number" id="widthExpNum" min="1" max="10" value="3">

  <label>Explosions: <span id="explosionVal">1</span></label>
  <input type="range" id="explosions" min="1" max="5" value="1" class="slider">
  <input type="number" id="explosionNum" min="1" max="5" value="1">
</div>

<label>Bulb Count: <span id="bulbVal">50</span></label>
<input type="range" id="bulbs" min="1" max="50" value="50" class="slider">
<input type="number" id="bulbNum" min="1" max="50" value="50">

<label>Color 1</label>
<input type="color" id="color1" value="#ff0000">

<label>Color 2</label>
<input type="color" id="color2" value="#00ff00">

<label>Color 3</label>
<input type="color" id="color3" value="#0000ff">

<label>Brightness: <span id="brightVal">100</span>%</label>
<input type="range" id="brightness" min="0" max="100" value="100" class="slider">
<input type="number" id="brightNum" min="0" max="100" value="100">

<label>Speed: <span id="speedVal">50</span> ms</label>
<input type="range" id="speed" min="10" max="200" value="50" class="slider">
<input type="number" id="speedNum" min="10" max="200" value="50">

<button id="commitBtn">Commit Values</button>

<!-- Live preview -->
<label id="previewLabel">Live Preview</label>
<div id="previewStrip"></div>
</div>

<script>
// ===== Strict two-way sync helper
function bindTwoWay(slider, box, label){
  slider.addEventListener('input',()=>{box.value=slider.value;if(label)label.textContent=slider.value;});
  box.addEventListener('input',()=>{slider.value=box.value;if(label)label.textContent=box.value;});
}

const effectEl=document.getElementById('effect');

// Chase controls
const chaseControls=document.getElementById('chaseControls');
const widthSlider=document.getElementById('width');
const widthNum=document.getElementById('widthNum');
const widthVal=document.getElementById('widthVal');
bindTwoWay(widthSlider,widthNum,widthVal);
const directionEl=document.getElementById('direction');

// Explosion controls
const explosionControls=document.getElementById('explosionControls');
const widthExp=document.getElementById('widthExp');
const widthExpNum=document.getElementById('widthExpNum');
const widthExpVal=document.getElementById('widthExpVal');
bindTwoWay(widthExp,widthExpNum,widthExpVal);

const explosionsSlider=document.getElementById('explosions');
const explosionNum=document.getElementById('explosionNum');
const explosionVal=document.getElementById('explosionVal');
bindTwoWay(explosionsSlider, explosionNum, explosionVal);

// Common controls
const bulbsSlider=document.getElementById('bulbs');
const bulbsNum=document.getElementById('bulbNum');
const bulbsLbl=document.getElementById('bulbVal');
bindTwoWay(bulbsSlider,bulbsNum,bulbsLbl);

const color1El=document.getElementById('color1');
const color2El=document.getElementById('color2');
const color3El=document.getElementById('color3');

const brightSlider=document.getElementById('brightness');
const brightNum=document.getElementById('brightNum');
const brightLbl=document.getElementById('brightVal');
bindTwoWay(brightSlider,brightNum,brightLbl);

const speedSlider=document.getElementById('speed');
const speedNum=document.getElementById('speedNum');
const speedLbl=document.getElementById('speedVal');
bindTwoWay(speedSlider,speedNum,speedLbl);

const commitBtn=document.getElementById('commitBtn');

// Visibility
function updateVisibility(){
  const v=effectEl.value;
  const isChase=(v==="chase1"||v==="chase2"||v==="chase3");
  const isExpl =(v==="explosion1"||v==="explosion2"||v==="explosion3");
  if(isChase){ chaseControls.classList.remove('hidden'); } else { chaseControls.classList.add('hidden'); }
  if(isExpl){ explosionControls.classList.remove('hidden'); } else { explosionControls.classList.add('hidden'); }
}
effectEl.addEventListener('change',()=>{updateVisibility(); restartPreview();});

// Load saved settings
async function loadState(){
  const r=await fetch('/state');const s=await r.json();
  effectEl.value=s.effect;
  color1El.value=s.color1;color2El.value=s.color2;color3El.value=s.color3;
  bulbsSlider.value=s.bulbs;bulbsNum.value=s.bulbs;bulbsLbl.textContent=s.bulbs;
  brightSlider.value=s.brightness;brightNum.value=s.brightness;brightLbl.textContent=s.brightness;
  speedSlider.value=s.speed;speedNum.value=s.speed;speedLbl.textContent=s.speed;

  // Width/direction for Chase
  widthSlider.value=s.chaseWidth||3;widthNum.value=s.chaseWidth||3;widthVal.textContent=s.chaseWidth||3;
  directionEl.value=s.chaseDir||"forward";

  // Width/Count for Explosion (reuses chaseWidth)
  widthExp.value=s.chaseWidth||3;widthExpNum.value=s.chaseWidth||3;widthExpVal.textContent=s.chaseWidth||3;
  explosionsSlider.value=s.explosionCount||1; explosionNum.value=s.explosionCount||1; explosionVal.textContent=s.explosionCount||1;

  updateVisibility();
  buildPreview();
  restartPreview();
}

// Save settings + show JSON confirmation + keep preview running
async function commit(){
  const v=effectEl.value;
  const isExpl =(v==="explosion1"||v==="explosion2"||v==="explosion3");
  const widthToSend = isExpl ? widthExp.value : widthSlider.value;

  const url=`/set?effect=${encodeURIComponent(effectEl.value)}`
    +`&c1=${encodeURIComponent(color1El.value)}&c2=${encodeURIComponent(color2El.value)}&c3=${encodeURIComponent(color3El.value)}`
    +`&bright=${encodeURIComponent(brightSlider.value)}&speed=${encodeURIComponent(speedSlider.value)}`
    +`&bulbs=${encodeURIComponent(bulbsSlider.value)}&chaseWidth=${encodeURIComponent(widthToSend)}`
    +`&chaseDir=${encodeURIComponent(directionEl.value)}`
    +`&explosionCount=${encodeURIComponent(explosionsSlider.value)}`;
  const r=await fetch(url);
  const s=await r.json();
  let text=`Applied Settings:\n\nEffect: ${s.effect}\nBrightness: ${s.brightness}%\nBulbs: ${s.bulbs}\nSpeed: ${s.speed}`;
  if(s.effect.indexOf('chase')===0){
    text+=`\nChase Width: ${s.chaseWidth}\nDirection: ${s.chaseDir}`;
  }
  if(s.effect.indexOf('explosion')===0){
    text+=`\nExplosion Width: ${s.chaseWidth}\nExplosions: ${s.explosionCount}`;
  }
  text+=`\nColor 1: ${s.color1}\nColor 2: ${s.color2}\nColor 3: ${s.color3}`;
  alert(text);
}

// ===== Live Preview (client-side only) =====
const previewStrip = document.getElementById('previewStrip');
let leds = [];
let rafId = null;
let intervalId = null;

// helpers
function hexToRgb(hex){
  const n=parseInt(hex.slice(1),16);
  return {r:(n>>16)&255,g:(n>>8)&255,b:n&255};
}
function applyBrightness(rgb, pct){
  const f=pct/100; return {r:Math.round(rgb.r*f),g:Math.round(rgb.g*f),b:Math.round(rgb.b*f)};
}
function rgbCss(rgb){ return `rgb(${rgb.r},${rgb.g},${rgb.b})`; }
function setLed(i, rgb){
  if(i<0||i>=leds.length) return;
  leds[i].style.background = rgbCss(rgb);
  leds[i].style.boxShadow = `0 0 8px rgba(${rgb.r},${rgb.g},${rgb.b},0.8)`;
}
function clearAll(){
  for(const el of leds){ el.style.background='#111'; el.style.boxShadow='0 0 4px rgba(0,0,0,0.6)'; }
}
function wrap(i, n){ i%=n; if(i<0) i+=n; return i; }

// build strip
function buildPreview(){
  previewStrip.innerHTML='';
  leds = [];
  const n = parseInt(bulbsSlider.value,10);
  for(let i=0;i<n;i++){
    const d=document.createElement('div');
    d.className='preview-led';
    previewStrip.appendChild(d);
    leds.push(d);
  }
}

// state getters
function uiState(){
  const v=effectEl.value;
  const isExpl=(v==='explosion1'||v==='explosion2'||v==='explosion3');
  return {
    effect:v,
    bulbs:parseInt(bulbsSlider.value,10),
    brightness:parseInt(brightSlider.value,10),
    speed:parseInt(speedSlider.value,10),
    width:parseInt(isExpl?widthExp.value:widthSlider.value,10),
    dir:directionEl.value,
    explosionCount:parseInt(explosionsSlider.value,10),
    c1:hexToRgb(color1El.value),
    c2:hexToRgb(color2El.value),
    c3:hexToRgb(color3El.value)
  };
}

// animation engines
function startSolid(s){
  clearAll();
  const col=applyBrightness(s.c1,s.brightness);
  for(let i=0;i<s.bulbs;i++) setLed(i,col);
}
let twinkleTimer=null;
function startTwinkle(s){
  if(twinkleTimer) clearInterval(twinkleTimer);
  twinkleTimer=setInterval(()=>{
    const chance=0.15;
    for(let i=0;i<s.bulbs;i++){
      if(Math.random()<chance){
        const cur = leds[i].style.background;
        const off = (cur==='' || cur==='rgb(17, 17, 17)');
        let color = s.c1;
        if(s.effect==='twinkle2') color = (Math.random()<0.5)?s.c1:s.c2;
        if(s.effect==='twinkle3'){ const r=Math.random(); color = r<1/3?s.c1:(r<2/3?s.c2:s.c3); }
        setLed(i, off?applyBrightness(color,s.brightness):{r:17,g:17,b:17});
      }
    }
  }, mapTwinkleDelay(s.speed));
}
function mapTwinkleDelay(sp){ return Math.round(30 + (300-30)*(sp-10)/(200-10)); }

let chaseTimer=null, chaseIdx=0;
function startChase(s){
  if(chaseTimer) clearInterval(chaseTimer);
  chaseIdx = (s.dir==='reverse') ? s.bulbs-1 : 0;
  chaseTimer=setInterval(()=>{
    clearAll();
    if(s.effect==='chase1'){
      // fading trail by not fully clearing: emulate with partial dim (approx)
      // (kept simple for preview)
      // draw head
      const col=applyBrightness(s.c1,s.brightness);
      for(let w=0;w<s.width;w++){
        const p=wrap(chaseIdx + (s.dir==='reverse'?-w:w), s.bulbs);
        setLed(p,col);
      }
    } else if(s.effect==='chase2'){
      const c1=applyBrightness(s.c1,s.brightness), c2=applyBrightness(s.c2,s.brightness);
      for(let i=0;i<s.bulbs;i++){
        const rel = (s.dir==='reverse') ? (i+chaseIdx) : (i-chaseIdx);
        const block=((rel%(2*s.width))+(2*s.width))%(2*s.width);
        setLed(i, (block<s.width)?c1:c2);
      }
    } else if(s.effect==='chase3'){
      const c1=applyBrightness(s.c1,s.brightness), c2=applyBrightness(s.c2,s.brightness), c3=applyBrightness(s.c3,s.brightness);
      const period=3*s.width;
      for(let i=0;i<s.bulbs;i++){
        const rel = (s.dir==='reverse') ? (i+chaseIdx) : (i-chaseIdx);
        const block=((rel%period)+period)%period;
        setLed(i, block<s.width?c1:(block<2*s.width?c2:c3));
      }
    }
    chaseIdx += (s.dir==='reverse')? -1 : 1;
    chaseIdx = wrap(chaseIdx, s.bulbs);
  }, mapChaseDelay(s.speed));
}
function mapChaseDelay(sp){ return Math.round(20 + (200-20)*(sp-10)/(200-10)); }

let explosionTimer=null;
let previewExplosions=[];
function pickExplosionColor(s){
  if(s.effect==='explosion1') return s.c1;
  if(s.effect==='explosion2') return (Math.random()<0.5)?s.c1:s.c2;
  const r=Math.random(); return r<1/3?s.c1:(r<2/3?s.c2:s.c3);
}
function spawnPreviewExplosion(s){
  if(previewExplosions.length>=s.explosionCount) return;
  previewExplosions.push({origin:Math.floor(Math.random()*s.bulbs),radius:0,color:pickExplosionColor(s)});
}
function startExplosion(s){
  if(explosionTimer) clearInterval(explosionTimer);
  previewExplosions = [];
  clearAll();
  explosionTimer=setInterval(()=>{
    // fade
    for(let i=0;i<s.bulbs;i++){
      const cur = leds[i].style.background;
      // crude fade: push toward #111
      // read current color from boxShadow if present is complex; approximate by clearing half the time
      // Better: store an array of current rgb; keep simple to avoid UI changes.
    }
    // we’ll manage decay by redrawing each frame and letting “off” pixels be cleared
    // clear lightly by resetting all to dim baseline, then redraw waves
    clearAll();

    // maintain explosion count
    while(previewExplosions.length < s.explosionCount) spawnPreviewExplosion(s);

    // draw each explosion ring(s) with wrap and width
    for(const e of previewExplosions){
      const col=applyBrightness(e.color,s.brightness);
      for(let w=0; w<s.width; w++){
        const left = wrap(e.origin - (e.radius - w), s.bulbs);
        const right= wrap(e.origin + (e.radius - w), s.bulbs);
        setLed(left,col);
        setLed(right,col);
      }
      e.radius++;
    }
    // retire explosions after full traversal
    previewExplosions = previewExplosions.filter(e => (e.radius - s.width) <= s.bulbs);
  }, mapExplosionDelay(s.speed));
}
function mapExplosionDelay(sp){ return Math.round(20 + (120-20)*(200-sp)/(200-10)); } // higher = faster

function stopPreview(){
  if(rafId){ cancelAnimationFrame(rafId); rafId=null; }
  if(intervalId){ clearInterval(intervalId); intervalId=null; }
  if(twinkleTimer){ clearInterval(twinkleTimer); twinkleTimer=null; }
  if(chaseTimer){ clearInterval(chaseTimer); chaseTimer=null; }
  if(explosionTimer){ clearInterval(explosionTimer); explosionTimer=null; }
}
function restartPreview(){
  stopPreview();
  const s=uiState();
  buildPreview();
  if(s.effect==='solid'){ startSolid(s); return; }
  if(s.effect==='twinkle1'||s.effect==='twinkle2'||s.effect==='twinkle3'){ startTwinkle(s); return; }
  if(s.effect==='chase1'||s.effect==='chase2'||s.effect==='chase3'){ startChase(s); return; }
  if(s.effect==='explosion1'||s.effect==='explosion2'||s.effect==='explosion3'){ startExplosion(s); return; }
}

// hook all inputs to live preview
[effectEl, widthSlider, widthNum, directionEl, widthExp, widthExpNum,
 explosionsSlider, explosionNum, bulbsSlider, bulbsNum,
 color1El, color2El, color3El, brightSlider, brightNum, speedSlider, speedNum]
.forEach(el=>{
  el.addEventListener('input', ()=>{ if(el===bulbsSlider||el===bulbsNum) buildPreview(); restartPreview(); });
  el.addEventListener('change', ()=>{ if(el===bulbsSlider||el===bulbsNum) buildPreview(); restartPreview(); });
});

commitBtn.addEventListener('click', commit);
loadState();
</script></body></html>
)rawliteral";

// ===== Utility =====
uint32_t parseColor(const String& hex) {
  long number = strtol(hex.c_str() + 1, NULL, 16);
  byte r = (number >> 16) & 0xFF;
  byte g = (number >> 8) & 0xFF;
  byte b = number & 0xFF;
  return strip.Color(r, g, b);
}
uint32_t scaleColor(uint32_t c, uint8_t scale) {
  uint8_t r = (c >> 16) & 0xFF;
  uint8_t g = (c >>  8) & 0xFF;
  uint8_t b =  c        & 0xFF;
  r = (uint16_t)r * scale / 255;
  g = (uint16_t)g * scale / 255;
  b = (uint16_t)b * scale / 255;
  return strip.Color(r,g,b);
}
uint32_t addSaturate(uint32_t a, uint32_t b) {
  uint16_t ar = (a >> 16) & 0xFF, ag = (a >> 8) & 0xFF, ab = a & 0xFF;
  uint16_t br = (b >> 16) & 0xFF, bg = (b >> 8) & 0xFF, bb = b & 0xFF;
  uint8_t r = (ar + br > 255) ? 255 : ar + br;
  uint8_t g = (ag + bg > 255) ? 255 : ag + bg;
  uint8_t b2= (ab + bb > 255) ? 255 : ab + bb;
  return strip.Color(r,g,b2);
}

// ===== Twinkle animation (firmware) =====
void updateTwinkle() {
  if (!twinkleActive) return;
  unsigned long now = millis();
  if (now - lastTwinkleUpdate < twinkleDelay) return;
  lastTwinkleUpdate = now;

  for (int i = 0; i < bulbs; i++) {
    if (random(0, 100) < 15) { // ~15% chance to toggle
      uint32_t current = strip.getPixelColor(i);
      if (current == 0) {
        if (effect == "twinkle1") strip.setPixelColor(i, parseColor(color1));
        else if (effect == "twinkle2") {
          uint32_t c = (random(0, 2) == 0) ? parseColor(color1) : parseColor(color2);
          strip.setPixelColor(i, c);
        }
        else if (effect == "twinkle3") {
          int pick = random(0, 3);
          uint32_t c = (pick == 0) ? parseColor(color1) : (pick == 1) ? parseColor(color2) : parseColor(color3);
          strip.setPixelColor(i, c);
        }
      } else strip.setPixelColor(i, 0);
    }
  }
  strip.show();
}

// ===== Chase animation (firmware) =====
void updateChase() {
  if (!chaseActive) return;
  unsigned long now = millis();
  if (now - lastChaseUpdate < chaseDelay) return;
  lastChaseUpdate = now;

  if (effect == "chase1") {
    // Fading trail
    uint8_t fade = map(speed, 10, 200, 10, 50);
    uint8_t scale = 255 - fade;
    for (int i = 0; i < bulbs; i++) {
      uint32_t c = strip.getPixelColor(i);
      strip.setPixelColor(i, scaleColor(c, scale));
    }
  } else {
    strip.clear();
  }

  int dir = (chaseDir == "reverse") ? -1 : 1;
  int idx = chaseIndex;

  if (effect == "chase1") {
    uint32_t c1 = parseColor(color1);
    for (int w = 0; w < chaseWidth; w++) {
      int p = (idx + (dir * w)) % bulbs;
      if (p < 0) p += bulbs;
      strip.setPixelColor(p, c1);
    }
  }
  else if (effect == "chase2") {
    uint32_t c1 = parseColor(color1), c2 = parseColor(color2);
    for (int i = 0; i < bulbs; i++) {
      int rel = (i - idx);
      if (dir < 0) rel = (i + idx);
      if (rel < 0) rel = bulbs - ((-rel) % bulbs);
      int block = ((rel % (2 * chaseWidth)) + (2 * chaseWidth)) % (2 * chaseWidth);
      uint32_t c = (block < chaseWidth) ? c1 : c2;
      strip.setPixelColor(i, c);
    }
  }
  else if (effect == "chase3") {
    uint32_t c1 = parseColor(color1), c2 = parseColor(color2), c3 = parseColor(color3);
    int period = 3 * chaseWidth;
    for (int i = 0; i < bulbs; i++) {
      int rel = (i - idx);
      if (dir < 0) rel = (i + idx);
      if (rel < 0) rel = bulbs - ((-rel) % bulbs);
      int block = ((rel % period) + period) % period;
      uint32_t c = (block < chaseWidth) ? c1 : (block < 2 * chaseWidth) ? c2 : c3;
      strip.setPixelColor(i, c);
    }
  }

  strip.show();
  chaseIndex -= dir;  // reverse direction handling corrected
  if (chaseIndex >= bulbs) chaseIndex = 0;
  if (chaseIndex < 0)      chaseIndex = bulbs - 1;
}

// ===== Explosion animation (firmware, wraps) =====
uint32_t pickExplosionColor() {
  if (effect == "explosion1") return parseColor(color1);
  if (effect == "explosion2") {
    return (random(0,2)==0) ? parseColor(color1) : parseColor(color2);
  }
  int p = random(0,3);
  return (p==0)?parseColor(color1):(p==1)?parseColor(color2):parseColor(color3);
}
void spawnExplosion() {
  for (int i = 0; i < 5; i++) {
    if (!explosions[i].active) {
      explosions[i].active = true;
      explosions[i].origin = random(0, bulbs);
      explosions[i].radius = 0;
      explosions[i].color  = pickExplosionColor();
      break;
    }
  }
}
void updateExplosion() {
  if (!explosionActive) return;

  unsigned long now = millis();
  if (now - lastExplosionUpdate < explosionDelay) return;
  lastExplosionUpdate = now;

  // Fade existing pixels
  uint8_t fade = map(speed, 10, 200, 8, 40);
  uint8_t scale = 255 - fade;
  for (int i = 0; i < bulbs; i++) {
    uint32_t c = strip.getPixelColor(i);
    strip.setPixelColor(i, scaleColor(c, scale));
  }

  // Maintain up to explosionCount active explosions
  int activeCount = 0;
  for (int i = 0; i < 5; i++) if (explosions[i].active) activeCount++;
  while (activeCount < explosionCount) { spawnExplosion(); activeCount++; }

  // Draw expanding shells (wrap)
  for (int e = 0; e < 5; e++) {
    if (!explosions[e].active) continue;
    int o = explosions[e].origin;
    int r = explosions[e].radius;
    uint32_t c = explosions[e].color;

    for (int w = 0; w < chaseWidth; w++) {
      int left  = (o - (r - w)) % bulbs; if (left < 0) left += bulbs;
      int right = (o + (r - w)) % bulbs; if (right < 0) right += bulbs;
      uint32_t curL = strip.getPixelColor(left);
      uint32_t curR = strip.getPixelColor(right);
      strip.setPixelColor(left, addSaturate(curL, c));
      strip.setPixelColor(right, addSaturate(curR, c));
    }
    explosions[e].radius++;
    if (explosions[e].radius - chaseWidth > bulbs) explosions[e].active = false;
  }
  strip.show();
}

// ===== Apply Effect =====
void applyEffect() {
  strip.setBrightness(map(brightness, 0, 100, 0, 255));
  twinkleActive   = false;
  chaseActive     = false;
  explosionActive = false;

  if (effect == "solid") {
    uint32_t c = parseColor(color1);
    for (int i = 0; i < MAX_BULBS; i++) {
      if (i < bulbs) strip.setPixelColor(i, c);
      else strip.setPixelColor(i, 0, 0, 0);
    }
    strip.show();
    Serial.printf("[SOLID] bulbs=%d bright=%d color=%s\n", bulbs, brightness, color1.c_str());
  }
  else if (effect == "twinkle1" || effect == "twinkle2" || effect == "twinkle3") {
    strip.clear();
    twinkleDelay = map(speed, 10, 200, 30, 300);
    twinkleActive = true;
    lastTwinkleUpdate = millis();
    Serial.printf("[%s] bulbs=%d bright=%d colors=%s,%s,%s delay=%dms\n",
      effect.c_str(), bulbs, brightness, color1.c_str(), color2.c_str(), color3.c_str(), twinkleDelay);
  }
  else if (effect == "chase1" || effect == "chase2" || effect == "chase3") {
    strip.clear();
    chaseDelay = map(speed, 10, 200, 20, 200);
    chaseActive = true;
    lastChaseUpdate = millis();
    chaseIndex = (chaseDir == "reverse") ? (bulbs - 1) : 0;
    Serial.printf("[%s] bulbs=%d bright=%d width=%d dir=%s delay=%dms colors=%s,%s,%s\n",
      effect.c_str(), bulbs, brightness, chaseWidth, chaseDir.c_str(), chaseDelay,
      color1.c_str(), color2.c_str(), color3.c_str());
  }
  else if (effect == "explosion1" || effect == "explosion2" || effect == "explosion3") {
    strip.clear();
    explosionDelay = map(speed, 10, 200, 120, 20); // higher = faster
    for (int i = 0; i < 5; i++) explosions[i].active = false;
    explosionActive = true;
    lastExplosionUpdate = millis();
    Serial.printf("[%s] bulbs=%d bright=%d width=%d count=%d delay=%dms colors=%s,%s,%s\n",
      effect.c_str(), bulbs, brightness, chaseWidth, explosionCount, explosionDelay,
      color1.c_str(), color2.c_str(), color3.c_str());
  }
  else {
    strip.clear();
    strip.show();
  }
}

// ===== Persistence =====
void saveConfig(){
  StaticJsonDocument<352> doc;
  doc["effect"]=effect; doc["color1"]=color1; doc["color2"]=color2; doc["color3"]=color3;
  doc["brightness"]=brightness; doc["speed"]=speed; doc["bulbs"]=bulbs;
  doc["chaseWidth"]=chaseWidth; doc["chaseDir"]=chaseDir;
  doc["explosionCount"]=explosionCount;
  File f=SPIFFS.open(CONFIG_FILE,"w"); if(!f){Serial.println("write fail");return;}
  serializeJson(doc,f); f.close(); Serial.println("Config saved");
}
void loadConfig(){
  if(!SPIFFS.exists(CONFIG_FILE)){saveConfig();return;}
  File f=SPIFFS.open(CONFIG_FILE,"r"); if(!f){Serial.println("open fail");return;}
  StaticJsonDocument<352> doc; if(deserializeJson(doc,f)){f.close();saveConfig();return;}
  f.close();
  effect=doc["effect"]|"solid";
  color1=doc["color1"]|"#ff0000"; color2=doc["color2"]|"#00ff00"; color3=doc["color3"]|"#0000ff";
  brightness=doc["brightness"]|100; speed=doc["speed"]|50; bulbs=doc["bulbs"]|50;
  chaseWidth=doc["chaseWidth"]|3; chaseDir = String((const char*)(doc["chaseDir"]|"forward"));
  explosionCount = doc["explosionCount"] | 1;
  Serial.println("Config loaded");
}

// ===== HTTP =====
void handleRoot(){ server.send_P(200,"text/html",PAGE_INDEX); }
void handleSet(){
  if(server.hasArg("effect"))     effect=server.arg("effect");
  if(server.hasArg("c1"))         color1=server.arg("c1");
  if(server.hasArg("c2"))         color2=server.arg("c2");
  if(server.hasArg("c3"))         color3=server.arg("c3");
  if(server.hasArg("bright"))     brightness=server.arg("bright").toInt();
  if(server.hasArg("speed"))      speed=server.arg("speed").toInt();
  if(server.hasArg("bulbs"))      bulbs=server.arg("bulbs").toInt();
  if(server.hasArg("chaseWidth")) chaseWidth=constrain(server.arg("chaseWidth").toInt(),1,10);
  if(server.hasArg("chaseDir"))   chaseDir=server.arg("chaseDir");
  if(server.hasArg("explosionCount")) explosionCount = constrain(server.arg("explosionCount").toInt(),1,5);

  saveConfig();
  applyEffect();

  StaticJsonDocument<352> doc;
  doc["effect"]=effect; doc["color1"]=color1; doc["color2"]=color2; doc["color3"]=color3;
  doc["brightness"]=brightness; doc["speed"]=speed; doc["bulbs"]=bulbs;
  doc["chaseWidth"]=chaseWidth; doc["chaseDir"]=chaseDir;
  doc["explosionCount"]=explosionCount;
  String msg; serializeJsonPretty(doc,msg);
  server.send(200,"application/json",msg);
}
void handleState(){
  StaticJsonDocument<352> doc;
  doc["effect"]=effect; doc["color1"]=color1; doc["color2"]=color2; doc["color3"]=color3;
  doc["brightness"]=brightness; doc["speed"]=speed; doc["bulbs"]=bulbs;
  doc["chaseWidth"]=chaseWidth; doc["chaseDir"]=chaseDir;
  doc["explosionCount"]=explosionCount;
  String j; serializeJson(doc,j);
  server.send(200,"application/json",j);
}

// ===== Setup / Loop =====
void setup(){
  Serial.begin(115200);
  if(!SPIFFS.begin()){SPIFFS.format();SPIFFS.begin();}
  loadConfig();

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID,AP_PASS);
  Serial.print("AP IP: "); Serial.println(WiFi.softAPIP());

  strip.begin();
  strip.show();
  applyEffect();

  server.on("/",handleRoot);
  server.on("/set",handleSet);
  server.on("/state",handleState);
  server.begin();
  Serial.println("Server ready");
}
void loop(){
  server.handleClient();
  updateTwinkle();
  updateChase();
  updateExplosion();
}
