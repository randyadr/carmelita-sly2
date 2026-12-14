"""Run compiled Triangle latch, shoulder targeting and bolt update adapters.
Drive the original owner lookup against a mock world and game services."""
from pathlib import Path
f=Path(__file__).with_name('aim.py')
exec(compile(f.read_text().split("if 'balance' in sys.argv:")[0],str(f),'exec'))
site(0x42d8de,'shock_launch')
site(0x510c69,'shock_tick')
step(0);step(16,1,1,1);step(0,1,1);step(128,1,1);square(True)
g1,g2,b1,b2,vector,pointers,p2=[alloc(1024) for i in range(7)]
write(objects,'QQ',prop,p2)
write(base+0x14b11c0,'QQQ',objects,objects+16,objects+16)
write(pointers,'QQ',g1,g2)
write(vector,'QQQ',pointers,pointers+16,pointers+16)
for g,b in ((g1,b1),(g2,b2)):
 write(g,'Q',b);write(g+0x204,'i',4);write(b+0x92,'B',1)
for p in (prop,p2):write(p+0x92,'B',1)
pos={b1:(920.,42.,-30.),b2:(900.,-180.,-30.),prop:(0.,0.,0.),p2:(0.,0.,0.)}
vel={prop:(1200.,0.,0.),p2:(1200.,0.,0.)}
updates=[]
def vec3(p):return struct.unpack('<3f',m.mem_read(p,12))
def give(out,body,p):write(out,'fff',*p[body]);return out
def change(obj,at,*_):
 updates.append(obj);vel[obj]=vec3(at);return 0
def regsvc(name,fn):srv[syms[name]]=fn
regsvc('native_guards',vector)
regsvc('native_guard',lambda b,*_: {b1:g1,b2:g2}.get(b,0))
regsvc('guide_center',lambda a,b,*_:give(a,b,pos))
regsvc('guide_velocity',lambda a,b,*_:give(a,b,vel))
regsvc('skate_velocity',change)
regsvc('shock_native_owner',0)
regsvc('aim_shoulder_eligible',1)
src,goal,frac=alloc(16),alloc(16),alloc(16)
write(src,'fff',0.,0.,0.);write(goal,'fff',1800.,0.,0.);write(frac,'f',1.)
invoke(syms['guide_camera'],src,goal,frac)
assert vec3(goal)==(920.,42.,0.)
def launch(p):
 old=ct[syms['shock_native_owner']]
 invoke(syms['shock_launch'],p,player)
 assert ct[syms['shock_native_owner']]==old+1
def tick(p):
 invoke(syms['shock_tick'],p)
 assert reg(UC_X86_REG_RAX)==player
def advance(dt):write(clock,'f',read(clock,'f')+dt)
launch(prop)
regsvc('aim_shoulder_eligible',0)
write(base+syms['shock_target'],'Q',b2)
write(base+syms['aim_lock'],'Q',b2)
launch(p2)
# Move the HUD selection after release. Moving guards stay independent.
write(base+syms['aim_lock'],'Q',0)
for i in range(36):
 advance(1/60)
 pos[b1]=(920.,42.+3*i,-30.)
 pos[b2]=(900.,-180.+2*i,-30.)
 n=len(updates)
 for p in (prop,p2):
  tick(p);tick(p)
  assert abs(math.hypot(*vel[p])-1200)<.02
  pos[p]=tuple(x+v/60 for x,v in zip(pos[p],vel[p]))
 assert updates[n:]==[prop,p2],updates[n:]
assert pos[prop][1]>75 and pos[p2][1]<-70,(pos[prop],pos[p2])
print('PASS two concurrent bolts in 36 frames. Original shoulder lock and regular HUD lock follow different moving guards. One update per tick.',pos[prop],pos[p2])
# Removal, death, reuse and unrelated game effects.
write(g1+0x204,'i',0);write(vector+8,'Q',pointers+8);advance(.02);n=len(updates)
tick(prop);tick(p2)
write(g1+0x204,'i',4);write(vector+8,'Q',pointers+16);advance(.02);tick(prop);tick(p2)
assert len(updates)==n
write(base+syms['shock_target'],'Q',0);launch(prop);advance(.02);tick(prop)
assert len(updates)==n
write(base+syms['aim_lock'],'Q',b1);launch(prop)
write(base+syms['shot_aimed'],'B',0);launch(prop);advance(.02);tick(prop)
assert len(updates)==n
write(base+syms['shot_aimed'],'B',1);launch(prop);write(world,'I',124);advance(.02)
invoke(syms['shock_tick'],prop);assert reg(UC_X86_REG_RAX)==0 and len(updates)==n
write(world,'I',123)
regsvc('ob_triangle_active',0)
launch(prop);advance(.02);tick(prop)
assert len(updates)==n
invoke(syms['shock_tick'],b1);assert reg(UC_X86_REG_RAX)==0
print('PASS missing or dead guard, unmarked shot, recycled bolt, world switch, non-Triangle mode and unrelated object')
