import * as T from '../../viewer/vendor/three.module.min.js';
import {OrbitControls} from '../../viewer/vendor/OrbitControls.js';
import {fetchStlGeometry} from '../../viewer/stl-loader.js';
import {board,cable,loadBoard} from './board.js';

const $=s=>document.querySelector(s), V=a=>new T.Vector3(...a);
const stage=$('#stage'), note=$('#note');
const instructions={
 USB:'The upper USB-C plug clears the side tunnel. The rear spine blocks a pinch. Consider a short extension with an accessible outer end.',
 UART1:'The lower USB-C shares the side tunnel. The other plug and the spine crowd the grip. Check the boot before seating the screen.',
 H3:'The UART2 plug comes straight out the back, close to the offset spine. Check the latch and hold the plastic housing.',
 H1:'Pull straight back. Keep this four-wire lead parallel to its neighbors. H2 is the nearby supply selector.',
 J7:'This pair sits between I²C and the battery socket. Leave slack before the bend.',
 J6:'The adjacent ADC lead can crowd the grip. Lift the plug straight back.',
 J8:'The CAN lead crowds the grip. Keep the first length of wire straight.',
 J3:'Inward in STEP. Check your socket first. An outward pull would hit the holder (dashed alternative in grip view).'
};
async function main(){
 const data=await loadBoard(), list=data.ports;
 const scene=new T.Scene(),cam=new T.OrthographicCamera(-1,1,1,-1,.1,1500);
 cam.up.set(0,-1,0);
 const r=new T.WebGLRenderer({alpha:true,antialias:true,preserveDrawingBuffer:true});
 r.setPixelRatio(Math.min(devicePixelRatio,2));
 r.domElement.setAttribute('aria-label','Rotate the Saddle holder with eight connected cable models');
 stage.append(r.domElement);
 const orbit=new OrbitControls(cam,r.domElement);
 orbit.minZoom=.48;orbit.maxZoom=12;orbit.enableDamping=false;
 const panel=board(data),overlays=new T.Group();
 panel.add(overlays);scene.add(panel);
 const lamp=new T.DirectionalLight(0xfffbec,2.05);
 lamp.position.set(85,-195,290);
 const rim=new T.DirectionalLight(0xeaf4ff,1.3);rim.position.set(-200,160,45);
 scene.add(lamp,rim,new T.AmbientLight(0xffffff,1.55));
 const shells=[];
 await Promise.all(['frame','glass','L1','R1'].map(async key=>{
   const g=await fetchStlGeometry('codex/scene/'+key+'.stl');
   const m=new T.Mesh(g,new T.MeshStandardMaterial({color:key==='glass'?0x172934:key==='frame'?0xf78042:0xf3ae39,side:T.DoubleSide}));
   if(key!=='glass')shells.push(m);
   scene.add(m);
 }));
 const wires=list.map(cable);
 panel.add(...wires);
 const svg=document.createElementNS('http://www.w3.org/2000/svg','svg');
 $('#labels').append(svg);
 let current=list[0],view='all',span=300,focusAt=null,dirty=false,request=0;
 const buttons=[],tags=[];
 function make(parent,txt,fn){
   const b=document.createElement('button'); b.textContent=txt;b.onclick=fn;$(parent).append(b);return b;
 }
 for(const p of list){
   const b=make('#rows','',()=>select(p));
   b.innerHTML='<i style="--c:#'+p.color+'"></i>'+p.title+'<span></span>';
   buttons.push(b);
   tags.push(make('#labels',p.id,()=>select(p)));
 }
 const services=data.service.map(p=>make('#extras',p.title,()=>select(p)));
 function label(){
   const show=$('#tags').checked;
   $('#labels').hidden=!show;
   if(!show)return;
   const w=stage.clientWidth,h=stage.clientHeight;
   const heads=list.map((p,i)=>{
     const z=panel.localToWorld(V(p.face)).project(cam);
     const x=w*(1+z.x)/2,y=h*(1-z.y)/2;
     tags[i].hidden=x<0||x>w||y<0||y>h||!!focusAt&&p!==current;
     tags[i].setAttribute('aria-pressed',p===current);
     return {p,i,x,y};
   }).filter(o=>!tags[o.i].hidden);
   let lines='';
   for(const side of [-1,1]){
     const group=heads.filter(o=>side*(o.x-w/2)>=0 && (side===1||o.x!==w/2)).sort((a,b)=>a.y-b.y);
     const step=Math.min(38,(h-88)/Math.max(1,group.length-1));
     let last=22-step;
     group.forEach(({p,i,x,y},j)=>{
       const px=side<0?Math.max(31,w*.073):Math.min(w-31,w*.927);
       const py=Math.min(h-58-step*(group.length-j-1),Math.max(last+step,y-(group.length-1)*8+j*16));
       last=py;
       tags[i].style.left=px+'px';tags[i].style.top=py+'px';
       lines+='<path d="M'+x+','+y+' L'+px+','+py+'" stroke="#'+p.color+'" stroke-width="1.3" fill="none"/><circle cx="'+x+'" cy="'+y+'" r="3.5" fill="#'+p.color+'" stroke="white"/>';
     });
   }
   svg.innerHTML=lines;
 }
 function draw(){
   if(dirty)return;dirty=true;
   requestAnimationFrame(()=>{dirty=false;r.render(scene,cam);label()});
 }
 function resize(){
   const w=stage.clientWidth,h=stage.clientHeight;
   const s=Math.max(span,(focusAt?span*.65:198)*w/h)/2;
   cam.left=-s;cam.right=s;cam.top=s*h/w;cam.bottom=-cam.top;
   cam.updateProjectionMatrix();r.setSize(w,h,false);draw();
 }
 const views={
   all:[[-.42,-.52,1],304],back:[[0,0,1],304],
   usb:[[-1,-.2,.44],206],bus:[[1,-.22,.55],210],
   top:[[0,-1,.36],290],sd:[[0,1,.35],290]
 };
 function aim(key,near=false){
   view=key;focusAt=near?current:null;
   const [axis,width]=views[key];
   const target=near?panel.localToWorld(V(current.face)):V([0,81,64]);
   if(near&&current.kind==='usb')target.x-=23;
   if(!near&&key==='usb')target.x=-30;
   if(!near&&key==='bus')target.x=30;
   span=near?(current.kind==='usb'?150:106):width;
   cam.zoom=1;orbit.target.copy(target);
   cam.position.copy(target).addScaledVector(V(axis).normalize(),420);
   orbit.update();resize();
   document.querySelectorAll('[data-v]').forEach(b=>b.setAttribute('aria-pressed',key===b.dataset.v));
 }
 function zone(bounds,color,dashed=false){
   const lo=V(bounds[0]),hi=V(bounds[1]),size=hi.clone().sub(lo);
   const cube=new T.BoxGeometry(...size.toArray());
   const mesh=new T.Mesh(cube,new T.MeshBasicMaterial({color,transparent:true,opacity:.19,depthWrite:false,depthTest:false}));
   mesh.renderOrder=4;mesh.position.copy(lo.add(hi).multiplyScalar(.5));
   const line=new T.LineSegments(new T.EdgesGeometry(cube),dashed?
       new T.LineDashedMaterial({color,dashSize:1.7,gapSize:1,depthTest:false,transparent:true}):
       new T.LineBasicMaterial({color,depthTest:false,transparent:true,opacity:.84}));
   line.computeLineDistances();line.renderOrder=5;
   mesh.add(line);overlays.add(mesh);
 }
 const gripKey=()=>$('#width').value==='wide'?'wide':'grip';
 const alone=()=>$('#leads').selectedIndex!==0;
 const issue=p=>p.checks[alone()?(gripKey()==='wide'?'soloWide':'solo'):gripKey()];
 function move(){
   const f=Number($('#travel').value)/100;
   const mm=$('#leads').selectedIndex===2?0:(current.stroke||0)*f;
   wires.forEach((m,i)=>{
     const p=list[i];
     m.visible=$('#leads').selectedIndex===0||($('#leads').selectedIndex===1&&p===current);
     m.position.fromArray(p.unit).multiplyScalar(p===current?mm:0);
   });
   $('#mm').textContent=mm.toFixed(1)+' mm';$('#pull').textContent=f>.5?'Plug in':'Unplug';
   draw();
 }
 function update(){
   const p=current, aux=!p.kind;
   const f=$('#frame').selectedIndex;
   for(const m of shells){
     m.visible=f!==2;m.material.transparent=f===1;m.material.opacity=f===1?.16:1;m.material.depthWrite=f!==1;
   }
   overlays.traverse(x=>{x.geometry?.dispose();x.material?.dispose()});overlays.clear();
   list.forEach((item,i)=>{
     const warn=issue(item).length||item.id==='J3';
     const b=buttons[i],tag=b.querySelector('span');b.setAttribute('aria-pressed',item===p);
     tag.className=warn?'':'good';
     tag.textContent=item.id==='J3'?'Verify':warn?'Tight grip':'Clear grip';
   });
   services.forEach((b,i)=>b.setAttribute('aria-pressed',data.service[i]===p));
   $('#pull').disabled=$('#travel').disabled=aux||$('#leads').selectedIndex===2;
   if(aux||$('#zones').checked)zone(p.pull,0x1583ce);
   if(aux){
     const t=p.title+' · '+p.id;
     $('#msg').textContent=t+' — straight access box '+(p.checks.length?'intersects '+p.checks.join(', '):'clears')+'. Check actual finger or tool reach on the bench.';
     $('#detail').innerHTML='<h3>'+t+'</h3><p>'+$('#msg').textContent+'</p>';
   }else{
     const hit=issue(p),c=p.checks;
     if($('#zones').checked){
       p[gripKey()].forEach(b=>zone(b,hit.length?0xd63126:0x0c996b));
       if(p.id==='J3')zone(data.extra.outBox,0xc63424,true);
     }
     const dim=p.boot[1].map((v,j)=>+(v-p.boot[0][j]).toFixed(2)).join(' × ');
     const names=[...new Set(hit.map(x=>x==='frame'?'holder':list.some(l=>l.id===x)?x:'board'))].join(' + ');
     $('#detail').innerHTML='<h3>'+p.title+' · '+p.id+'</h3><div class="line">Plug to case¹ <b>≥ '+c.caseGap.toFixed(2)+' mm</b></div>'+
       '<div class="line">Grip overlap <b>'+(names||'None')+'</b></div><p>'+instructions[p.id]+'</p>'+
       '<small>Plug '+dim+' mm · Ø '+p.diameter+' mm bundle · '+p.radius+' mm bend radius</small>'+
       '<small>¹ Space on each side of the plug path before the first case contact. Tested with the deck open.</small>';
     $('#msg').textContent='Select a feature to see the space reserved for access.';
   }
   note.textContent='Drag to orbit · Scroll to zoom';move();
 }
 function select(p){
   cancelAnimationFrame(request);$('#travel').value=0;current=p;
   if(!p.kind)aim(p.id==='SD1'?'sd':'top',true);
   else if(focusAt)aim('all',true);
   update();
 }
 function animate(){
   cancelAnimationFrame(request);
   const from=Number($('#travel').value),end=from>50?0:100;
   const t0=performance.now();
   function step(t){
     const f=Math.min(1,(t-t0)/850);$('#travel').value=from+(end-from)*(.5-.5*Math.cos(f*Math.PI));
     move();if(f<1)request=requestAnimationFrame(step);
   }
   request=requestAnimationFrame(step);
 }
 $('#pull').onclick=animate;
 $('#travel').oninput=()=>{cancelAnimationFrame(request);move()};
 $('#focus').onclick=()=>aim(current.kind?'all':current.id==='SD1'?'sd':'top',true);
 $('#fit').onclick=()=>aim('all');
 $('#plus').onclick=()=>{cam.zoom=Math.min(12,cam.zoom*1.3);resize()};
 $('#minus').onclick=()=>{cam.zoom=Math.max(.48,cam.zoom/1.3);resize()};
 document.querySelectorAll('[data-v]').forEach(b=>b.onclick=()=>aim(b.dataset.v));
 for(const id of ['width','zones','frame','leads','tags'])$('#'+id).onchange=update;
 $('#leads').onchange=()=>{cancelAnimationFrame(request);$('#travel').value=0;update()};
 orbit.addEventListener('change',draw);
 new ResizeObserver(resize).observe(stage);
 aim('all');update();
}
main().catch(err=>{note.textContent='Unable to load model. Reload this page.';console.error(err)});
