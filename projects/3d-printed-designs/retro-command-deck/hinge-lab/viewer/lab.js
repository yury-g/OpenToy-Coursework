import {board,loadBoard} from './board.js';
import * as T from '../../viewer/vendor/three.module.min.js';
import {OrbitControls} from '../../viewer/vendor/OrbitControls.js';
import {fetchStlGeometry} from '../../viewer/stl-loader.js';

const $=s=>document.querySelector(s);
const modes=['codex','hydrogen'], titles=['Saddle','Bicone'];
const groups={screen:'Screen',knob1:'Knob 1',knob2:'Knob 2',knob3:'Knob 3',pad:'Gamepad'};
const lift=Object.fromEntries(Object.keys(groups).map(k=>[k,0]));
const views=[], rad=Math.PI/180;
let busy=false;
let angle=110, synchronizing=false, dirty=false, motion=null, current='iso';
const ease=t=>.5-.5*Math.cos(Math.PI*t);
const clock=s=>Math.floor(s/3600)+'h '+String(Math.floor(s%3600/60)).padStart(2,'0')+'m '+s%60+'s';
function queue(){
  if(dirty)return;
  dirty=true; requestAnimationFrame(()=>{dirty=false;for(const v of views)v.draw()});
}
const eye=new T.TextureLoader().load('../../../waveshare-7/delsarte-loop/previews/frames/05-center.png',queue);
eye.colorSpace=T.SRGBColorSpace;
async function retry(fn){
  try{return await fn()}catch(error){
    if(!(error instanceof TypeError))throw error;
    await new Promise(resolve=>setTimeout(resolve,280));
    return fn();
  }
}
async function loadEntry(id,i){
  const [meta,plates,tests,walls]=await Promise.all(['scene','slices','checks','walls'].map(async key=>{
    const url=id+'/'+key+'.json';
    const response=await retry(()=>fetch(url));
    if(!response.ok)throw Error(key+' unavailable');
    return response.json();
  }));
  const grams=plates.reduce((s,p)=>s+p.metrics.estimated_filament_g,0).toFixed(2);
  const time=clock(plates.reduce((s,p)=>s+p.metrics.prediction_seconds,0));
  const article=document.createElement('article');
  article.className=id;
  article.innerHTML='<div class="cardhead"><span class="letter">'+(i?'B':'A')+'</span><div class="identity"><h3>'+titles[i]+'</h3><small>'+
    (i?'Gemini 4 Hydrogen High':'OpenAI Codex')+'</small></div><div class="measure"><b>'+grams+' g</b><small>'+time+'</small></div></div>'+
    '<div class="stage"><span class="tag">'+(i?'SNAP-IN CONTROLS':'LIFT-OUT HOLDER')+'</span></div>';
  return {id,i,meta,plates,tests,walls,grams,time,article};
}
function material(p,b){
  const f=p.file;
  let color= b ? 0x58b3b1:0xfc8042;
  if(p.role==='pivot')color=p.lid?0xffc358:0x47545a;
  if(p.role==='reserve')color=0x7563ff;
  if(p.role==='screen')color=f.includes('rear')?0x175040:0x101b23;
  if(p.role==='pad')color=0x243645;
  if(p.role==='knob')color=f.includes('board')?0x197b7c:f.includes('shaft')?0x9caaae:0x283740;
  return new T.MeshStandardMaterial({color,roughness:.73,metalness:.055,side:T.DoubleSide,
    transparent:p.role==='reserve',opacity:p.role==='reserve'?.47:1});
}
async function init(entry){
  const {id,i,meta,article}=entry;
  const box=article.querySelector('.stage');
  const scene=new T.Scene(), camera=new T.OrthographicCamera(-1,1,1,-1,.1,2500);
  camera.up.set(0,0,1);
  const renderer=new T.WebGLRenderer({alpha:true,antialias:true,preserveDrawingBuffer:true});
  renderer.setPixelRatio(Math.min(2,devicePixelRatio));
  const canvas=renderer.domElement;
  canvas.setAttribute('aria-label',titles[i]+' rotatable assembly');
  box.append(canvas);
  const controls=new OrbitControls(camera,canvas);
  controls.minZoom=.45;controls.maxZoom=14;
  controls.addEventListener('change',()=>{
    if(!synchronizing && $('#sync').checked){
      synchronizing=true;
      for(const v of views)if(v.camera!==camera){
        v.camera.position.copy(camera.position);v.camera.zoom=camera.zoom;
        v.controls.target.copy(controls.target);v.camera.updateProjectionMatrix();v.controls.update();
      }
      synchronizing=false;
    }
    queue();
  });
  renderer.shadowMap.enabled=true;
  renderer.shadowMap.type=T.PCFShadowMap;
  const sun=new T.DirectionalLight(0xfff9ed,2.25);
  sun.position.set(-230,-250,500);sun.target.position.set(0,80,50);
  sun.castShadow=true; sun.shadow.mapSize.set(1536,1536);
  Object.assign(sun.shadow.camera,{left:-245,right:245,bottom:-245,top:245,near:1,far:1050});
  sun.shadow.normalBias=.35;sun.shadow.bias=-.00015;
  const fill=new T.DirectionalLight(0xdceafa,1.45);fill.position.set(350,80,260);
  const hemi=new T.HemisphereLight(0xffffff,0xe3e0dc,1.72);hemi.position.set(0,0,1);
  const floor=new T.Mesh(new T.PlaneGeometry(1600,1600),new T.ShadowMaterial({opacity:.13}));
  floor.position.z=-.3;floor.receiveShadow=true;
  scene.add(hemi,sun,sun.target,fill,floor);
  const axis=new T.Vector3(...meta.axis);
  const cover=new T.Group();cover.position.copy(axis);scene.add(cover);
  const objects=await Promise.all(meta.parts.map(async p=>{
    const node=new T.Group();
    if(!i && p.file==='scene/rear.stl'){
      node.add(board(await retry(loadBoard)));
      cover.add(node);
      return {node,p};
    }
    const geom=await retry(()=>fetchStlGeometry(id+'/'+p.file));
    const mesh=new T.Mesh(geom,material(p,i));node.add(mesh);
    mesh.castShadow=mesh.receiveShadow=p.role!=='reserve';
    if(p.file.includes('glass')){
      const art=new T.Mesh(new T.PlaneGeometry(154.88,86.72),new T.MeshBasicMaterial({map:eye}));
      art.rotation.x=Math.PI;art.position.set(0,i?69.52:71.52,i?48.08:46.84);
      node.add(art);
    }
    (p.lid?cover:scene).add(node);
    return {node,p};
  }));
  const printMesh=await retry(()=>fetchStlGeometry(id+'/print/'+(i?'hinge':'right')+'.stl'));
  printMesh.computeBoundingBox();
  const center=printMesh.boundingBox.getCenter(new T.Vector3());
  const joint=new T.Mesh(printMesh,material({file:'',role:'base'},i));
  joint.position.set(-center.x,-center.y,0);joint.castShadow=joint.receiveShadow=true;
  const plate=new T.GridHelper(80,16,0x718983,0xb7c1bd);
  plate.rotation.x=Math.PI/2;scene.add(joint,plate);
  const tag=article.querySelector('.tag'),label=tag.textContent;
  function draw(){
    const printing=current==='print';
    tag.textContent=printing?(i?'55° · 24 mm high':'98° · 22 mm high'):label;
    joint.visible=plate.visible=printing;
    sun.shadow.normalBias=printing?.55:.35;
    cover.rotation.x=-angle*rad;
    for(const {node,p} of objects){
      const f=lift[p.group]||0;
      node.visible=!printing && (p.group==='reserve'?$('#future').checked:f<1);
      node.position.fromArray(p.out).multiplyScalar(f);
      if(p.lid)node.position.sub(axis);
      if(i && p.group==='pad'){
        const root=new T.Vector3(32,16.57,6.57);
        node.rotation.x=Math.min(1,f/.28)*14*rad;
        node.position.copy(root).sub(root.clone().applyEuler(node.rotation));
        node.position.y+=Math.min(1,Math.max(0,(f-.28)/.12))*.9;
        node.position.z+=Math.max(0,(f-.40)/.6)*45;
      }
    }
    renderer.render(scene,camera);
  }
  function resize(){
    const w=box.clientWidth,h=box.clientHeight;
    const size=Math.max(350,360*h/w);
    renderer.setSize(w,h,false);
    camera.left=-size*w/h/2;camera.right=-camera.left;
    camera.top=size/2;camera.bottom=-size/2;camera.updateProjectionMatrix();queue();
  }
  new ResizeObserver(resize).observe(box);resize();
  return {camera,controls,draw};
}
function preset(key){
  if(busy)return;
  if(key==='print'){
    cancel();$('#status').textContent='Exact production hinge STL · 5 mm grid · Single joint shown. Use the fold controls to return to the deck.';
  }else if(current==='print')$('#status').textContent=help;
  current=key;
  $('#degrees').textContent=key==='print'?'A / B':Number(angle.toFixed(1))+'°';
  $('#angle').style.visibility=key==='print'?'hidden':'visible';
  document.querySelector('.controlrow strong').textContent=key==='print'?'Fold deck':'Hinge angle';
  synchronizing=true;
  views.forEach(({camera,controls},i)=>{
    const [x,y,z,zoom,target]={
      print:[160,-340,420,4.85,[0,0,11]],iso:[240,-530,303,1,[0,96,96]],side:[600,-4,8,1,[0,97,95]],
      rear:[-230,520,275,1,[0,96,96]],top:[0,-.1,600,.99,[0,111,5]],
      hinge:[530,-205,200,4.2,i?[88,150,60]:[94,158,57]]
    }[key];
    controls.target.set(...target);
    camera.position.set(x,y,z).add(controls.target);camera.zoom=zoom;
    camera.updateProjectionMatrix();controls.update();
  });
  synchronizing=false;
  document.querySelectorAll('[data-view]').forEach(b=>b.setAttribute('aria-pressed',String(b.dataset.view===key)));
  queue();
}
const help='Drag to orbit · Scroll to zoom · Toggle each component to lift it out or put it back.';
function paint(){
  $('#angle').value=angle;$('#degrees').textContent=Number(angle.toFixed(1))+'°';
  document.querySelectorAll('[data-part]').forEach(b=>b.setAttribute('aria-pressed',String(lift[b.dataset.part]===0)));
  queue();
}
function cancel(){
  if(motion)cancelAnimationFrame(motion);
  motion=null;$('#play').textContent='▷ Play';
}
function animate(ms,fn,done){
  cancel();const start=performance.now();
  function step(t){
    const u=Math.min(1,Math.max(0,(t-start)/ms));
    fn(u);paint();
    if(u<1)motion=requestAnimationFrame(step);
    else{cancel();done?.()}
  }
  motion=requestAnimationFrame(step);
}
function fold(to,done){
  if(current==='print')preset('iso');
  const start=angle;
  if(Math.abs(start-to)<.01){cancel();done?.();return}
  animate(830,u=>angle=start+(to-start)*ease(u),done);
}
function assembly(keys,value){
  if(busy)return;
  if(current==='print'||current==='hinge')preset('iso');
  if(angle<109.99){fold(110,()=>assembly(keys,value));return}
  if(keys.includes('screen') && current!=='hinge'){
    preset('iso');
  }
  const start={...lift};
  busy=true;
  const lock=v=>document.querySelectorAll('.controls button,#angle').forEach(b=>b.disabled=v);
  lock(true);
  $('#status').textContent=value?'Lifting out electronics…':'Seating electronics…';
  const wide=keys.includes('screen') && current==='iso';
  const focus=w=>{
    if(!wide||current!=='iso')return;
    synchronizing=true;
    for(const v of views){
      v.camera.zoom=1-.29*w;
      const z=96+62*w;
      v.camera.position.z+=z-v.controls.target.z;v.controls.target.z=z;
      v.camera.updateProjectionMatrix();v.controls.update();
    }
    synchronizing=false;
  };
  animate(wide?2100:1200,u=>{
    const portion=wide?Math.min(1,Math.max(0,(u-.16)/.68)):u;
    for(const key of keys)lift[key]=start[key]+(value-start[key])*ease(portion);
    focus(ease(Math.min(1,u/.16,(1-u)/.16)));
  },()=>{
    lock(false);busy=false;
    $('#status').textContent=keys.includes('pad')?'B · Tuck the gamepad front edge under the lip. Rear clips must flex. Fasteners and flex are omitted.':help;
  });
}
function bind(){
  const keys=Object.keys(groups);
  for(const key of keys){
    const b=document.createElement('button');
    b.textContent=groups[key];b.dataset.part=key;
    b.onclick=()=>assembly([key],1-lift[key]);
    $('#components').append(b);
  }
  $('#sync').onchange=()=>{if($('#sync').checked)views[0].controls.dispatchEvent({type:'change'})};
  $('#views').onclick=e=>{if(e.target.dataset.view)preset(e.target.dataset.view)};
  $('#angle').oninput=e=>{if(current==='print')preset('iso');cancel();angle=Number(e.target.value);paint()};
  $('#close').onclick=()=>fold(0);$('#open').onclick=()=>fold(110);
  $('#play').onclick=()=>{
    if(current==='print')preset('iso');
    if(motion){cancel();return}
    const start=angle;
    animate(4200,u=>{const end=start<55?110:0;angle=u<.5?start+(end-start)*ease(u*2):end+(start-end)*ease((u-.5)*2)});
    $('#play').textContent='Ⅱ Stop';
  };
  $('#install').onclick=()=>assembly(keys,0);$('#empty').onclick=()=>assembly(keys,1);
  $('#reset').onclick=()=>{cancel();busy=false;document.querySelectorAll('.controls button,#angle').forEach(b=>b.disabled=false);angle=110;for(const k of keys)lift[k]=0;
    $('#future').checked=false;$('#sync').checked=true;preset('iso');paint();$('#status').textContent=help};
  $('#future').onchange=()=>{if(current==='print')preset('iso');queue()};
  $('#status').textContent=help;paint();
}

function report(entries){
  const div=$('#table');
  const rows=[
    ['Total PLA',e=>e.grams+' g · 2 plates'],
    ['Estimated print',e=>e.time],
    ['If you have SH1',e=>e.i?'Requires new lid':'Skip plate 2 · '+e.plates[0].metrics.estimated_filament_g+' g remaining'],
    ['Screen mounting',e=>e.i?'Top entry · bolted lid':'Top entry · lift-out SH1 cradle'],
    ['Control boards',e=>e.i?'Flex tabs · tuck gamepad front lip first':'Direct screw seats · lower vertically'],
    ['Production hinge',e=>e.i?'55° · 24 mm tall':'98° · 22 mm tall'],
    ['Radial / axial gap',e=>e.meta.gaps.radial.toFixed(2)+' / '+e.meta.gaps.axial.toFixed(2)+' mm'],
    ['Tightest same-layer estimate',e=>Math.min(...e.walls.map(w=>w.minimum.estimate)).toFixed(3)+' mm · '+e.walls[0].layers+' layers per joint'],
    ['Glass edge allowance',e=>e.meta.gaps.glass.toFixed(2)+' mm per side'],
    ['Swing · 0–110°',e=>e.tests.angles.length+' positions · '+e.tests.swing.length+' conflicting pairs'],
    ['Insertion · 5 groups',e=>Object.values(e.tests.insertion).reduce((a,x)=>a+x.steps,0)+' samples · '+(e.i?'clip flex required':'clear rigid path')],
    ['Bench check',e=>e.i?'Check tab release and hinge fusion.':'Check cup retention. Strap or lift out for travel.']
  ];
  div.innerHTML='<table><thead><tr><th>Production study</th><th>A · Saddle</th><th>B · Bicone</th></tr></thead><tbody>'+
    rows.map(([k,fn])=>'<tr><th scope="row">'+k+'</th>'+entries.map(e=>'<td>'+fn(e)+'</td>').join('')+'</tr>').join('')+'</tbody></table>';
  div.insertAdjacentHTML('afterend','<p>Wall estimates use the closest outer or overhang paths in each layer minus nominal line width. Check the sloped bearings, first layer and bridges on a real print. The CAD motion omits cables, screws and elastic deformation. The joystick is a reserved volume.</p>');
  function adjust(){
    const n=Number($('#loss').value);$('#cost').textContent=n.toFixed(2)+' mm';
    $('#scenario').innerHTML=entries.map(e=>'<div><b>'+titles[e.i]+'</b><br>'+['radial','axial','glass'].map(k=>{
      const left=e.meta.gaps[k]-n;return k+' '+left.toFixed(2)+' mm'+(left<=0?' · risk of binding':'');
    }).join('<br>')+'</div>').join('');
  }
  $('#loss').oninput=adjust;adjust();
  for(const e of entries){
    const el=document.createElement('article');el.className=e.id;
    const prefix=e.id+'/';
    el.innerHTML='<h3>'+titles[e.i]+'</h3>'+e.plates.map((p,j)=>
      '<a target="_blank" href="'+prefix+p.image+'"><img src="'+prefix+p.image+'" alt="Plate '+(j+1)+' first, middle and last layers"></a>'+
      '<div class="dl"><div><b>'+(j+1)+' · '+p.name+'</b><small>'+p.metrics.estimated_filament_g+' g · '+p.metrics.estimated_time+'</small></div>'+
      '<a download href="'+prefix+p.geometry+'">3MF</a><a download href="'+prefix+p.file+'">U1 slice ↓</a></div>').join('')+
      '<a target="_blank" href="'+prefix+'hinge-walls.png"><img src="'+prefix+'hinge-walls.png" alt="Hinge outer paths at first, tightest and middle layers"></a>'+
      '<div class="dl"><div><b>Hinge walls</b><small>First · tightest · middle layer</small></div><a href="'+prefix+'walls.json">Measurements ↗</a></div>';
    $('#downloads').append(el);
  }
}
async function main(){
  const entries=await Promise.all(modes.map(loadEntry));
  report(entries);
  entries.forEach(e=>$('#models').append(e.article));
  views.push(...await Promise.all(entries.map(init)));
  bind();preset('iso');
}
main().catch(error=>{$('#status').textContent='3D view unavailable. Enable WebGL and reload. '+error.message;console.error(error)});
