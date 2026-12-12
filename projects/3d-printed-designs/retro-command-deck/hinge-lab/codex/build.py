"""Export Saddle and its assembly at the travel position. Run from any directory."""
import json, subprocess, shutil
from pathlib import Path
import trimesh as tm
import numpy as np
D=Path(__file__).resolve().parent
R=D.parents[1]/'revisions/r3-stand'
out=D/'scene'
out.mkdir(exist_ok=True)
(D/'print').mkdir(exist_ok=True)
for n in 'base left right fixed leaf leafL board knob shaft reserve'.split():
    dest=(D/'print' if n in ('base','left','right') else out)/(n+'.stl')
    subprocess.run(['openscad','--backend=Manifold','--export-format','binstl','-D',f'part="{n}"','-o',str(dest),'parts.scad'],cwd=D,check=True,capture_output=True)
shutil.copyfile(R/'print/screen_holder.stl',D/'print/SH1.stl')
parts=[]
def place(name,src,role,t,group='fixed',lid=False,rot=np.eye(3),lift=None):
    mesh=tm.load_mesh(src)
    mesh.apply_transform(np.vstack([np.column_stack([rot,t]),[0,0,0,1]]))
    file='scene/'+name+'.stl'
    mesh.export(D/file)
    parts.append(dict(file=file,role=role,lid=lid,group=group,out=lift or ([0,0,0] if group=='fixed' else [0,0,52])))
place('tray',D/'print/base.stl','base',[0,0,0])
for side,x in [('L',-93.8),('R',93.8)]:
    for k,n in enumerate(['fixed','leafL' if side=='L' else 'leaf']):
        place(side+str(k),out/(n+'.stl'),'pivot',[x+11,158,57],'fixed',bool(k),[[0,0,-1],[-1,0,0],[0,1,0]])
for n,src,role in [('frame',D/'print/SH1.stl','lid')]+[(n,R/f'cad/sim/asm_sh1_local_{n}.stl','screen') for n in ('rear','glass','active')]:
    place(n,src,role,[0,133,57],'fixed' if n=='frame' else 'screen',True,[[1,0,0],[0,0,-1],[0,1,0]],[0,0,0] if n=='frame' else [0,-127,0])
for i,x in enumerate([-37,18,73],1):
    for n in ['knob','shaft','board']:
        place(n+str(i),out/(n+'.stl'),'knob',[x,85,6.4],'knob'+str(i))
place('gamepad',D.parents[4]/'hardware/qwiic-oled/source/5743-mini-gamepad-qt.stl','pad',[18-25.4,31-11.43,6.4],'pad')
place('future',out/'reserve.stl','reserve',[-86,65,6.4],'reserve')
for n in 'fixed leaf leafL board knob shaft reserve'.split(): (out/(n+'.stl')).unlink()
plates=[dict(name='Base + two hinges',items=[['print/base.stl',135,97],['print/left.stl',93,225],['print/right.stl',177,225]]),dict(name='SH1 screen holder',items=[['print/SH1.stl',135,135]])]
(D/'scene.json').write_text(json.dumps(dict(title='Saddle',axis=[0,158,57],open=110,parts=parts,plates=plates,gaps=dict(radial=.45,axial=.6,glass=.5),notes='Lift-out screen in two wide saddles. Printed-in-place pivots bolt to the tray. Controls drop onto built-in board supports.'),indent=2)+'\n')
