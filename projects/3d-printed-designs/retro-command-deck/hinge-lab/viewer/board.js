import * as T from '../../viewer/vendor/three.module.min.js';

export async function loadBoard(){
  const r=await fetch('codex/board.json');
  if(!r.ok)throw Error('Board measurements unavailable');
  return r.json();
}
const V=a=>new T.Vector3(...a);
const cube=new T.BoxGeometry(), drum=new T.CylinderGeometry(.5,.5,1,32).rotateX(Math.PI/2);
const paints=new Map();
function paint(c){
  if(!paints.has(c))paints.set(c,new T.MeshStandardMaterial({
    color:'#'+c,roughness:.61,metalness:c==='afbdc8'?.27:.04,side:T.DoubleSide
  }));
  return paints.get(c);
}
function add(parent,c,s,col,circular=false){
  const mesh=new T.Mesh(circular?drum:cube,paint(col));
  mesh.position.fromArray(c);mesh.scale.fromArray(s);
  parent.add(mesh);
  return mesh;
}
export function board(data){
  const g=new T.Group();
  g.position.set(0,71.5,47.8);
  g.scale.y=-1;
  for(const p of data.parts)add(g,p.c,p.s,p.color,p.shape==='round').name=p.id;
  return g;
}
export function cable(p){
  const group=new T.Group(),u=V(p.unit),socket=V(p.face);
  const a=V(p.boot[0]),b=V(p.boot[1]),dims=b.clone().sub(a);
  add(group,a.add(b).multiplyScalar(.5).toArray(),dims.toArray(),p.kind==='usb'?'283744':'eee9df');
  const end=V(p.path[0]);
  const step=u.clone().multiplyScalar(1.2);
  const collar=dims.clone().multiplyScalar(1.04);
  collar.setComponent(p.unit.findIndex(Boolean),2.4);
  add(group,end.clone().sub(step).toArray(),collar.toArray(),p.color);
  const plug=p.kind==='usb'?[6.5,8.3,2.65]:p.kind==='harness'?[3.5,dims.y-1.2,6]:[4.4,4.6,3.6];
  const tipDepth=p.kind==='usb'?3.25:p.kind==='battery'?2.2:3;
  add(group,socket.clone().addScaledVector(u,-tipDepth).toArray(),plug,p.kind==='usb'?'afbdc8':'e1d5bd');
  const curve=new T.CurvePath();
  p.path.slice(1).forEach((v,i)=>curve.add(new T.LineCurve3(V(p.path[i]),V(v))));
  group.add(new T.Mesh(new T.TubeGeometry(curve,128,p.diameter/2,14,false),paint(p.color)));
  for(let i=0;i<3;i++){
    const ring=add(group,end.clone().addScaledVector(u,.7+i*1.1).toArray(),
      [p.diameter,p.diameter,.52],p.kind==='usb'?'283744':'e1d5bd',true);
    ring.quaternion.setFromUnitVectors(new T.Vector3(0,0,1),u);
  }
  group.name=p.id;
  return group;
}
