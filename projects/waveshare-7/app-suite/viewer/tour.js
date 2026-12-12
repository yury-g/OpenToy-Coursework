// SPDX-License-Identifier: MIT
import createGame from './tour-core.js';

const $ = selector => document.querySelector(selector);
const display = $('canvas'), ctx = display.getContext('2d', {alpha:false});
const status = $('#status'), apps = Array.from(document.querySelectorAll('nav button'));
const laps = Array.from(document.querySelectorAll('#laps button'));
const press = (button, value) => button.setAttribute('aria-pressed', String(value));
const help = [
  'Drag to steer and tap FIRE with a second finger. C changes view, E changes era, G changes gear. Arrow keys drive, F fires, P toggles pilot, S toggles speed assist and Space pauses. Enable DIAL to turn with a mouse wheel and middle-click to fire.',
  'Touch an eye or drag across the screen. Use the bottom right button to change personality.',
  'Tap the middle to pause or resume. Tap the left edge for a new style and the right edge for the next scene.',
  'Tap the middle to pause or resume. Use the left edge for style and the right edge for scene.',
  'Touch anywhere to move the gaze. Hold for 1.2 seconds to read the artwork credit.',
  'Choose an app on the screen. The tour clock waits for you.',
  'Use the on-screen controls to play Classic. Choose RoadChase below to return to Grand Tour.'
];
const icons = [
  '<path d="M3 13v-3l2-1 2-5h10l2 5 2 1v5h-2v2h-2v-2H7v2H5v-2H3zm2-4h14M6 12h2m8 0h2"/>',
  '<path d="m3 10 9-3 9 3-3 5-6-1-6 1zm5-2V4h8v4m-4 0v6M3 18l4-1 5 1 5-1 4 1"/>'
];
const pad = n => String(n).padStart(2,'0');

async function start() {
  const game = await createGame();
  if(game._ws_init()) throw Error('Suite initialization failed');
  const stat = game._ws_stat;
  let finished = false, clock = 0, last = performance.now(), practice = false, lastStage = -1, lastApp = -1;
  const touches = new Map();
  const input = () => {
    const [a=[-1,-1], b=[-1,-1]] = [...touches.values()];
    game._ws_input(clock,...a,...b);
  };
  const release = () => { touches.clear(); input(); };
  function pickLap(lap){
    laps.forEach((btn,i)=>press(btn, i===lap));
    $('#route').replaceChildren(...Array.from({length:8},(_,i)=>{
      const idx = lap*8+i, btn = document.createElement('button');
      const water = Boolean(game._ws_water(idx));
      const name = game.UTF8ToString(game._ws_stage(idx)).toLowerCase().replace(/\b\w/g, c=>c.toUpperCase());
      btn.className = water ? 'water' : '';
      btn.dataset.idx = idx;
      btn.setAttribute('aria-current',String(idx===stat(2)));
      btn.setAttribute('aria-label',name + (water ? ', boat' : ', car') + ', practice');
      btn.innerHTML = '<span class="index">'+pad(idx+1)+'</span>'+name+
        '<svg aria-hidden="true" viewBox="0 0 24 21">'+icons[Number(water)]+'</svg>';
      btn.onclick = () => visit(idx, true);
      return btn;
    }));
  }
  function visit(idx, sample) {
    release();
    finished = false; practice = sample;
    game._ws_visit(clock,idx);
    last = performance.now();
    lastStage = -1;
    display.focus({preventScroll:true});
    paint();
  }
  function paint(){
    if(stat(3)===2 && stat(0)===0) finished = true;
    const addr = game._ws_draw(clock);
    if(finished && stat(3)===0){finished=false;practice=false;}
    if(addr){
      const bytes = new Uint8ClampedArray(game.HEAPU8.buffer,addr,800*480*4);
      ctx.putImageData(new ImageData(bytes,800,480),0,0);
    }
    const app = stat(0), idx = stat(2), sec = Math.floor(stat(1)/1000);
    if(app!==lastApp){
      apps.forEach((btn,i)=>press(btn,app===i));
      $('#hint').textContent = help[app];
      lastApp=app;
    }
    if(idx!==lastStage){pickLap(Math.floor(idx/8)); lastStage=idx;}
    const time = pad(Math.floor(sec/60))+':'+pad(sec%60)+' / 30:00';
    if($('#clock').textContent!==time) $('#clock').textContent=time;
    const caption = app===0 ? (practice?'Practice':'Grand Tour')+' · '+
      (stat(3)===2?'Finished':stat(3)===1?'Paused':(stat(4)?'Self-play':'Manual steering')+' · '+(stat(5)?'Auto speed':'Manual speed')) :
      (apps[app]?.textContent || (app===5?'Apps':'Classic'))+' · Tour on hold';
    if(status.textContent!==caption) status.textContent=caption;
  }
  function pointer(e){
    const box=display.getBoundingClientRect();
    touches.set(e.pointerId,[Math.max(0,Math.min(799,Math.floor((e.clientX-box.left)*800/box.width))),
                              Math.max(0,Math.min(479,Math.floor((e.clientY-box.top)*480/box.height)))]);
    input();
  }
  display.onpointerdown=e=>{
    if (e.button===1 && stat(14) && stat(0)===0) {
      e.preventDefault();game._ws_dial(0,1);paint();return;
    }
    if (e.button!==0) return;
    display.setPointerCapture(e.pointerId);
    pointer(e);
  };
  display.addEventListener('wheel',e=>{
    if(!stat(14)||stat(0)!==0||e.ctrlKey)return;
    e.preventDefault();
    game._ws_dial(Math.sign(e.deltaY || e.deltaX),0);
  },{passive:false});
  display.onpointermove=e=>{if(touches.has(e.pointerId))pointer(e);};
  display.onpointerup=display.onpointercancel=display.onlostpointercapture=e=>{if(touches.delete(e.pointerId))input();};
  const keys = {KeyC:[73,137],KeyE:[73,210],KeyG:[717,210],KeyF:[719,274],ArrowLeft:[41,392],ArrowRight:[113,392],ArrowUp:[759,392],ArrowDown:[687,392],KeyP:[77,449],KeyS:[723,449],Space:[136,27]};
  window.addEventListener('keydown', e=>{
    if(!Object.hasOwn(keys,e.code)||stat(0)!==0||e.altKey||e.ctrlKey||e.metaKey||
        (e.code==='Space' && e.target.tagName==='BUTTON')) return;
    e.preventDefault();
    if(!e.repeat){touches.set(e.code,keys[e.code]);input();}
  });
  window.addEventListener('keyup',e=>{if(touches.delete(e.code)) input();});
  window.addEventListener('blur',release);
  document.addEventListener('visibilitychange',()=>{release();last=performance.now();});
  apps.forEach((btn,i)=>btn.onclick=()=>{release();game._ws_select(clock,i);paint();display.focus({preventScroll:true});});
  laps.forEach((btn,i)=>btn.onclick=()=>pickLap(i));
  $('#restart').onclick=()=>visit(0,false);
  function tick(now){
    if(!document.hidden){
      clock+=Math.max(0,Math.min(250,now-last)); input(); paint();
    }
    last=now;
    requestAnimationFrame(tick);
  }
  paint();
  requestAnimationFrame(tick);
}
start().catch(err=>{status.textContent='Unable to load the game. Reload over HTTP or HTTPS.';console.error(err);});
