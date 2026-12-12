"""Shared sampled kinematic tests on both candidates' exported geometry."""
from pathlib import Path
import sys,json
import numpy as np
import trimesh as tm
import manifold3d as mf
from itertools import combinations
ROOT=Path(__file__).resolve().parent
def solid(mesh):
    m=mf.Manifold(mf.Mesh(np.array(mesh.vertices,np.float32),np.array(mesh.faces,np.uint32)))
    assert m.status()==mf.Error.NoError and m.volume()>0
    return m
def clash(a,b):
    aa=a.bounding_box();bb=b.bounding_box()
    if any(aa[i+3]<=bb[i]+1e-5 or bb[i+3]<=aa[i]+1e-5 for i in range(3)):return 0.
    c=a^b
    assert c.status()==mf.Error.NoError
    return max(0,c.volume())
def audit(name):
    d=ROOT/name
    meta=json.loads((d/'scene.json').read_text())
    data=meta['parts']
    ax=np.array(meta['axis'])
    def rot(s,angle):return s.translate(-ax).rotate((-float(angle),0,0)).translate(ax)
    for p in data:
        m=tm.load_mesh(d/p['file'])
        if p['role']=='pad' and not m.is_volume:
            # Preserve the ledge undercuts. A single box including all buttons
            # would fill the empty air around the PCB. Keep individual boxes.
            boxes=[]
            for b in m.split(only_watertight=False,repair=False):
                if np.min(b.extents)>1e-5:boxes.append(solid(tm.creation.box(bounds=b.bounds)))
            p['solid']=mf.Manifold.batch_boolean(boxes,mf.OpType.Add)
            assert p['solid'].status()==mf.Error.NoError
            p['proxy']=True
            continue
        p['solid']=solid(m)
    def pose(p,a,f=0):
        if name=='hydrogen' and p['group']=='pad':
            root=np.array([32.,16.57,6.57])
            turn=min(1,f/.28)*14.
            pull=min(1,max(0,(f-.28)/.12))*.9
            up=max(0,(f-.40)/.6)*45
            return p['solid'].translate(-root).rotate((turn,0,0)).translate(root+[0,pull,up])
        m=p['solid'].translate(np.multiply(p['out'],f))
        return rot(m,a) if p['lid'] else m
    def test(a,group=None,f=0):
        shapes=[pose(p,a,f if p['group']==group else 0) for p in data]
        pairs=[]
        for (i,p),(j,q) in combinations(enumerate(data),2):
            if group and ((p['group']==group)==(q['group']==group)):continue
            if not group and p['lid']==q['lid']:continue
            vol=clash(shapes[i],shapes[j])
            if vol>0.001:
                details=[p['file'],q['file'],round(vol,5)]
                if group:details.append([round(b,3) for b in (shapes[i]^shapes[j]).bounding_box()])
                pairs.append(details)
        return pairs
    angles=list(range(0,int(meta['open'])+1,2))
    if angles[-1]!=meta['open']:angles.append(meta['open'])
    errs={}
    for a in angles:
        for left,right,v in test(a):errs.setdefault((left,right),[]).append((a,v))
    print('swing',len(angles),'poses',[(k,v[0],v[-1]) for k,v in errs.items()],flush=True)
    loads={}
    for g in ['screen','knob1','knob2','knob3','pad']:
        movers=[p for p in data if p['group']==g]
        assert movers and any(np.linalg.norm(p['out'])>0 for p in movers)
        samples=np.unique(np.r_[np.linspace(0,1,26),np.arange(1,81)*.005])
        e=[(round(float(f),4),c) for f in samples for c in test(meta['open'],g,f)]
        loads[g]=dict(steps=len(samples),overlaps=len(e),example=e[:2],seated=test(meta['open'],g),contacts=e)
        print(g,len(e),e[:2],flush=True)
    lift=[]
    if name=='codex':
        for dist in range(46):
            for p in data:
                if p['role'] not in ('lid','screen'):continue
                shell=rot(p['solid'].translate((0,-dist,0)),meta['open'])
                for q in data:
                    if q['role'] in ('lid','screen'):continue
                    v=clash(shell,pose(q,meta['open']))
                    if v>.001:lift.append((dist,p['file'],q['file'],round(v,4)))
        print('lift',lift[:2])
    over=test(meta['open']+3)
    print('overtravel',over[:3])
    fixed=[p for p in data if p['role'] in ('base','mount') and not p['lid']]
    c=[]
    for p in fixed:
        for q in data:
            if q['role']=='pivot' and not q['lid']:
                v=clash(p['solid'],q['solid'])
                if v>0.001:c.append([p['file'],q['file'],round(v,5)])
    print('seats',c)
    res=dict(saddleLiftClashes=lift,angles=angles,swing=[dict(pair=k,measurements=v) for k,v in errs.items()],insertion=loads,overtravel=over,seatClashes=c,boxProxies=[p['file'] for p in data if p.get('proxy')])
    (d/'checks.json').write_text(json.dumps(res,indent=2)+'\n')
    assert not errs and not c and not lift and not loads['screen']['overlaps']
if __name__=='__main__':
    for n in sys.argv[1:] or ['codex','hydrogen']:audit(n)
