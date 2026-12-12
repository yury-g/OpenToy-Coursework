"""Targeted checks complementary to verify.py. All geometry is in mm."""
from verify import ROOT,solid,clash,tm,np,json,mf

def check(name):
    d=ROOT/name
    meta=json.loads((d/'scene.json').read_text())
    tests=json.loads((d/'checks.json').read_text())
    result={}
    # Both production hinge solids must independently contact the bed.
    # A simple translation to escape in any axis should meet resistance.
    for f in (['left','right'] if name=='codex' else ['hinge']):
        bodies=tm.load_mesh(d/('print/'+f+'.stl')).split()
        assert len(bodies)==2 and all(m.is_volume and abs(m.bounds[0,2])<.001 for m in bodies)
        a,b=map(solid,bodies)
        assert clash(a,b)<.001
        first=[]
        for step in np.concatenate([np.eye(3),-np.eye(3)]):
            stop=next((float(k)/20 for k in range(1,121) if clash(a,b.translate(step*(k/20)))>.001),None)
            first.append(stop)
        assert all(first),first
        result[f]=dict(firstBlockedMmXYZThenNegative=first)
    assert not tests['swing'] and not tests['seatClashes'] and tests['overtravel']
    for key,rec in tests['insertion'].items():
        assert not rec['seated']
        if name=='codex' or key=='screen':assert not rec['overlaps']
        else:
            # Match all intersection solids to only the designed clip-tip zones.
            for fraction,(a,b,v,bb) in rec['contacts']:
                x,y,z,X,Y,Z=bb
                assert a=='scene/base.stl' and 'scene/'+key+'.stl'==b
                if key=='pad':assert 38.96<=y<Y<39.65 and 5.96<=z<Z<=8.78,bb
                else:assert 83.89<=y<Y<=88.61 and 7.09<=z<Z<=8.7,bb
    if name=='codex':
        def load(f):return solid(tm.load_mesh(d/('scene/'+f+'.stl')))
        tray=load('tray')
        pivot=np.array(meta['axis'])
        tests2=[]
        for prefix,x in [('L',-93.8),('R',93.8)]:
            a=load(prefix+'0')
            b=load(prefix+'1').translate(-pivot).rotate((-110,0,0)).translate(pivot)
            for z in range(51):
                assert clash(tray,a.translate([0,0,z]))<.001
                assert clash(tray,b.translate([0,0,z]))<.001
            # 7 mm shaft starts outside counterbore. Access before the holder slides in.
            driver=mf.Manifold.cylinder(80,3.5,3.5,48).translate([x,144.2,46.61])
            tests2.append([round(clash(driver,m),5) for m in (a,b,tray)])
        print('drivers',tests2)
        assert max(map(max,tests2))<.001
        result['driverMm3']=tests2
        result['hingeDropSamplesPerSide']=51
        assert not tests['saddleLiftClashes']
        result['holderLiftSamples']=46
    print(name,result)
    (d/'service.json').write_text(json.dumps(result,indent=2)+'\n')

if __name__=='__main__':
    for name in ['codex','hydrogen']:check(name)
