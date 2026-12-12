"""Slice both entries through the same checked R3 Snapmaker pipeline."""
import sys,json,tempfile,subprocess,shutil
from pathlib import Path
from itertools import combinations
import numpy as np
from PIL import Image,ImageDraw
lab=Path(__file__).resolve().parent
sys.path.insert(0,str(lab.parent/'revisions/r3-stand/source'))
import slice_verify as s

def render(segments, dest):
    layers=sorted(segments)
    img=Image.new('RGB',(1200,720),'#f8f7f1')
    draw=ImageDraw.Draw(img)
    for idx,z in enumerate([layers[i] for i in [0,len(layers)//2,-1]]):
        for x,y,u,v,k in segments[z]:
            color='#df5d27' if 'Bridge' in k or 'Overhang' in k else '#123b47'
            draw.line((idx*400+x*1.45,400-y*1.45,idx*400+u*1.45,400-v*1.45),fill=color)
        draw.text((idx*400+12,404),f'Z = {z:.2f} mm',fill='#133541',font_size=18)
    return img
def run(name):
    d=lab/name
    s.ROOT=d
    s.PRINT_DIR=d/'print'
    plates=json.loads((d/'scene.json').read_text())['plates']
    results=[]
    stock=s.load_u1_profiles()
    with tempfile.TemporaryDirectory() as td:
        tmp=Path(td)
        for key,val in zip(['machine','process','filament'],stock[:3]):
            (tmp/(key+'.json')).write_text(json.dumps(val))
        (tmp/'dd').mkdir()
        for i,p in enumerate(plates,1):
            base=f'{name}-plate-{i}'
            neutral=d/'print'/(base+'.3mf')
            saved=d/'print'/(base+'.gcode.3mf')
            inputs=[(Path(fn).stem,Path(fn).name,x,y,0) for fn,x,y in p['items']]
            expected,meta=s.build_neutral_3mf(dict(items=inputs,portable_3mf=neutral.name),neutral)
            for (_,a),(_,b) in combinations(expected,2):
                assert np.any(np.maximum(a.bounds[0]-b.bounds[1],b.bounds[0]-a.bounds[1])>=2),'Overlapping placement bounds'
            shutil.copy2(neutral,tmp/neutral.name)
            res=subprocess.run([s.ORCA_BIN,'--datadir',str(tmp/'dd'),'--load-settings',f"{tmp}/machine.json;{tmp}/process.json",'--load-filaments',str(tmp/'filament.json'),'--arrange','0','--slice','0','--outputdir',str(tmp),'--export-3mf',saved.name,neutral.name],cwd=tmp,capture_output=True,text=True)
            if res.returncode or not (tmp/saved.name).exists():raise RuntimeError(res.stdout[-1200:]+res.stderr[-1200:])
            shutil.copy2(tmp/saved.name,saved)
            check=s.verify_3mf_solids(saved,expected)
            metrics,segs=s.parse_gcode_from_3mf(saved)
            # The R3 parser doesn't recognize all filament length units.
            if metrics['estimated_filament_m']==0: del metrics['estimated_filament_m']
            assert metrics['md5_verified'] and metrics['brim_skirt_extrusion_mm']==0
            x,y,u,v=metrics['extrusion_xy_bounds_mm']
            assert min(x,y,270-u,270-v)>=5
            print(base,metrics,flush=True)
            img=render(segs,d)
            img.crop((0,0,1200,440)).save(d/(base+'.png'))
            results.append(dict(name=p['name'],file='print/'+saved.name,geometry='print/'+neutral.name,image=base+'.png',sha256=s.sha256_file(saved),metrics=metrics,checks=check))
    (d/'slices.json').write_text(json.dumps(results,indent=2)+'\n')
if __name__=='__main__':
    for name in sys.argv[1:] or ['codex','hydrogen']:run(name)
