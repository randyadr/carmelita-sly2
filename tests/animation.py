"""Exercise release entry points. No renderer, window, or sound device required."""
from verify_game import *
import math,json
def wf(addr,val):write(addr,struct.pack('<f',val))
def xf32(addr):return struct.unpack('<f',read(addr,4))[0]
def float_bits(x):return struct.unpack('<I',struct.pack('<f',x))[0]
def vec(addr,first,n):wq(addr,first);wq(addr+8,first+n);wq(addr+16,first+n)
def pt(addr):return struct.unpack('<fff',read(addr,12))
def matrix(at,pos=(0.,0.,0.)):
 write(at,struct.pack('<16f',1,0,0,0,0,1,0,0,0,0,1,0,*pos,1))
def point(at,xyz):
 return tuple(xf32(at+4*k+48)+sum(xyz[i]*xf32(at+16*i+4*k) for i in range(3)) for k in range(3))
world,lo,actor,root,data,pad,entry,xf,bindings,bindgroup,bind,skins,skin=range(0x200000,0x2d0000,0x10000)
def bone(k):return 0x300000+k*512
def bindset(ids):
 vec(bindings,bindgroup,24);vec(bindgroup,bind,72*len(ids));vec(entry+0x78,skins,24);vec(skins,skin,64*len(ids))
 for j,i in enumerate(ids):
  wq(bind+72*j,bone(i));matrix(skin+64*j)
def mat(j):return skin+64*j
pup=addr('native_pup')
state.update(current=lo,sly=1,t=0.,sound=1,heldpose=[],placed=0,aim=0)
write(pup,bytes(128));wq(pup+16,root);wq(pup+0x60,lo);wd(pup+0x6c,16)
wq(addr('world_ptr'),world);wd(world,16);wq(actor+8,lo);wq(data,pad)
wd(addr('mm_outfit'),0);wb(addr('intro_saved_default'),1);wb(addr('tri_pad_enabled'),2)
wq(addr('intro_title_object'),0);wb(addr('hud_guest'),0);wb(addr('in_safehouse'),0)
wd(addr('tri_paused'),0);wb(addr('scene_rebuild'),0)
vec(root+0x110,xf,105*8)
for i in range(105):wq(xf+8*i,bone(i));matrix(bone(i)+64)
def asfloat(n):return struct.unpack('<f',struct.pack('<I',n&0xffffffff))[0]
track,high,idle=0x2e0000,0x2e1000,0x2e2000
wq(pup+8,world)
state.update(audio=[],plays=[],locked=0,edge=0,assigned=0,hook=0)
service_addresses=set(S.values())
def services(u,pc,sz,ctx):
 r=pc-B
 if r not in service_addresses:return
 a,c,n,z=[R(reg) for reg in REG]
 if r==S['native_actor']:ret(actor if a==lo else 0)
 elif r==S['tri_player_data']:ret(data)
 elif r==S['mm_aim']:ret(state['aim'])
 elif r==S['mm_shooting']:ret(state.get('shot',0))
 elif r==S['skate_hidden']:ret(0)
 elif r==S['os_near_obj']:
  assert a==0x2e8000 and c==root and n in (509812,509696)
  ret(0x2e4000 if n==509812 else 0x2e5000)
 elif r==S['os_aseg_data']:ret(a+0x110)
 elif r==S['skate_curve']:ret(state.get('curve',0))
 elif r==S['wire_native_size']:
  if a!=root:ret(0);return
  scale=state['size']
  putmat(c,(scale,0,0),(0,scale,0),(0,0,scale),(*state.get('shift',(0,0)),state['lift']));ret(1)
 elif r==S['glide_hybrid']:state['blend_dt']=asfloat(R(UC_X86_REG_XMM2));ret()
 elif r==S['sail_native']:ret(state['flying'])
 elif r==S['sail_object']:ret(a==0x2e9000)
 elif r==S['sail_draw']:ret(state['flying'] and a==0x2e9000)
 elif r==S['sail_delta']:
  if state['flying'] and a==0x2e9000:matrix(c,(2,3,5));ret(1)
  else:ret(0)
 elif r in [S[k] for k in ('mm_shooting','tri_mission','native_gadgets','native_shop','native_replay','native_debug_menu','native_cutscene','board_pose','carm_costume_scene','shot_scene','native_save_settings')]:ret()
 elif r==S['travel_find']:
  if a in (416,13187):
   state['source'].append('original');ret(idle);return
  assert a==13167
  ret(high)
 elif r==S['travel_sly3']:
  assert a in (416,13187);state['source'].append('sly3');ret(high)
 elif r==S['travel_play']:
  tm=asfloat(R(UC_X86_REG_XMM3))
  state['plays'].append((a,c&255,n&255,tm))
  wq(pup+0x48,track);wq(pup+0x50,a);wb(pup+0x59,0);wf(track+32,tm)
  W(UC_X86_REG_XMM1,float_bits(tm));W(UC_X86_REG_RIP,addr('travel_audio'))
 elif r==S['travel_voice']:state['audio'].append(a);ret()
 elif r==S['travel_hook']:ret(state['hook'])
 elif r==S['tri_ability_mask']:
  assert c==27 and a==actor
  ret(state['assigned'])
 elif r==S['mv_press_within']:ret(state['edge'])
 elif r==S['native_position']:
  assert c in (0x2f0000,0x2f1000)
  write(a,read(c,12));ret(a)
 elif r==S['native_place']:
  assert a==root and c==entry
  state['placed']+=1;ret()
 elif r==S['dress_bindings']:ret(bindings)
 elif r==S['dialog_playing']:ret(state['sound'] and a==42)
 elif r==S['dialog_elapsed']:W(UC_X86_REG_XMM0,float_bits(state['t']));ret()
 elif r in [S['mm_sin'],S['mm_cos']]:
  x=struct.unpack('<f',struct.pack('<I',R(UC_X86_REG_XMM0)&0xffffffff))[0]
  W(UC_X86_REG_XMM0,float_bits((math.sin if r==S['mm_sin'] else math.cos)(x)));ret()
U.hook_add(UC_HOOK_BLOCK,services)
wb(addr('motion_loaded'),1)
for outfit in range(3):
 wd(addr('mm_outfit'),outfit);wd(pup,outfit)
 for mask in [3,1,0,2,3]:
  wd(addr('motion_flags'),mask)
  for pc,oid,bit in [(0x451dfa,416,1),(0x451da6,13187,2)]:
   state['source']=[]
   assert call(branch(pc),oid)==(high if bit&mask else idle)
   assert state['source']==['sly3' if bit&mask else 'original']
wd(addr('mm_outfit'),0);wd(pup,0)
assert branch(0x451e4e)==S['travel_sly3']
print('PASS independent ground lookup dispatch, Prologue, Snow, Tango, both sources, idle unchanged')
assert call(0x421210)&255==0
for option in (1,0,1,0):
 call(0x421230,option);assert call(0x421210)&255==option
print('PASS startup skip defaults off and the original option still toggles both ways')
assert branch(0x44fbec)==branch(0x450642)==0x3e2460
def play(pc,clip,loop,restart):
 W(UC_X86_REG_XMM3,0)
 call(branch(pc),clip,loop,restart)
def advance(dt,speed):
 W(UC_X86_REG_XMM8,float_bits(dt));W(UC_X86_REG_XMM11,float_bits(speed));W(UC_X86_REG_RDI,track)
 call(branch(0x44e804))
 val=asfloat(R(UC_X86_REG_XMM11))
 wf(track+32,xf32(track+32)+val)
 return val
for st,pc in [(0,0x451e62),(1,0x451e0e),(10,0x451dba),(12,0x451c04)]:
 wd(actor+0x1410,st);wd(pad+0x28,32)
 state['plays'].clear();state['audio'].clear()
 for i in range(18):
  play(pc,idle,1,0);advance(1/60,.5)
 assert state['plays']==[(high,0,1,0)] and not state['audio'] and b(pup+0x59)
 assert abs(xf32(track+32)-.2)<1e-6
 wb(addr('travel_high'),1)
 play(0x45175f,high,0,1)
 assert abs(state['plays'][-1][-1]-.2)<1e-6 and state['audio']==[high] and not b(pup+0x59)
 assert abs(advance(1/60,1.5)-.025)<1e-6
 wd(pad+0x28,0);play(pc,idle,1,0);assert state['plays'][-1][0]==idle
for st in [2,3,5,7,22,24,0]:
 wd(actor+0x1410,st);wd(pad+0x28,32);state['aim']=st==0
 play(0x451e62,idle,1,0);assert state['plays'][-1][0]==idle
state['aim']=0
print('PASS clip 13167 lookup, silent start, 200 ms hold, single audible takeoff, cancel and both native crawl paths')
assert branch(0x2cfbb4)==0x3c8d80 and branch(0x2cfc4f)==0x5002f0
assert read(B+0x2cfbb9,8)==bytes.fromhex('84c00f857f060000')
assert branch(0x2d0461)==0x1fec60 and branch(0x2d050c)==0x2007a0
assert not any(k in S for k in ['travel_press','travel_locked','travel_gate','travel_route','wants_glide'])
print('PASS original traversal, paraglider input and ownership checks restored')
for i,oid in [(85,4293),(88,7558),(23,4258)]:wd(bone(i)+0xe4,oid)
def mouth(t,who=53,plays=1):
 state.update(t=t,sound=plays)
 call(0x64d3c0,42,who)
 bindset([46,85,88,66,85])
 before=read(skin,64*5)
 call(branch(0x44b051),root,entry)
 assert read(skin,64)==before[:64] and read(mat(3),64)==before[192:256]
 assert read(mat(1),64)==read(mat(2),64)==read(mat(4),64)
 assert math.dist(point(mat(1),(13.11,2.79,74.49)),(13.11,2.79,74.49))<.001
 return 70-point(mat(1),(24.,3.,70.))[2]
assert mouth(0)==0 and mouth(.5,54)==0 and mouth(.5,55)==0 and mouth(.5,53,0)==0
motion=[mouth(i/60) for i in range(121)]
assert min(motion)==0 and 2.5<max(motion)<4 and max(abs(a-b) for a,b in zip(motion,motion[1:]))<1.55
assert state['placed']==125
print('PASS native speaker lookup, only active Sly lines, 121 jaw poses, rigid hinge, outline and inner mouth alignment. Peak lower-lip travel',round(max(motion),3))
rig=json.loads(Path('tests/arm.json').read_text())
ids=[15,18,21,23,25,27,29,37]
def putmat(a,x,y,z,t):write(a,struct.pack('<16f',*x,0,*y,0,*z,0,*t,1))
def add(a,c,f=1):return tuple(x+f*y for x,y in zip(a,c))
def dot(a,c):return sum(x*y for x,y in zip(a,c))
def sub(a,c):return add(a,c,-1)
def unit(a):return tuple(x/math.sqrt(dot(a,a)) for x in a)
def vec3(a,p):write(a,struct.pack('<3f',*p))
carrier=bone(104)
wq(actor+0x1778,carrier);wd(carrier+0xe4,12)
wq(actor+0x1440,0x2f0000);wq(actor+0x1448,0x2f1000)
for k in ids:
 tag,pose=rig[str(k)]
 wd(bone(k)+0xe4,tag);write(bone(k)+64,struct.pack('<16f',*pose))
def at(i):return pt(bone(i)+112)
def output(i,p):return point(mat(ids.index(i)),p)
def local(i,p):return point(bone(i)+64,p)
worst=0
roll=[];flex=[]
def grip(mode,angle,expected,radius=25,height=81,side=7):
 global worst
 wd(actor+0x1410,mode);bindset(ids)
 t=(math.sin(angle),0,math.cos(angle));y=(0,1,0);z=(-t[2],0,t[0])
 origin=add(add(at(18),t,height),z,radius)
 mount=add(origin,y,side)
 putmat(carrier+64,t,y,z,origin)
 vec3(0x2f0000,mount);vec3(0x2f1000,add(mount,t,86))
 original=read(skin,len(ids)*64)
 call(branch(0x5a657e),root,entry)
 if not expected:
  assert read(skin,len(ids)*64)==original
  return
 assert read(mat(0),64)==original[:64] and read(mat(7),64)==original[-64:]
 for j,k in [(18,21),(21,23),(23,25),(23,27),(23,29)]:
  assert math.dist(output(j,at(k)),output(k,at(k)))<.035,(j,k,output(j,at(k)),output(k,at(k)))
 palm=output(23,local(23,(0,16.3,-3.9)))
 diff=sub(palm,mount)
 error=math.dist(palm,add(mount,t,dot(diff,t)))
 worst=max(worst,error)
 assert error<.02 and abs(dot(diff,t))<24,(mode,angle,error)
 axis=unit(sub(output(23,local(23,(1,0,0))),output(23,at(23))))
 assert dot(axis,t)<-.9658 and dot(axis,t)>-.9661
 # Check the roll where the lower sleeve meets the hand. In bind space
 # forearm +Z and hand +X coincide. Flexing may change the angle to
 # the shaft but must not flip or twist those two axes apart.
 fore=unit(sub(output(23,at(23)),output(21,at(21))))
 seam=unit(sub(output(21,local(21,(0,0,1))),output(21,at(21))))
 hand=unit(sub(output(23,local(23,(0,1,0))),output(23,at(23))))
 def planar(a):return unit(add(a,fore,-dot(a,fore)))
 twist=dot(planar(axis),planar(seam))
 roll.append(twist);flex.append(dot(fore,hand))
 assert twist>.999 and dot(fore,hand)>.1,(mode,angle,twist,dot(fore,hand))
 for j in (25,27,29):assert read(mat(3),48)!=read(mat(ids.index(j)),48)
for k in (3,22):
 for j in range(-24,25):grip(k,j/28,True)
for radius in [-30,-15,0,12,22,35]:
 for side in (-9,0,9):
  for height in (60,74,84):grip(3,.2,True,radius,height,side)
for k in (0,1,2,7,24):grip(k,.3,False)
wd(actor+0xf4,4);wq(actor+0x13c8,lo);state['hook']=1;grip(2,.1,True)
wd(actor+0xf4,19);grip(2,.1,False)
state['sly']=0;grip(3,0,False)
print('PASS',len(roll),'grip samples on donor arm, connected wrist and digits, rotating shaft. Maximum shaft offset',worst)
print('PASS wrist roll and forward bend, minimum cosines',min(roll),min(flex))
state.update(sly=1,hook=0,aim=0)
wq(actor+0x13c8,0);wd(root+64,12712);wq(root+8,0x2e7000);wd(0x2e7000,0x3f)
for k,tag in [(23,4258),(37,4259),(3,11),(93,17),(95,16)]:wd(bone(k)+0xe4,tag)
wq(pup+8,0x2e8000);wd(0x2e6000,0x6d)
hold,leap=0x2e4000,0x2e5000
for clip,oid,duration in [(hold,509812,.5),(leap,509696,1.5)]:
 wq(clip+8,0x2e6000);wq(clip+16,root);wd(clip+64,oid);wf(clip+0x110,duration)
 vec(clip+0x118,0x320000,39*32)
for outfit in range(3):
 wd(addr('mm_outfit'),outfit);wd(pup,outfit)
 wd(pad+0x28,32);wd(actor+0x1410,0);wd(pup+0x5c,0);wb(pup+0x180,0)
 state['audio'].clear();state['plays'].clear()
 for n in range(16):play(0x451e62,idle,1,0);advance(1/60,1)
 assert state['plays']==[(hold,0,1,0)] and not state['audio'],state['plays']
 wd(actor+0x1410,2);wb(addr('travel_high'),1);play(0x45175f,high,0,1)
 assert q(pup+0x50)==leap and abs(xf32(track+32)-.1)<1e-6 and state['audio']==[leap]
 wd(pup+0x5c,4);assert abs(advance(1/60,0)-.86/60)<1e-6
 play(0x453fff,idle,0,1);assert q(pup+0x50)==leap
 for n in range(100):advance(1/60,0)
 assert abs(xf32(track+32)-74/60)<1e-6
 play(0x452969,idle,1,1);assert q(pup+0x50)==leap and xf32(track+32)==1.25
 wd(pup+0x5c,6);assert abs(advance(.016,1)-.016)<1e-6
 wb(pup+0x180,1);play(0x45175f,high,0,1);assert q(pup+0x50)==high
 wb(pup+0x180,0);wb(addr('travel_high'),0);play(0x45175f,high,0,1);assert q(pup+0x50)==high
 play(0x453fff,idle,0,1);assert q(pup+0x50)==idle
print('PASS held Sly 3 pose, high jump, airborne clamp, touchdown, normal and double jump paths, all three outfits')
obj,out=0x2e9000,0x2ea000
matrix(bone(23)+64,(122,-98,213));matrix(bone(37)+64,(122,-22,213))
def update(t,sub):
 wf(addr('clock_state'),t);wd(actor+0xf4,sub);state['flying']=int(sub in (19,20))
 W(UC_X86_REG_XMM2,float_bits(1/60));call(branch(0x450cbf),root,actor,0,state['flying'])
 assert abs(state['blend_dt']-1/60)<1e-7 and d(actor+0xf4)==sub
def canopy(visible):
 for site in (0x42879a,0x429419,0x5a4915):
  assert call(branch(site),obj)&255==visible
  assert not call(branch(site),obj+8)&255
 assert call(branch(0x1579573))&255==visible
 assert call(branch(0x5a6e76),obj,out)&255==visible
 if visible:
  assert math.dist(point(out,(120,-63,208)),(122,-60,213))<.0001
  return [xf32(out+20*k) for k in range(3)]
for fps in [30,60,120]:
 t=10+fps
 opening=[];closing=[]
 for i in range(fps//3):
  update(t+i/fps,19 if i<fps*.1 else 20);opening.append(canopy(1))
 for i in range(math.ceil(.115*fps)):
  update(t+.35+i/fps,4);closing.append(canopy(1))
 assert opening[0][0]<.08 and opening[-1]==closing[0]==[1,1,1] and closing[-1][0]<.16
 for xs in (opening,closing[::-1]):
  for col in zip(*xs):assert all(a<=b+1e-6 for a,b in zip(col,col[1:]))
 update(t+.49,4);canopy(0)
update(160,19);canopy(1);update(160.07,19);a=canopy(1)
update(160.08,4);assert math.dist(a,canopy(1))<.0001
update(160.12,4);a=canopy(1);update(160.12,19);assert math.dist(a,canopy(1))<.0005
update(160.15,4);canopy(1);wd(world,17);canopy(0)
print('PASS canopy expansion, full native hold, fold, early release, redeploy, stale-world and unrelated prop filtering at 30/60/120 Hz')

# Strap placement, measured in the player's horizontal plane. Use the
# same transition entry point as the canopy, then apply skinned matrices.
wd(world,16);wd(pup,0);wd(addr('mm_outfit'),0)
ids=[15,18,21,23,25,27,29,32,35,37,38,39,40,89,90,91,92,93,94,95,96,97]
def draw():
 bindset(ids)
 call(branch(0x5a657e),root,entry)
def seam(i,j):
 assert math.dist(output(i,at(j)),output(j,at(j)))<.002,(i,j,output(i,at(j)),output(j,at(j)))
def check_straps(angle,opened):
 side=(math.cos(angle),math.sin(angle),0)
 for sign,j in [(1,18),(-1,32)]:
  matrix(bone(j)+64,add((122,-60,178),side,sign*20))
  matrix(bone(j+3)+64,add((122,-60,194),side,sign*56))
  matrix(bone(j+5)+64,add((122,-60,228),side,sign*38))
 draw()
 for sign,j in [(1,18),(-1,32)]:
  for i in (j,j+3):seam(i,i+(3 if i==j else 2))
  for i in ([23,25,27,29] if j==18 else [37,38,39,40]):
   move=sub(output(i,at(i)),at(i))
   assert math.dist(move,tuple(sign*v*opened*5.7 for v in side))<.003,(angle,i,move)
  assert math.dist(output(j,at(j)),at(j))<.001
 assert math.dist(output(15,at(15)),at(15))<.001
update(180,19);check_straps(0,0)
update(180+.09/1.65,19);check_straps(.3,.5)
update(180.22,20)
for i in range(16):check_straps(math.pi*i/8,1)
# Draw the canopy before release. Fold is only allowed for a visible canopy.
assert call(branch(0x5a6e76),obj,out)&255
update(180.23,4);check_straps(1,1)
update(180.36,4);check_straps(1,0)
print('PASS glider grip, 16 headings, 7.5% of span per hand, paired sleeves and fingers, no shoulder shift, full release')

wire,player_xf,draw_matrix=0x2f5200,0x2f6100,0x2f7000
wd(actor+0x1410,7);wd(actor+0x3d8,3);wq(actor+0xc48,wire);wq(lo+0x138,player_xf)
for i,tag in [(89,25),(91,24),(94,17),(97,16)]:wd(bone(i)+0xe4,tag)
def wire_sample(t,frame,ground,height,step,scale=1.0):
 state.update(size=scale,lift=(1-scale)*ground+step)
 wf(addr('clock_state'),t);wd(addr('native_frame'),frame)
 matrix(player_xf+64,(0,0,ground))
 for j,k,side in [(89,97,-12),(91,94,12)]:
  matrix(bone(j)+64,(0,side,ground+height))
  matrix(bone(j+1)+64,(26,side,ground+61))
  matrix(bone(k)+64,(-6,side,ground+12))
 draw()
 assert call(branch(0x5a6594),root,draw_matrix)&255
 assert not call(branch(0x5a6594),lo,draw_matrix+64)&255
 measured=xf32(draw_matrix+56)-state['lift']
 for j,k in [(89,97),(91,94)]:
  seam(j,j+1);seam(j+1,k)
  assert math.dist(output(j,at(j)),at(j))<.002
  assert abs(point(draw_matrix,output(k,at(k)))[2]-(ground+12*scale+step))<.002
 return measured
for fps in (30,60,120):
 started=220+fps;before=[];after=[];size={30:.85,60:1.,120:1.15}[fps]
 for i in range(fps+1):
  t=i/fps
  # Alternating foot placement with brief support changes on an incline.
  raw=6*math.sin(t*2*math.pi*4)+(-2 if int(t*16)%2==0 else 2)
  leg=124+raw*.65/size
  step=raw*.35
  offset=wire_sample(started+t,i,150+t*180,leg,step,size)
  if i in [0,10,12,fps]:
   assert abs(wire_sample(started+t,i,150+t*180,leg,step,size)-offset)<.001
  if i>fps*.2:before.append(raw);after.append(raw+offset)
 ratio=math.sqrt(sum(x*x for x in after)/sum(x*x for x in before))
 assert ratio<.52,ratio
 print('PASS synthetic incline',fps,'Hz. RMS hip motion ratio %.3f with unchanged sole placement and repeated draws'%ratio)
wq(actor+0xc48,wire+128)
assert abs(wire_sample(341.01,121,330,125,8))<.001
assert abs(wire_sample(341.02,122,330,119,-4))>3
for mode,substate in [(7,4),(2,0),(1,0),(3,0)]:
 wd(actor+0x1410,mode);wd(actor+0x3d8,substate)
 assert abs(wire_sample(341.03,123,330,125,0))<.001
wd(actor+0x1410,7);wd(actor+0x3d8,3)
assert abs(wire_sample(341.04,124,330,125,0))<.001
assert abs(wire_sample(341.05,125,330,119,0))>2
assert abs(wire_sample(341.06,126,980,125,0))<.001
state['aim']=1
assert abs(wire_sample(341.07,127,980,120,0))<.001
print('PASS rope switch, step-off, jump, spire, hook, teleport and aim isolation')
# Use the release's NearestCrvAll on a real two-point linear CRV layout.
curve=0x2fa000
state['curve']=curve
matrix(curve+0x88)
vec(curve+64,curve+512,24)
vec(curve+16,curve+768,8)
write(curve+768,struct.pack('<2f',0,1))
for slope in (-.43,0,.46):
 write(curve+512,struct.pack('<6f',-140,0,280-140*slope,140,0,280+140*slope))
 for size in (.85,1,1.15):
  for aim in (0,1):
   state.update(aim=aim,size=size,lift=280*(1-size))
   wf(pup+0x164,0)
   for i,(j,k,x,y,z) in enumerate([(91,94,4,16,312),(89,97,-6,-16,300)]):
    matrix(bone(j)+64,(0,y,406))
    matrix(bone(j+1)+64,(28,y,343))
    sign=1-2*i
    putmat(bone(k)+64,(sign,0,0),(0,1,0),(0,0,sign),(x,y,z))
   wf(addr('clock_state'),452)
   matrix(player_xf+64,(0,0,280))
   for repeat in range(2):
    draw()
    assert call(branch(0x5a6594),root,draw_matrix)&255
    pts=[]
    for j,k in [(89,97),(91,94)]:
     seam(j,j+1);seam(j+1,k)
     x,y,z=at(k)
     p=point(draw_matrix,output(k,(x+9,y,z-13.25)))
     assert abs(p[1])<.004 and abs(p[2]-280-p[0]*slope)<.004,(p,slope,aim,size)
     pts.append(p)
    assert math.dist(*pts)>35.9*size
    if repeat:assert pts==previous
    previous=pts
wf(pup+0x164,100)
wf(addr("clock_state"),453)
state["aim"]=0
draw()
# The low boot remains supported during travel. A high foot retains
# lateral and vertical clearance instead of being glued to the wire.
p=point(draw_matrix,output(94,at(94)))
assert all(map(math.isfinite,p))
for j,k in ((91,94),(89,97)):
 seam(j,j+1);seam(j+1,k)
print('PASS both sole centers on native flat, uphill and downhill curves at three scales, aiming on/off, connected knees, repeated draws and stride transition')

def body(i,p=None):
 return point(draw_matrix,output(i,p if p is not None else at(i)))
def rigid(a,b,c):
 seam(a,b);seam(b,c)
 for i,j in ((a,b),(b,c)):
  assert abs(math.dist(body(i),body(j))-math.dist(at(i),at(j))*state['size'])<.004,(i,j,body(i),body(j))
for slope in (-.65,.65):
 write(curve+512,struct.pack('<6f',-200,0,280-200*slope,200,0,280+200*slope))
 state.update(size=1,lift=0)
 for raised in (0,1):
  for i,(j,k,side) in enumerate(((91,94,1),(89,97,-1))):
   x=side*14
   matrix(bone(j)+64,(0,side*14,398))
   matrix(bone(j+1)+64,(30,side*14,342))
   putmat(bone(k)+64,(side,0,0),(0,1,0),(0,0,side),(x-9,side*6,280+x*slope+13.25+24*(raised==i)))
  draw();assert call(branch(0x5a6594),root,draw_matrix)&255
  for i,(j,k) in enumerate(((91,94),(89,97))):
   rigid(j,j+1,k)
   p=body(k,add(at(k),(9,0,-13.25)))
   if i==raised: assert 14<p[2]-280-slope*p[0]<17 and abs(p[1])>5
   else: assert abs(p[1])<.006 and abs(p[2]-280-p[0]*slope)<.006,p
print('PASS moving support boot and free swing on both legs, both incline directions')
def facing(direction):
 axis=sub(body(32),body(18))
 value=dot((axis[1],-axis[0],0),direction)/math.hypot(*axis[:2])
 assert value>.9999,(value,axis,direction)
wf(pup+0x164,0)
# Spread the original feet far apart (a wide balance frame), but keep
# the length of the two links independent of reach and wire slope.
matrix(bone(18)+64,(0,-20,460));matrix(bone(32)+64,(0,20,460))
for i,(j,k,side) in enumerate(((91,94,1),(89,97,-1))):
 matrix(bone(j)+64,(0,side*16,413))
 end=(side*58,side*16,304)
 dx=side*58;dz=-109
 length=math.hypot(dx,dz);x=(length**2+68.7**2-61.7**2)/(2*length);y=math.sqrt(68.7**2-x*x)
 matrix(bone(j+1)+64,((dx*x-dz*y)/length,side*16,413+(dz*x+dx*y)/length))
 putmat(bone(k)+64,(side,0,0),(0,1,0),(0,0,side),end)
for slope in (-.78,.74):
 write(curve+512,struct.pack('<6f',-200,0,280-200*slope,200,0,280+200*slope))
 for size in (.85,1,1.15):
  state.update(size=size,lift=280*(1-size))
  for n in range(16):
   wf(addr('clock_state'),500+n/60)
   state.update(aim=n%2,shot=1-n%2)
   wb(addr('shot_aimed'),state['shot'])
   a=n*math.pi/8
   direction=math.cos(a),math.sin(a),0
   target=add((0,0,402),direction,900)
   write(addr('guide_position'),struct.pack('<3f',*(target if state['aim'] else (0,100,400))))
   write(addr('shot_point'),struct.pack('<3f',*target))
   draw();assert call(branch(0x5a6594),root,draw_matrix)&255
   facing(direction)
   if state['shot']:
    assert call(branch(0x42d72d),root,draw_matrix+64)&255
    assert math.dist(point(draw_matrix+64,at(37)),body(37))<.005
    wd(addr('native_frame'),2000+n)
    assert call(branch(0x42d72d),root,draw_matrix+64)&255
    assert abs(xf32(draw_matrix+64)-size)<.001
   boots=[]
   for j,k in ((91,94),(89,97)):
    rigid(j,j+1,k)
    p=body(k,add(at(k),(9,0,-13.25)))
    assert abs(p[1])<.005 and abs(p[2]-280-slope*p[0])<.005,(p,n,slope)
    boots.append(p)
   assert abs(math.dist(*boots)-39*size)<.006
   assert abs(boots[0][0]+boots[1][0])<.05,boots
print('PASS 96 steep-wire poses, 16 aim or shot directions, 3 scales, planted soles, 39-unit stance, original thigh and shin lengths')
# Same full-size hips and constant link lengths. Move the player anchor
# down and back up the curve, tracking both sole points in world space.
state.update(aim=0,shot=0,size=1,lift=0)
wb(addr('shot_aimed'),0)
for heels in (1,0):
 wd(addr('motion_flags'),7 if heels else 23)
 print('High Heels Ropewalk',heels)
 for slope in (-.63,.58,0):
  write(curve+512,struct.pack('<6f',-250,0,280-250*slope,250,0,280+250*slope))
  old=None
  profile=[]
  for frame in range(62):
   d=min(frame,48-frame)*6 if frame<=48 else 0
   x=d/math.hypot(1,slope)
   matrix(player_xf+64,(x,0,280+x*slope))
   wf(pup+0x164,180 if frame<25 else -180 if frame<=48 else 0)
   # Reproduce native draw-space support changing from boot to boot.
   # This previously tugged the hips across the rope and changed
   # nearest-point selection once the horizontal offset exceeded 48.
   state['shift']=(0,0) if frame==0 else ((-1)**(frame//4)*52,(-1)**(frame//3)*17)
   wf(addr('clock_state'),530+slope*10+frame/30)
   for i,(j,k,side) in enumerate(((91,94,1),(89,97,-1))):
    matrix(bone(j)+64,(x,side*16,413+x*slope))
    matrix(bone(j+1)+64,(x+30,side*16,351+x*slope))
    putmat(bone(k)+64,(side,0,0),(0,1,0),(0,0,side),(x-9+side*5,side*16,300+x*slope))
   def measure():
    draw();assert call(branch(0x5a6594),root,draw_matrix)&255
    pts=[]
    for j,k in ((91,94),(89,97)):
     rigid(j,j+1,k)
     pts.append(body(k,add(at(k),(9,0,-13.25))))
    return pts
   pts=measure()
   if frame in (3,12,17,29,50):assert pts==measure()
   hip=[(a+b)/2 for a,b in zip(body(89),body(91))]
   assert abs(hip[1])<(.005 if heels else 2.805) and abs(hip[0]-x)<=(15.01 if heels else 20.01),(hip,x)
   if 4<=frame<=48:
    expected=x-max(-15,min(15,28*slope/math.hypot(1,slope)))
    if not heels:expected-=5*max(0,min(1,2*slope/math.hypot(1,slope)))
    assert abs(hip[0]-expected)<.005,(frame,hip,expected)
   if 4<=frame<=48:profile.append(hip[2]-280-slope*x)
   heights=[p[2]-280-p[0]*slope for p in pts]
   assert abs(min(heights))<.005 and max(heights)<(11.01 if heels else 15.01),heights
   if frame==0:initial_support=heights.index(min(heights)) if abs(heights[0]-heights[1])>.01 else 0
   if frame in (1,2,3,4):
    assert max(math.dist(sub(a,b),(6/math.hypot(1,slope),0,6*slope/math.hypot(1,slope))) for a,b in zip(pts,old))<20,(frame,pts,old)
   if 5<=frame<=48:
    period=12 if heels else 14
    support=initial_support if frame<=period or frame>48-period else 1-initial_support
    assert math.dist(pts[support],old[support])<.01,(frame,pts,old)
    if min(frame,48-frame)%period==period//2:
     assert abs(max(heights)-(11 if heels else 15))<.01
     assert abs(max(abs(p[1]) for p in pts)-(16 if heels else 11.5))<.01
   if frame==61:assert abs(math.dist(*pts)-39)<.01 and max(heights)<.01
   old=pts
  print('Rope slope',slope,'travel height range',min(profile),max(profile))
  assert max(profile)-min(profile)<1
 state.pop('shift')
 print('PASS',72 if heels else 84,'unit alternating steps, native support offsets, entry, planted slip below .01 per sample after entry, repeat draws, swing clearance, reversal and return to idle')
matrix(player_xf+64,(0,0,280))
state.update(aim=0,shot=0,size=1,lift=0)
wd(actor+0x1410,2);wd(actor+0xf4,17);wq(actor+0x1e8,0x2fc000);wq(0x2fc000,0)
for j,s in [(18,-1),(32,1)]:
 matrix(bone(j)+64,(0,s*20,410))
 matrix(bone(j+3)+64,(16,s*20,450))
 matrix(bone(j+5)+64,(50,s*20,458))
assert call('skate_holster')&255
for n in range(12):
 a=n*math.pi/6;f=math.cos(a),math.sin(a),0;left=-f[1],f[0],0
 edge=add((n,0,461),f,34)
 write(actor+0x1f0,struct.pack('<6f',*edge,-f[0],-f[1],0))
 draw();assert call(branch(0x5a6594),root,draw_matrix)&255
 facing(f)
 for j,s in [(18,-1),(32,1)]:
  rigid(j,j+3,j+5)
  p=add(add(add(edge,left,25*s),f,-11),(0,0,5))
  u=sub(body(j),body(j+3));v=sub(body(j+5),body(j+3))
  angle=math.degrees(math.acos(dot(u,v)/math.hypot(*u)/math.hypot(*v)))
  assert 115<angle<145,angle
  assert math.dist(p,body(j+5))<.005,(p,body(j+5))
  assert math.dist(body(j+5,add(at(j+5),(0,16,0))),add(p,f,16))<.005
# The source has curled legs. Both knees should retain a slight bend,
# stay clear of the wall and move independently of the wrist anchors.
for j,k,sign in ((91,94,1),(89,97,-1)):
 matrix(bone(j)+64,(0,16*sign,340))
 matrix(bone(j+1)+64,(35,16*sign,281))
 putmat(bone(k)+64,(sign,0,0),(0,1,0),(0,0,sign),(-10,16*sign,239))
swing=[]
for frame in range(21):
 wf(addr('clock_state'),600+frame*.125)
 draw();assert call(branch(0x5a6594),root,draw_matrix)&255
 heels=[]
 for j,k in ((91,94),(89,97)):
  rigid(j,j+1,k)
  u=sub(body(j),body(j+1));v=sub(body(k),body(j+1))
  bend=math.degrees(math.acos(dot(u,v)/math.hypot(*u)/math.hypot(*v)))
  assert 161<bend<169,bend
  d=sub(body(k),body(j));assert d[2]<-125 and -24<dot(d,f)<0,d
  toe=sub(body(k,add(at(k),(9,0,0))),body(k))
  assert dot(toe,f)>7 and -6<toe[2]<-3
  heels.append(dot(d,f))
 swing.append(heels)
 for j,sign in ((23,-1),(37,1)):
  assert math.dist(body(j),add(add(add(edge,left,25*sign),f,-11),(0,0,5)))<.005
 if frame==10:
  before=[body(j) for j in (94,97)]
  draw();assert call(branch(0x5a6594),root,draw_matrix)&255
  assert before==[body(j) for j in (94,97)]
assert all(6<max(h)-min(h)<9 for h in zip(*swing))
print('PASS ledge, 21 simulation samples, 161-169 degree knees, relaxed boots, constant limb lengths, repeat draws and wrist anchors')
wd(actor+0xf4,4);wq(actor+0x1e8,0)
assert not call('skate_holster')&255
draw();assert call(branch(0x5a6594),root,draw_matrix)&255
assert math.dist(body(23),at(23))<.001
print('PASS 12 ledge normals, shifted edge, both wrists anchored, palms over edge, elbows connected, holster and release')

# Reproduce a rope upper-body shot where dtAttack is zero, the player
# is moving and both animated soles are high above a sloping cable.
wd(actor+0x1410,7);wd(actor+0x3d8,3)
wf(pup+0x164,144);wq(pup+0x188,0x2e0000)
wb(addr('shot_aimed'),1)
slope=.52
write(curve+512,struct.pack('<6f',-200,0,280-200*slope,200,0,280+200*slope))
gs,groups,props=0x2ec000,0x2ed000,0x2ee000
wq(entry+0x18,gs);vec(gs+80,groups,800);vec(entry+0x48,props,128)
wd(groups+32,37<<16);wd(groups+432,46<<16)
matrix(bone(18)+64,(0,-20,445));matrix(bone(32)+64,(0,20,445))
matrix(bone(35)+64,(-20,55,435));matrix(bone(37)+64,(-50,55,422))
matrix(bone(21)+64,(-34,-45,440));matrix(bone(23)+64,(-51,-55,418))
for n in range(24):
 a=math.pi*n/12;aim=(math.cos(a),math.sin(a),0)
 write(addr('shot_point'),struct.pack('<3f',*add((0,0,445),aim,900)))
 wf(addr('clock_state'),600+n/60);wd(addr('native_frame'),3000+n)
 for i,(j,k,side) in enumerate(((91,94,1),(89,97,-1))):
  x=side*18
  matrix(bone(j)+64,(0,side*14,416))
  matrix(bone(j+1)+64,(36,side*14,368))
  putmat(bone(k)+64,(side,0,0),(0,1,0),(0,0,side),(x-9,side*12,280+x*slope+13.25+32+23*(n%2==i)))
 matrix(props,at(37));matrix(props+64,(10,22,44))
 draw();assert call(branch(0x5a6594),root,draw_matrix)&255
 facing(aim)
 rigid(32,35,37);rigid(18,21,23)
 assert math.dist(point(draw_matrix,point(props,(0,0,0))),body(37))<.005
 assert point(props+64,(0,0,0))==(10,22,44)
 forward=sub(point(draw_matrix,point(props,(.139,1,0))),body(37))
 assert dot(forward,aim)/math.hypot(*forward)>.997
 contact=[]
 for j,k in ((91,94),(89,97)):
  rigid(j,j+1,k)
  p=body(k,add(at(k),(9,0,-13.25)))
  contact.append(p[2]-280-slope*p[0])
 assert abs(min(contact))<.01 and 13<max(contact)<17,contact
assert call(branch(0x42d72d),root,draw_matrix+64)&255
assert math.dist(point(draw_matrix+64,at(37)),body(37))<.005
print('PASS 24 upper-only rope-shot orientations. Moving boot support despite 32-unit excess lift, rigid prop, wrist, effect, free arm and unmodified head group')
# Turn across the line in five-degree steps. A sign-only choice of
# tangent turned both feet through 180 degrees at the midpoint.
wq(pup+0x188,0);state.update(aim=0,shot=0,size=1,lift=0)
wb(addr('shot_aimed'),0)
wf(pup+0x164,0)
matrix(player_xf+64,(0,0,280))
previous=None
min_cos=1
for n in range(37):
 angle=math.radians(5*n)
 front=(math.cos(angle),math.sin(angle),0)
 left=(-front[1],front[0],0)
 wf(addr('clock_state'),800+n/60)
 for j,k,side in ((91,94,1),(89,97,-1)):
  matrix(bone(j)+64,add((0,0,410),left,side*16))
  matrix(bone(j+1)+64,add(add((0,0,350),left,side*16),front,32))
  putmat(bone(k)+64,tuple(side*v for v in front),left,(0,0,side),add((0,0,296),left,side*16))
 draw();assert call(branch(0x5a6594),root,draw_matrix)&255
 directions=[]
 for j,k in ((91,94),(89,97)):
  rigid(j,j+1,k)
  d=sub(body(k,add(at(k),front,10)),body(k))
  directions.append(d)
  assert dot(d,front)>4
 if previous:
  for d,e in zip(directions,previous):
   min_cos=min(min_cos,dot(d,e)/math.hypot(*d)/math.hypot(*e))
 previous=directions
assert min_cos>.90,min_cos
print('PASS 180-degree tightrope turn, 37 poses, maximum boot turn per five-degree sample',math.degrees(math.acos(min_cos)))
# Native four-segment rope. Arc distance and tangent projection differ
# when a boot is on the other side of the low point.
locations=[(-160,0,356),(-68,0,303),(0,0,280),(68,0,303),(160,0,356)]
lengths=[0.]
for a0,b0 in zip(locations,locations[1:]):lengths.append(lengths[-1]+math.dist(a0,b0))
for offset,fmt,array in [(16,'5f',range(5)),(40,'5f',lengths),(64,'15f',[x for v in locations for x in v])]:
 data=struct.pack('<'+fmt,*array)
 address=curve+1024+offset*8
 vec(curve+offset,address,len(data));write(address,data)
def onwire(distance):
 i=next(i for i in range(4) if lengths[i+1]>=distance)
 return add(locations[i],sub(locations[i+1],locations[i]),(distance-lengths[i])/(lengths[i+1]-lengths[i]))
def along(x):
 return min(math.dist(x,onwire(max(lengths[i],min(lengths[i+1],lengths[i]+dot(sub(x,locations[i]),sub(locations[i+1],locations[i]))/(lengths[i+1]-lengths[i]))))) for i in range(4))
def walkframe(distance,sample):
 anchor=onwire(distance)
 matrix(player_xf+64,anchor)
 wf(pup+0x164,180);wf(addr('clock_state'),900+sample/60)
 for i,(j,k,side) in enumerate(((91,94,1),(89,97,-1))):
  matrix(bone(j)+64,add(anchor,(0,side*16,133)))
  matrix(bone(j+1)+64,add(anchor,(30,side*16,71)))
  putmat(bone(k)+64,(side,0,0),(0,1,0),(0,0,side),add(anchor,(-9+side*5,side*16,20)))
 return measure()
def pitch(k):
 return sub(body(k,add(at(k),(10,0,0))),body(k))
wd(addr('motion_flags'),23)
start=lengths[2]-92
last=None;errors=[];planted=0
for sample in range(64):
 distance=start+3*sample
 pts=walkframe(distance,sample)
 errors.append(min(map(along,pts)))
 if sample in (10,31,48):
  assert pts==walkframe(distance,sample)
 if sample>=10:
  slip=min(math.dist(u,v) for u,v in zip(pts,last))
  assert slip<.02,(sample,pts,last,slip)
  if sample in (28,56):assert max(map(along,pts))<.01
  if max(map(along,pts))<.01:planted+=1
 last=pts
# Quicker toe-off leaves the two exact handoffs at samples 28 and 56.
assert max(errors)<.01 and planted>=2,(max(errors),planted)
print('PASS curved five-point rope, max contact error',max(errors),'double support samples',planted)
for mask in [7,3,23,7,23]:
 wd(addr('motion_flags'),mask)
 pts=walkframe(distance,64)
 assert min(map(along,pts))<.01
 assert pts==walkframe(distance,64)
print('PASS five mid-rope style switches without stale stride state')
# Move the source ankles independently of the distance-driven fallback.
hybrid=addr('mm_hybrid_pose')
wq(hybrid,root);wq(hybrid+8,lo)
def sourceframe(n,mask,ready,first):
 wd(addr('motion_flags'),mask);wb(hybrid+20,ready)
 distance=lengths[2]-40+3*n
 raised=int(n>=14)
 for i,(j,k) in enumerate(((91,94),(89,97))):
  rec=hybrid+(0x330 if i==0 else 0x470)
  base=0x360000+i*0x1000
  wq(rec,base);wq(rec+8,base+256);wq(rec+16,base+512)
  write(rec+24,bytes(12));write(rec+0x70,struct.pack('<3I',j,j+1,k))
  sole=onwire(lengths[2]+(15 if i==0 else -15))
  matrix(base+64,add(onwire(distance),(0,0,128)))
  matrix(base+320,add(onwire(distance),(25,0,65)))
  matrix(base+576,add(sole,(0,0,28 if i==raised else 8)))
 result=walkframe(distance,n+first)
 if n in (11,17,22):assert result==walkframe(distance,n+first)
 return result
# The support leg must follow real travel even with a frozen or
# misleading source pose. Both boots must get a turn off the wire.
peaks=[0.,0.]
for n in range(58):
 pts=sourceframe(n,23,1,300)
 if n>=8:
  h=list(map(along,pts))
  assert min(h)<.01,(n,h)
  peaks=[max(a,b) for a,b in zip(peaks,h)]
assert min(peaks)>16,peaks
print('PASS both boots clear the curved rope with mismatched source poses',peaks)
for mask in (7,23):
 original=[sourceframe(n,mask,0,500+mask*100) for n in range(24)]
 if mask==7:
  assert original==[sourceframe(n,mask,1,1500) for n in range(24)]
 else:
  wq(hybrid+8,0)
  assert original==[sourceframe(n,mask,1,1700) for n in range(24)]
print('PASS High Heels ignores donor ankles, Experimental 2 rejects a stale source rig')
