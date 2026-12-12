"""Generate Saddle service geometry and access checks in display coordinates (mm).
x right from front, h up, d toward the rear. No supplier mesh is distributed.
"""
from verify import ROOT, solid, clash, tm, np, json, mf
from math import pi, sin, cos

out = ROOT/'codex'
meta = json.loads((out/'scene.json').read_text())
parts, ports = [], []
navy, blue, tin, dark, ivory, gold = '17446d','165077','afbdc8','1f2d39','fff5d9','ecb24d'
def box(name, centre, size, colour, shape='box'):
    parts.append(dict(id=name,c=centre,s=size,color=colour,shape=shape))

def bounds(c,s):
    return np.array([np.subtract(c,np.multiply(s,.5)),np.add(c,np.multiply(s,.5))])

def union(a,b):
    return np.array([np.minimum(a[0],b[0]), np.maximum(a[1],b[1])])

box('back',[1.65,-2.69,2.2],[165.4,98.22,4],tin)
box('film',[-2,9.42,5.35],[110,74,.3],'637285')
for h in (-32.87,32.78):
    box('rail',[1.5,h,4.7],[161,11,1],'8997a2')
    for x in (-61.61,64.59):
        box('boss',[x,h,6.45],[6,6,2.5],tin,'round')
        box('thread',[x,h,7.71],[3,3,.1],dark,'round')
box('pcb',[-2.08,6.83,8.5],[106.02,67.14,1.6],navy)
box('pcb',[8.93,43.335,8.5],[84,5.87,1.6],navy)
for x in (-22.51,35.49):
    for h in (-22.07,26.98):
        box('screw',[x,h,9.8],[6.28,6.28,1],tin,'round')
        for w,y in [(3,.6),(.6,3)]: box('screw',[x,h,10.34],[w,y,.09],dark)
box('radio',[-43.7,33.575,9.7],[18,25.51,.72],dark)
box('radio',[-43.7,30.68,11.25],[15.8,17.6,2.3],tin)
for i in range(8):
    box('radio',[-51+2*i,43,10.12],[.42,3.6,.11],gold)
    if i<7: box('radio',[-50+2*i,41.4+3.2*(i%2),10.12],[2,.42,.11],gold)
for x,h,w,l in [(24,6,5,4),(22.5,37,4.4,4),(22.5,29.6,2.62,5.8),
                (27,-15,5,4),(-15.43,34.66,2.62,5.8),(-15.43,41.7,4.4,4),
                (27.5,12.91,4,4),(-10,-7,3.5,6),(21.9,-5.6,4,4)]:
    box('ic',[x,h,10.22],[w,l,1.7],dark)
    for sign in (-1,1):
        for k in range(4): box('pin',[x+sign*(w/2+.52),h+(k-1.5)*1.1,9.67],[1.1,.48,.6],tin)
for x,h,width,length,sign in [(-.72,21.14,26,12,1),(3.08,-12.14,6.84,14,-1)]:
    box('flex',[x,h+sign*length/2,10.72],[width-1,length,.36],'d8842a')
    box('flex',[x,h,10.47],[width,4.4,2.34],ivory)
    box('flex',[x,h+1.6*sign,11.67],[width-1,1,.4],dark)
    for k in range(int(width-2)):
        box('flex',[x-width/2+k+1.5,h+sign*(length/2+1.25),10.92],[.28,length-2.5,.04],gold)
for i in range(3):
    box('led',[47.9,25.58+i*2.15,9.84],[2.4,1.18,.94],['a3d584','ffc665','ff6759'][i])
    box('H2',[12.45+i*2,-14.8,9.45],[1.45,2.4,.22],tin)
for id,x,w in [('RESET',-6.98,6.1),('BOOT',4.12,6.1),('SW1',14.76,9)]:
    box(id,[x,43.42,11.1],[w,3.4,3.6],tin)
    box(id,[x,46,11.1],[2.7,1.84,1.45],dark)
for id,x in [('J4',32.36),('J5',44.01)]:
    box(id,[x,38.86,10.55],[7.62,2.58,2.54],dark)
    for i in (-1,0,1): box(id,[x+2.54*i,43,10.45],[.6,5.8,.6],gold)
    box(id,[x+1.27,43,10.55],[4.96,5.6,2.55],'ffc350')
box('SD1',[-36.27,-19.15,10.22],[16.1,15,1.85],tin)
box('SD1',[-36.27,-26.65,10.25],[12,.14,1.26],dark)

# The same boxes, withdrawal strokes and centreline samples drive the web viewer.
def port(id,title,color,face,direction,size,stroke,diameter,run,radius,turn,fingerAxis,kind):
    u=np.array(direction,float)
    a=np.array(face,float)
    s=np.array(size,float)
    length=float(abs(u)@s)
    center=a+u*length/2
    boot=bounds(center,s)
    pull=union(boot,boot+u*stroke)
    grip=[]
    for side in (-1,1):
        # Two 6 mm finger pads with 10 mm contact breadth, at least 6 mm long.
        delta=np.eye(3)[fingerAxis]
        dim=np.maximum(s,10.)
        dim[abs(u)>0]=min(10,length)
        dim[fingerAxis]=6
        g=bounds(center+delta*side*(3+s[fingerAxis]/2),dim)
        g=union(g,g+u*min(stroke,10))
        # Include the reach from the back, not just the pinch beside the plug.
        g[1,2]=max(38.,g[1,2])
        grip.append(g)
    v=np.array(turn)
    start=a+u*(length+run)
    path=[a+u*length,start]
    for t in np.linspace(0,pi/2,17)[1:]:
        path.append(start+radius*(u*sin(t)+v*(1-cos(t))))
    path.append(path[-1]+v*17)
    ports.append(dict(id=id,title=title,color=color,kind=kind,face=a,unit=u,stroke=stroke,
        boot=boot,pull=pull,grip=grip,path=path,diameter=diameter,radius=radius))

for id,h,title,color in [('USB',10.53,'Native USB-C','007c83'),('UART1',-4.57,'UART USB-C','b54c23')]:
    box(id,[-51.285,h,10.47],[7.53,9.58,4.16],tin)
    box(id,[-55.055,h,10.47],[.05,8.65,3.42],dark)
    box(id,[-55.095,h,10.47],[.06,6.7,.72],blue)
    port(id,title,color,[-55.2,h,10.47],[-1,0,0],[19,12.4,6.8],54,4,35,20,[0,0,1],1,'usb')
for id,x,h,n,title,color,sign in [
    ('H3',-51.98,-17.64,4,'UART2','9951aa',-1),
    ('J8',47.9,-13.78,3,'ADC','bf5c27',-1),
    ('J6',47.94,-6.62,2,'CAN','3858b4',-1),
    ('H1',47.94,1.56,4,'I²C','00775b',1),
    ('J7',47.92,9.68,2,'RS-485','a33953',1)]:
    l=2*n+2
    box(id,[x,h,9.7],[5,l,.8],ivory)
    for side in (-1,1):
        box(id,[x+side*2.23,h,13.65],[.54,l,7.1],ivory)
        box(id,[x,h+side*(l/2-.32),13.85],[5,.64,7.5],ivory)
    for i in range(n): box(id,[x,h+2*i-n+1,12.45],[.56,.56,5.1],gold)
    port(id,title,color,[x,h,17.6],[0,0,1],[6.5,l-.4,8],25,3.6 if n==4 else 3,
         18,14,[sign if id=='H3' else 1,0,0],0,'harness')
box('J3',[44.62,18.46,12.15],[8,9.5,5.7],ivory)
box('J3',[40.6,18.46,11.95],[.08,5,3.9],dark)
port('J3','Battery','816101',[40.62,18.46,12.4],[-1,0,0],[6,5.8,4.3],9,2.6,2,8,[0,0,1],1,'battery')


def local(mesh):
    mesh.apply_translation([0,-71.5,-47.8])
    mesh.apply_scale([1,-1,1])
    return solid(mesh)
# At the 110-degree stop, express fixed solids in lid coordinates.
case={}
for p in meta['parts']:
    if p['role'] in ('screen','reserve'): continue
    m=tm.load_mesh(out/p['file'])
    if not p['lid']:
        ax=np.array(meta['axis'])
        m.apply_translation(-ax)
        m.apply_transform(tm.transformations.rotation_matrix(110*pi/180,[1,0,0]))
        m.apply_translation(ax)
    if p['role']=='pad': m=m.bounding_box.to_mesh()
    case[p['file'][6:-4]]=local(m)

def cub(b):
    return mf.Manifold.cube(b[1]-b[0]).translate(b[0])

def wire(p):
    # Boxes enclose every segment with 0.05 mm extra for arc sagitta.
    r=p['diameter']/2+.05
    return [np.array([np.minimum(a,b)-r,np.maximum(a,b)+r]) for a,b in zip(p['path'],p['path'][1:])]

def hits(b,stop,ignore='',margin=0):
    expanded=b+np.array([[-margin],[margin]])
    hit={k for k,m in case.items() if clash(cub(expanded),m)>.00001}
    for k,ob in stop:
        if k!=ignore and np.min(np.minimum(expanded[1],ob[1])-np.maximum(expanded[0],ob[0]))>.00001:
            hit.add(k)
    return sorted(hit)

def many(seq,obs,key='',margin=0):
    return sorted({k for b in seq for k in hits(b,obs,key,margin)})

board=[(p['id'],bounds(p['c'],p['s'])) for p in parts]
# Preserve a clear rail span for the recessed ports. Film is the outermost backing here.
for k,b in board:
    assert not hits(union(b,b+[0,127,0]),[]), ('bare insertion',k)
allCables=[(p['id'],b) for p in ports for b in [p['boot'],*wire(p)]]
for p in ports:
    k=p['id']
    q=p['pull']
    # Free space outside the mating face. Seating at the socket is intentional.
    frame=hits(q,[])
    full=board+allCables
    # Pull the connected lead with the plug for the whole withdrawal stroke.
    tow=[union(b,b+p['unit']*p['stroke']) for b in wire(p)]
    p['checks']=dict(frame=frame,body=hits(q,full,k),cable=many(tow,full,k),
        grip=many(p['grip'],full,k),solo=many(p['grip'],board,k),
        seated=many([p['boot'],*wire(p)],full,k))
    lo,hi=0,20
    for _ in range(12):
        mid=(lo+hi)/2
        if hits(q,[],margin=mid): hi=mid
        else: lo=mid
    p['checks']['caseGap']=int(lo*100)/100
    p['checks']['loss']=many([q,*tow],allCables,k,.3)
    wide=[]
    for g in p['grip']:
        a=g.copy()
        for j in [0,1]:
            if p['unit'][j]: continue
            if a[1,j]-a[0,j]<7:
                a[int(a[0,j]>p['face'][j]),j]+=4 if a[0,j]>p['face'][j] else -4
            else: a[:,j]+=[-2,2]
        wide.append(a)
    p['wide']=wide
    p['checks']['wide']=many(wide,full,k)
    p['checks']['soloWide']=many(wide,board,k)
    p['checks']['soloCable']=many([q,*tow],board,k)
    print(k,p['checks'])

service=[]
for id,title,x,h,d,w,step in [('SD1','microSD',-36.27,-26.8,10.25,13,-49),
    ('RESET','Reset',-6.98,47,11.1,8,22),('BOOT','Boot',4.12,47,11.1,8,22),
    ('SW1','UART select',14.76,47,11.1,10,22),('J4','RS-485 jumper',32.36,46.4,10.55,8,22),
    ('J5','CAN jumper',44.01,46.4,10.55,8,22)]:
    b=bounds([x,h+step/2,d],[w,abs(step),2 if step<0 else 5])
    service.append(dict(id=id,title=title,face=[x,h,d],pull=b,checks=hits(b,board+allCables,id)))
    print(id,service[-1]['checks'])
alt=bounds([56.12,18.46,12.4],[15,5.8,4.3])
extra=dict(batteryOut=hits(alt,board+allCables,'J3'),outBox=alt,
           largeUSB=hits(bounds([-91.7,10.53,10.47],[73,18,15.6]),[]))
print(extra)
assert extra['largeUSB'] and 'frame' in extra['batteryOut'] and len(ports)==8
assert all(not p['checks'][key] for p in ports for key in ('seated','body','cable','loss'))
assert not any(s['checks'] for s in service)
assert any('frame' in p['checks']['grip'] for p in ports)
assert any('J6' in p['checks']['grip'] for p in ports)
assert [p['id'] for p in ports if not p['checks']['grip']]==['H1']
assert not any(not p['checks']['wide'] for p in ports)
assert all(not p['checks']['solo'] for p in ports if p['id'] in ('J6','J7','J8','H1'))

def clean(a):
    if isinstance(a,dict): return {k:clean(v) for k,v in a.items()}
    if isinstance(a,(list,tuple,np.ndarray)): return [clean(v) for v in a]
    if isinstance(a,(float,np.floating)):return round(float(a),5)
    if isinstance(a,np.integer): return int(a)
    return a
if __name__=='__main__':
    payload=clean(dict(parts=parts,ports=ports,service=service,extra=extra))
    (out/'board.json').write_text(json.dumps(payload,ensure_ascii=False,separators=(',',':'))+'\n')
