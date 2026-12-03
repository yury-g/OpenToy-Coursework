// Evaluates exact original JS from ../reference/index.html under jsc to emit 128x64 parity fixtures.
// Usage: jsc generate_golden.js -- <path-to-reference-index.html>
const htmlPath = (typeof arguments !== 'undefined' && arguments.length > 0)
  ? arguments[0]
  : 'projects/dither-gallery/reference/index.html';

const html = readFile(htmlPath);
const m = html.match(/<script>([\s\S]*?)<\/script>/);
if (!m) throw new Error('Could not find <script> in ' + htmlPath);

// Minimal DOM stubs so the original script initializes cleanly in jsc.
const elements = {};
function makeEl(id) {
  return {
    id: id,
    value: '',
    innerText: '',
    innerHTML: '',
    width: 128,
    height: 64,
    classList: { add: function(){}, remove: function(){} },
    appendChild: function(){},
    getContext: function() {
      return {
        createImageData: function(w, h) { return { data: new Uint8ClampedArray(w * h * 4) }; },
        putImageData: function() {}
      };
    }
  };
}
var document = {
  getElementById: function(id) {
    if (!elements[id]) elements[id] = makeEl(id);
    return elements[id];
  },
  createElement: function(tag) { return makeEl(tag); }
};
var window = { addEventListener: function() {} };
var performance = { now: function() { return 0; } };
var requestAnimationFrame = function() { return 0; };
var cancelAnimationFrame = function() {};

// Strip trailing DOMContentLoaded auto-start just in case, or keep window stubbed.
eval(m[1] + '\n;this.__EXP = { WIDTH, HEIGHT, ALGORITHMS, EFFECTS, getEffectState: function(){ return effectState; }, setEffectState: function(s){ effectState = s; }, bayer2, bayer4, bayer8, bluenoise8, halftone8 };');
const { WIDTH, HEIGHT, ALGORITHMS, EFFECTS, getEffectState, setEffectState } = this.__EXP;

function fnv1a(arr) {
  var h = 2166136261 >>> 0;
  for (var i = 0; i < arr.length; i++) {
    h ^= (arr[i] & 0xFF);
    h = Math.imul(h, 16777619) >>> 0;
  }
  return ('00000000' + h.toString(16)).slice(-8);
}

var detAlgos = ALGORITHMS.filter(function(a) { return a.id !== 'stochastic'; });

// 1. Exact ramp test (0..255 across 128x64)
var rampGray = new Float32Array(WIDTH * HEIGHT);
for (var y = 0; y < HEIGHT; y++) {
  for (var x = 0; x < WIDTH; x++) {
    rampGray[y * WIDTH + x] = ((y * WIDTH + x) * 255) / (WIDTH * HEIGHT - 1);
  }
}
// Also test exact integer 0..255 endpoints on row 0 and row 1
for (var x = 0; x < WIDTH; x++) {
  rampGray[x] = x * 2;
  rampGray[WIDTH + x] = (x * 2) + 1;
}
var rampOut = {};
var buf = new Uint8Array(WIDTH * HEIGHT);
for (var i = 0; i < detAlgos.length; i++) {
  var a = detAlgos[i];
  buf.fill(0);
  a.fn(rampGray, buf);
  rampOut[a.id] = fnv1a(buf);
}

// 2. Deterministic procedural effects: ocean, plasma, spiral, waveform
function defaultParams(eff) {
  var p = {};
  var keys = Object.keys(eff.params);
  for (var i = 0; i < keys.length; i++) p[keys[i]] = eff.params[keys[i]].val;
  return p;
}

var effectFixtures = {};
var detEffects = [
  { id: 'ocean', dt: 50, frames: 10 },
  { id: 'plasma', dt: 50, frames: 10 },
  { id: 'spiral', dt: 50, frames: 10 },
  { id: 'waveform', dt: 40, frames: 10 }
];

for (var e = 0; e < detEffects.length; e++) {
  var spec = detEffects[e];
  var eff = EFFECTS[spec.id];
  var p = defaultParams(eff);
  setEffectState({});
  eff.init(p);
  var gray = new Float32Array(WIDTH * HEIGHT);
  for (var f = 0; f < spec.frames; f++) {
    eff.draw(spec.dt, p, gray);
  }
  var algoHashes = {};
  for (var i = 0; i < detAlgos.length; i++) {
    var a = detAlgos[i];
    buf.fill(0);
    a.fn(gray, buf);
    algoHashes[a.id] = fnv1a(buf);
  }
  effectFixtures[spec.id] = {
    dt: spec.dt,
    frames: spec.frames,
    params: p,
    algos: algoHashes
  };
}

// 3. Deterministic Game of Life parity (regen=0, seeded checkerboard/glider pattern)
(function() {
  var eff = EFFECTS.life;
  var p = { speed: 10, regen: 0, glow: 4 };
  setEffectState({});
  eff.init(p);
  var st = getEffectState();
  st.cells.fill(0);
  st.buf.fill(0);
  // Place a glider at (10, 10) and blinker at (40, 20)
  var glider = [[1,0],[2,1],[0,2],[1,2],[2,2]];
  for (var k = 0; k < glider.length; k++) {
    st.cells[(10 + glider[k][1]) * WIDTH + (10 + glider[k][0])] = 1;
  }
  for (var bx = 0; bx < 3; bx++) {
    st.cells[20 * WIDTH + (40 + bx)] = 1;
  }
  var gray = new Float32Array(WIDTH * HEIGHT);
  for (var f = 0; f < 10; f++) {
    eff.draw(100, p, gray);
  }
  var algoHashes = {};
  for (var i = 0; i < detAlgos.length; i++) {
    var a = detAlgos[i];
    buf.fill(0);
    a.fn(gray, buf);
    algoHashes[a.id] = fnv1a(buf);
  }
  effectFixtures['life'] = {
    dt: 100,
    frames: 10,
    params: p,
    algos: algoHashes
  };
})();

// 4. Broad random-gray oracle (5 independent random frames via deterministic xorshift32)
function makeRandGrayTrials() {
  var rng = 0x9E3779B9 >>> 0;
  function next01() {
    var x = rng;
    x ^= (x << 13) >>> 0;
    x ^= (x >>> 17) >>> 0;
    x ^= (x << 5) >>> 0;
    rng = x >>> 0;
    return (rng >>> 8) / 16777216.0;
  }
  var trials = [];
  for (var tr = 0; tr < 5; tr++) {
    var rg = new Float32Array(WIDTH * HEIGHT);
    for (var idx = 0; idx < rg.length; idx++) rg[idx] = next01() * 255.0;
    var hMap = {};
    for (var i = 0; i < detAlgos.length; i++) {
      var a = detAlgos[i];
      buf.fill(0);
      a.fn(rg, buf);
      hMap[a.id] = fnv1a(buf);
    }
    trials.push(hMap);
  }
  return trials;
}

print(JSON.stringify({
  width: WIDTH,
  height: HEIGHT,
  ramp: rampOut,
  effects: effectFixtures,
  randomGrayTrials: makeRandGrayTrials()
}, null, 2));
