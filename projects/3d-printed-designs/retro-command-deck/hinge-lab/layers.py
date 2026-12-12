"""Measure same-layer U1 outer and overhang centerlines against each hinge's two solid contours."""
from slice import s,lab
import json
import numpy as np
import trimesh as tm
import shapely as sh
from PIL import Image, ImageDraw

def measure(d):
    result=[]
    scene=json.loads((d/'scene.json').read_text())
    for plate,rec in zip(scene['plates'],json.loads((d/'slices.json').read_text())):
        hinges=[i for i in plate['items'] if i[0].endswith(('left.stl','right.stl','hinge.stl'))]
        if not hinges:continue
        _,layers=s.parse_gcode_from_3mf(d/rec['file'])
        for file,x,y in hinges:
            m=tm.load_mesh(d/file)
            m.apply_translation([x-m.bounds[:,0].mean(),y-m.bounds[:,1].mean(),-m.bounds[0,2]])
            bodies=m.split()
            assert len(bodies)==2 and all(b.is_volume for b in bodies)
            (x0,y0,_),(x1,y1,h)=m.bounds
            results=[]
            preview=[]
            for z,paths in sorted(layers.items()):
                if z<.19 or z>h+.01:continue
                edges=np.array([[[a,b],[c,e]] for a,b,c,e,k in paths if k in ('Outer wall','Overhang wall')
                        and x0-1<a<x1+1 and y0-1<b<y1+1])
                if not len(edges):continue
                points=sh.points(edges.mean(axis=1))
                def contour(body):
                    lines=tm.intersections.mesh_plane(body,[0,0,1],[0,0,z-.10])
                    return sh.multilinestrings(sh.linestrings(lines[:,:,:2]))
                dist=[sh.distance(points,contour(b)) for b in bodies]
                first=dist[0]<dist[1]
                if first.all() or not first.any():continue
                groups=[edges[first],edges[~first]]
                a,b=[sh.multilinestrings(sh.linestrings(g)) for g in groups]
                space=a.distance(b)
                width=.50 if z<.21 else .42
                results.append(dict(z=z,center=round(space,3),estimate=round(space-width,3)))
                preview.append(groups)
            assert len(results)>=round(h/.2)-2
            tight=min(range(len(results)),key=lambda i:results[i]['estimate'])
            print(d.name,file,len(results),results[tight],results[0],flush=True)
            result.append(dict(part=file,xy=[x,y],layers=len(results),minimum=results[tight],first=results[0],middle=results[len(results)//2]))
            if len(result)==1:
                img=Image.new('RGB',(1350,525),'#f5f5f0')
                dr=ImageDraw.Draw(img)
                scale=405/max(x1-x0,y1-y0)
                for col,k in enumerate([0,tight,len(results)//2]):
                    for color,group in zip(('#196965','#e55423'),preview[k]):
                        for (a,b),(c,e) in group:
                            dr.line((225+450*col+(a-x)*scale,225-(b-y)*scale,225+450*col+(c-x)*scale,225-(e-y)*scale),fill=color,width=max(1,round(scale*(.50 if k==0 else .42))))
                    dr.text((col*450+24,453),f"Z {results[k]['z']:.2f} mm   /   gap estimate {results[k]['estimate']:.2f} mm",font_size=20,fill='#153444')
                img.save(d/'hinge-walls.png')
    assert len(result)==2
    (d/'walls.json').write_text(json.dumps(result,indent=2)+'\n')

if __name__=='__main__':
    for name in ['codex','hydrogen']:measure(lab/name)
