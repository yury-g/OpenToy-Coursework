# SPDX-License-Identifier: MIT
import array, json, struct, zlib
from pathlib import Path
N=120000; W=400;H=300
names=['plasma-default','plasma-min','plasma-max-zoom2.5','spiral-default','spiral-negative-maxturns-zoom4','spiral-wide']
def png(path,rows,w,h):
 def chunk(t,d):return struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d)&0xffffffff)
 raw=b''.join(b'\0'+r for r in rows)
 Path(path).write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,0,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b''))
def read(f):
 g=array.array('f');g.frombytes(f.read(4*N));return g,f.read(N),f.read(N)
def frac(a,b):return sum(x!=y for x,y in zip(a,b))/N
records=[]; panel=[]
with open('base-patterns.bin','rb') as bf,open('candidate-patterns.bin','rb') as cf:
 for c in range(6):
  for phase in [0,60000,3600000]:
   prev=None;maxgray=0;bd=[];fd=[];bt=[];ct=[];btb=[];ctb=[];blockmax=0
   for fr in range(8):
    a,b,d=read(bf);x,y,z=read(cf)
    maxgray=max(maxgray,max(abs(v-u) for v,u in zip(a,x)))
    bd.append(frac(b,y));fd.append(frac(d,z))
    for by in range(0,H,10):
     for bx in range(0,W,10):
      delta=sum(sum(z[(by+j)*W+bx:(by+j)*W+bx+10])-sum(d[(by+j)*W+bx:(by+j)*W+bx+10]) for j in range(10))/100
      blockmax=max(blockmax,abs(delta))
    if prev:
     pb,pd,py,pz=prev;bt.append(frac(pd,d));ct.append(frac(pz,z));btb.append(frac(pb,b));ctb.append(frac(py,y))
    prev=b,d,y,z
    if c in [0,2,3,4] and phase in [0,3600000] and fr==7:
     rows=[bytes(v*255 for v in d[j*W:(j+1)*W])+bytes(v*255 for v in z[j*W:(j+1)*W])+bytes((u!=v)*255 for u,v in zip(d[j*W:(j+1)*W],z[j*W:(j+1)*W])) for j in range(H)]
     png(f'{names[c]}-{phase}-floyd.png',rows,1200,300)
   rec=dict(case=names[c],phase_ms=phase,max_gray=maxgray,bayer_diff_max=max(bd),floyd_diff_max=max(fd),max10x10_white_delta=blockmax,floyd_turnover_base=sum(bt)/len(bt),floyd_turnover_candidate=sum(ct)/len(ct),floyd_turnover_delta_max=max(abs(a-b) for a,b in zip(bt,ct)),bayer_turnover_delta_max=max(abs(a-b) for a,b in zip(btb,ctb)))
   records.append(rec);print(json.dumps(rec))
Path('pattern-results.json').write_text(json.dumps(records,indent=2)+'\n')
