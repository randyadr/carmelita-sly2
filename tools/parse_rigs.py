from pathlib import Path
import json,struct,math,hashlib

class R:
 def __init__(self,b,at=15,end=None):self.b=b;self.at=at;self.end=len(b) if end is None else end
 def raw(self,n):
  assert 0<=n<=self.end-self.at
  q=self.b[self.at:self.at+n];self.at+=n;return q
 def get(self,f):
  q=struct.unpack('<'+f,self.raw(struct.calcsize('<'+f)));return q[0] if len(q)==1 else list(q)

def parse(b,at=15,end=None,game=3):
 r=R(b,at,end);nx=r.get('h');assert 0<=nx<=512;x=[]
 for i in range(nx):
  start=r.at;parent,kind,tag,flags=r.get('hhiB');assert flags<64
  jobs=r.raw((4 if flags&1 else 8 if flags&2 else 0)+(1 if flags&4 else 0)+(51 if flags&8 else 0)+(9 if flags&16 else 0)+(12 if flags&32 else 0))
  norm=bytearray(jobs)
  if game==3:
   j=4 if flags&1 else 8 if flags&2 else 0
   for flag,n in [(4,1),(8,51),(16,9)]:
    if flags&flag:
     mode=norm[j];norm[j]=mode if mode<6 else 0 if mode==6 else mode-1;j+=n
  origin=None
  mat=[[1.,0.,0.,0.],[0.,1.,0.,0.],[0.,0.,1.,0.],[0.,0.,0.,1.]]
  if kind in (8,14):
   origin=r.get('h')
   if 0<=origin<i:
    for a in range(3):mat[a][3]=-x[origin]['mat'][a][3]
  else:
   v=r.get('12f')
   for a in range(3):
    for c in range(4):mat[a][c]=v[3*c+a]
  assert all(math.isfinite(v) for row in mat for v in row)
  x.append(dict(index=i,start=start,parent=parent,kind=kind,tag=tag,flags=flags,jobs=jobs.hex(),jobs_sly2=norm.hex(),origin=origin,mat=mat))
 pairs=[]
 for _ in range(r.get('B')):
  upper,lower,end=r.get('3h');vb=r.get('3f');target=r.get('h');va=r.get('3f');pairs.append(dict(upper=upper,lower=lower,end=end,target=target,vecA=va,vecB=vb))
 links=[r.get('hhbb') for _ in range(r.get('b'))]
 chains=[]
 for _ in range(r.get('b')):
  cfg=r.raw(41).hex();n=r.get('b');chains.append(dict(cfg=cfg,refs=[r.get('h') for _ in range(n)]))
 refs=r.get('3h')
 return dict(xfs=x,pairs=pairs,links=links,chains=chains,refs=refs,start=at,end=r.at,bytes=r.at-at,sha256=hashlib.sha256(b[at:r.at]).hexdigest())

