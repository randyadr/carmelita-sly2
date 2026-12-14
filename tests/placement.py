"""Run the compiled Default 1.5 on synthetic poses using the native curve evaluator."""
from pathlib import Path
src=Path('tests/animation.py').read_text()
def part(a,b):return src[src.index(a):src.index(b,src.index(a))]
exec(src[:src.index('for outfit in range(3):')]+part('rig=json.loads','worst=0')+part('ids=[15,18,21,23,25,27,29,32','def check_straps')+part('wire,player_xf,draw_matrix=','def wire_sample')+part('curve=0x2fa000','for slope in (-.43')+part('def body(i,p=None):','for slope in (-.65'))
wd(addr('motion_flags'),19)
state.update(aim=0,shot=0,size=1,lift=0)
def measure():
 draw();assert call(branch(0x5a6594),root,draw_matrix)&255
 pts=[]
 for j,k in ((91,94),(89,97)):
  rigid(j,j+1,k)
  pts.append(body(k,add(at(k),(9,0,-13.25))))
 return pts
maxerr=0
maxstep=0
count=0
for idx,slope in enumerate((-.68,0,.68)):
 write(curve+512,struct.pack('<6f',-400,0,280-400*slope,400,0,280+400*slope))
 for scale in (.85,1,1.15):
  state.update(size=scale,lift=280*(1-scale))
  for frame in range(41):
   phase=frame*math.pi/10
   speed=180 if frame<20 else -180 if frame<40 else 0
   x=min(frame,40-frame)*4
   z=280+x*slope
   matrix(player_xf+64,(x*scale,0,280+x*slope*scale))
   wf(pup+0x164,speed);wf(addr('clock_state'),500+idx*10+frame/30)
   wd(addr('native_frame'),frame)
   expected=[]
   for j,k,r in ((91,94,1),(89,97,-1)):
    step=24*r*math.cos(phase)
    high=max(0,16*r*math.sin(phase))
    expected.append((scale*(x+step),high*scale))
    matrix(bone(j)+64,(x,r*14,z+125+2*math.sin(frame*.4)))
    matrix(bone(j+1)+64,(x+32+step*.5,r*12,z+62+high/2))
    putmat(bone(k)+64,(r,0,0),(0,1,0),(0,0,r),(x-9+step,r*15,z+13.25+step*slope+high+5))
   pts=measure()
   if frame in (1,19,20,40):assert pts==measure()
   for (u,v,h),(target,rise) in zip(pts,expected):
    if not speed:rise=0
    err=abs(h-280-slope*u-rise)
    if rise<.01:err=max(err,abs(v))
    if rise>14:assert 5*scale<abs(v)<11.01*scale
    maxerr=max(maxerr,err)
    if speed:maxstep=max(maxstep,abs(u-target))
    assert maxerr<.01 and maxstep<.01,(slope,scale,frame,pts,expected,maxerr,maxstep)
   if not speed:assert abs(math.dist(*pts)-36*scale)<.01
   count+=1
print('PASS',count,'flat, uphill and downhill frames including reverse, idle, repeated draws, contact, swing height and leg lengths')
print('Max contact/height error',maxerr,'max fore/aft deviation while walking',maxstep)
write(curve+512,struct.pack('<6f',-400,0,280,400,0,280))
exec(part('# Turn across the line','# Native four-segment rope'))
exec(part('locations=[', 'wd(addr(\'motion_flags\'),23)'))
errors=[]
for sample in range(64):
 pts=walkframe(lengths[2]-92+3*sample,sample)
 errors.append(min(map(along,pts)))
assert max(errors)<.01,max(errors)
print('PASS curved rope, 64 samples, largest support error',max(errors))
