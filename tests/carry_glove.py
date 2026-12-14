"""Exercise both draw orders and the shipped glove material call."""
from pathlib import Path
src=Path('tests/animation.py').read_text()
def part(a,b):return src[src.index(a):src.index(b,src.index(a))]
setup=src[:src.index('for outfit in range(3):')]+part('rig=json.loads','worst=0')+part('ids=[15,18,21,23,25,27,29,32','def check_straps')+part('wire,player_xf,draw_matrix=','def wire_sample')+part('curve=0x2fa000','for slope in (-.43')
setup=setup.replace('if a!=root:ret(0);return','''if a==item:
   # Separate prop pass, e.g. before native foot centering.
   matrix(c,(0,0,6*state['blend']));ret(1);return
  if a!=root:ret(0);return''')
exec(setup)
item=0x2f8500
def extra(u,pc,sz,ctx):
 r=pc-B
 if r==S['wire_carried']:ret(int(R(REG[0])==item and state['held']))
 elif r==S['mm_attachment']:W(UC_X86_REG_XMM0,float_bits(state['blend']));ret()
U.hook_add(UC_HOOK_BLOCK,extra)
def size(obj,ptr):
 assert call(branch(0x5a6594),obj,ptr)&255
 return struct.unpack('<16f',read(ptr,64))
cargo=draw_matrix+128
state.update(aim=0,shot=0,lift=0,held=True,blend=1.)
def sample(i,slope):
 x=(i if i<12 else 24-i)*4
 z=280+x*slope
 matrix(player_xf+64,(x,0,z))
 matrix(bone(15)+64,(x,0,z+170))
 wf(pup+0x164,120 if i<12 else -120)
 wf(addr('clock_state'),100+serial*3+i/30)
 wd(addr('native_frame'),serial*50+i)
 for j,k,side in ((91,94,1),(89,97,-1)):
  matrix(bone(j)+64,(x,side*16,z+133))
  matrix(bone(j+1)+64,(x+30,side*16,z+71))
  putmat(bone(k)+64,(side,0,0),(0,1,0),(0,0,side),(x-9+side*5,side*16,z+20))
 state['shift']=((-1)**(i//4)*52,(-1)**(i//3)*17)
serial=0
for mode in [3,23,7]:
 wd(addr('motion_flags'),mode)
 for slope in [0,-.43,.55]:
  serial+=1
  write(curve+512,struct.pack('<6f',-250,0,280-250*slope,250,0,280+250*slope))
  state.update(size=1.,lift=0)
  for i in range(24):
   sample(i,slope)
   if i%2==0:early=size(item,cargo)
   draw();body=size(root,draw_matrix)
   if i%2==0:assert max(abs(a-b) for a,b in zip(early,body))<.002,(mode,i,slope,early,body)
   # The engine is free to restore the source rig after the body draw.
   state['shift']=(14,-28)
   assert size(item,cargo)==body
   assert math.dist(point(cargo,at(15)),point(draw_matrix,output(15,at(15))))<.002
   assert abs(body[13])<3
  state['blend']=.5
  assert max(abs(m-.5*(body[j]+int(j%5==0))) for j,m in enumerate(size(item,cargo)))<.001
  state['blend']=1.
 print('PASS treasure on torso during both draw orders, pickup blend, reversal and slopes for mask',mode)
for mode in [11,15,19]:
 serial+=1;wd(addr('motion_flags'),mode);sample(0,0)
 assert size(item,cargo)[14]==6
wd(addr('motion_flags'),3)
for test in ['released','ground','stale','unloaded','switch']:
 serial+=1;sample(0,0)
 if test=='released':state['held']=False
 if test=='ground':wd(actor+0x1410,1)
 if test=='stale':wd(world,777)
 if test=='unloaded':wq(actor+0xc48,0)
 if test=='switch':state['current']=0
 assert size(item,cargo)[14]==6,test
 state.update(held=True,current=lo);wd(world,16);wd(actor+0x1410,7);wq(actor+0xc48,wire)
print('PASS classic choices, release, dismount, stale world, missing wire, player switch')
group,out,subglob=0x2d5000,0x2d6000,0x2d7000
def material(outfit=2,tag=8610,owner=2,kind=0,obj=root):
 wd(pup,outfit);wd(group+24,tag);wd(group+34,owner);wb(group+8,kind)
 wq(stack+40,subglob)
 assert call(branch(0x55df07),out,obj,31,group)==out
 return xf32(out+8)
assert material()==-1
assert material(1)==material(0)==material(tag=4046)==material(owner=37)==material(kind=1)==material(obj=lo)==0
print('PASS Tango material flag on the player body only, other outfits and outlines unchanged')
