"""Probe the actual retarget function with a range of donor torso angles."""
import math
from verify_game import *
world,lo,actor,rig,ctx,scene,xf,bone,rot,pt=range(0x200000,0x2a0000,0x10000)
pup=addr('mm_pup')
wq(pup+16,rig);wq(pup+0x60,lo);wd(pup+0x6c,15)
wq(addr('mm_world'),world);wd(world,15);wq(actor+8,lo);wd(actor+0x1410,7)
wd(addr('mm_outfit'),0);wb(addr('mm_safehouse'),0)
wq(ctx,scene);wq(scene,rig)
pose=addr('mm_hybrid_pose')
wq(pose,rig);wq(pose+8,lo);wb(pose+20,1)
wq(lo+0x110,xf);wq(lo+0x118,xf+8*90)
wd(bone+0xe0,6)
write(rot,struct.pack('<9f',1,0,0,0,1,0,0,0,1))
captures=[]
def env(u,pc,size,context):
 r=pc-B
 if r==S['mm_is_hybrid']:ret(1)
 elif r==S['mm_actor']:ret(actor)
 elif r==S['mm_aim']:ret(aim)
 elif r==S['mm_shooting']:ret(0)
 elif r==S['mm_set_bone']:
  a,j,m,p=[R(reg) for reg in REG]
  assert (a,j,p)==(ctx,n,pt)
  captures.append(list(struct.iter_unpack('<fff',read(m,36))))
  ret()
U.hook_add(UC_HOOK_CODE,env)
def dot(a,b):return sum(x*y for x,y in zip(a,b))
def at(kind):
 wd(actor+0x3d8,kind)
 call(branch(0x3f7bab),ctx,n,rot,pt)
 out=captures[-1]
 for i in range(3):
  for j in range(3):assert abs(dot(out[i],out[j])-(i==j))<.0001
 return out
count=0
for n,j,tag in ((5,54,3852),(15,63,4251),(44,75,320)):
 wq(xf+8*j,bone);wd(bone+0xe4,tag)
 offset=list(struct.iter_unpack('<fff',read(addr('offset'+str(n)),36)))
 sign=-1 if n==5 else 1
 for angle in (-58,-35,-15,12,22,65):
  aim=0
  sn,cs=math.sin(math.radians(angle)),math.cos(math.radians(angle))
  desired=((sn*sign,0,cs*sign),(-cs*sign,0,sn*sign),(0,-1,0))
  for col in range(3):
   vec=[sum(desired[k][i]*offset[k][col] for k in range(3)) for i in range(3)]
   write(bone+64+col*16,struct.pack('<fff',*vec))
  wd(addr("motion_flags"),7);heels=at(3)
  wd(addr("motion_flags"),3);wire=at(3);spire=at(4)
  wd(addr("motion_flags"),23);assert at(3)==wire
  for classic in (11,15,19):
   wd(addr("motion_flags"),classic);assert at(3)==spire
  wd(addr("motion_flags"),3)
  assert abs(spire[0][2]-cs*sign)<.002
  assert cs<wire[0][2]*sign<heels[0][2]*sign<1
  aim=1
  assert at(3)==[(1.,0.,0.),(0.,1.,0.),(0.,0.,1.)]
  count+=1
print('PASS',count,'tilted pelvis, chest and head rotations. Reduced tightrope sway, orthonormal bases, spire unchanged, aim bypass')
# Drive the real native two-arm mapping with an exaggerated upward and
# backward sweep from the donor. Check limb lengths and isolation.
aim=0
parts,out=0x2c0000,0x2d0000
wq(rig+0x110,parts);wq(rig+0x118,parts+98*8)
def put(a,v):write(a,struct.pack('<3f',*v))
for index,sgn in ((18,-1),(32,1)):
 arm=pose+(0x1f0 if index==18 else 0xb0)
 sh=0x310000+index*0x1000
 wq(parts+8*index,sh);wq(arm,sh);wq(arm+8,sh+256);wq(arm+0x28,sh+512)
 wd(arm+0x70,index);wd(arm+0x74,index+3);wd(arm+0x78,index+5)
 put(sh+0x70,(0,sgn*20,100))
 put(sh+256+0x70,(-30,sgn*24,130))
 put(sh+512+0x70,(-60,sgn*28,160))
def arm_pose(kind,index,upper):
 wd(actor+0x3d8,kind);wq(pup+0x188,upper)
 write(stack+40,struct.pack('<f4xf4xI',36,30,index))
 put(pt,(0,0,0));put(pt+16,(1,20,1));put(pt+32,(0,0,-5))
 assert call('mm_rope_solve',out,pt,pt+16,pt+32)==out and b(out+24)
 elbow,end=struct.iter_unpack('<fff',read(out,24))
 assert abs(math.hypot(*elbow)-36)<.001 and abs(math.dist(elbow,end)-30)<.001
 return end
for index,sign in ((18,-1),(32,1)):
 hold=arm_pose(3,index,0)
 spire=arm_pose(4,index,0)
 clip=arm_pose(3,index,rot)
 assert hold[1]*sign>50 and hold[2]<20,(hold,spire)
 assert spire==clip and spire[2]>45
 for classic in (11,15,19):
  wd(addr("motion_flags"),classic);assert arm_pose(3,index,0)==spire
 wd(addr("motion_flags"),3)
print('PASS both balancing arms, restrained upward sweep, unchanged lengths, spire and upper clip retain authored motion')
