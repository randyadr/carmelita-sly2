"""Exercise the packaged Triangle toggle, native aim, camera ray, HUD and Square dispatch.
Usage: python3 aim.py Carmelita-Game.exe Source/police/build/symbols.txt [rebase] [balance]
Uses synthetic actor, world, input, trace, inventory and animation services with
Unicorn x64. No Windows process, renderer, controller driver or actual combat.
"""
import sys,struct,math,collections
from pathlib import Path
from unicorn import *
from unicorn.x86_const import *

import mmap
with Path(sys.argv[1]).open('rb') as fh:
 exe_data=mmap.mmap(fh.fileno(),0,access=mmap.ACCESS_READ)
syms={n:int(r,16) for r,t,n in (ln.split() for ln in Path(sys.argv[2]).read_text().splitlines() if len(ln.split())==3)}
def u16(x): return struct.unpack_from('<H',exe_data,x)[0]
def u32(x): return struct.unpack_from('<I',exe_data,x)[0]
pe=u32(0x3c)
oldbase=struct.unpack_from('<Q',exe_data,pe+48)[0]
base=0x7ff660000000 if 'rebase' in sys.argv else oldbase
m=Uc(UC_ARCH_X86,UC_MODE_64)
m.mem_map(base,(u32(pe+80)+4095)&~4095)
for i in range(u16(pe+6)):
 s=pe+24+u16(pe+20)+40*i
 r,l,b=struct.unpack_from('<III',exe_data,s+12)
 for offset in range(0,l,262144):m.mem_write(base+r+offset,exe_data[b+offset:b+min(l,offset+262144)])
m.mem_map(0x10000000,0x200000)
m.mem_map(0x30000000,0x4000000)
pool=0x30000000
def alloc(n):
 global pool
 p=pool
 pool+=(n+63)&~63
 assert pool<0x34000000,(hex(pool),n)
 return p
def write(p,fmt,*args):m.mem_write(p,struct.pack('<'+fmt,*args))
def read(p,fmt='Q'):return struct.unpack('<'+fmt,m.mem_read(p,struct.calcsize('<'+fmt)))[0]
def f32(x):return struct.unpack('<I',struct.pack('<f',x))[0]
def ffloat(x):return struct.unpack('<f',struct.pack('<I',x&0xffffffff))[0]
if base!=oldbase:
 rel,n=struct.unpack_from('<II',exe_data,pe+24+112+5*8)
 stop=base+rel+n
 pos=base+rel
 while pos<stop:
  page=read(pos,'I')
  size=read(pos+4,'I')
  assert size>=8 and size%2==0
  for k in range(pos+8,pos+size,2):
   entry=read(k,'H')
   typ=entry>>12
   if not typ:continue
   assert typ==10
   ptr=base+page+(entry&4095)
   write(ptr,'Q',read(ptr)+base-oldbase)
  pos+=size
 print('relocated to',hex(base))
world,player,root,actor,hp=alloc(0x4000),alloc(4096),alloc(4096),alloc(0x3000),alloc(16)
police,pup,clock=[base+syms[k] for k in ['police','native_pup','clock_state']]
write(base+syms['world_ptr'],'Q',world)
write(world,'I',123)
write(pup+0x10,'Q',root)
write(pup+0x60,'Q',player)
write(pup+0x6c,'I',123)
write(base+0x93ec01,'BB',1,1)
write(base+0x93ecb4,'I',2)
write(base+0x14b1e00,'Q',player)
write(player+0x92,'B',1)
cl=alloc(256)
write(cl,'I',0x35)
write(player+8,'Q',cl)
write(actor+0x3e0,'i',-1)
write(actor+0x9a0,'I',6)
write(actor+8,'Q',player)
write(actor+0x1420,'i',-1)
write(base+0x93c220,'I',2)
write(base+0x93ea18,'B',1)
write(base+0x14b11dc,'I',2)
write(base+0x93b2e0+0x2dc,'I',1)
write(base+0x93b2e0+0x2e8,'Q',base+0x93b940+24)
write(base+0x93b2e0+0x48,'fff',1.,0.,0.)
write(base+0x93b2e0+0x6c,'fff',1.,2.,3.)
write(base+0x14b11b4,'I',123)
write(base+0x93eca0,'I',7)
write(clock,'f',100.)
defs,po,pad,anim,objects,prop=[alloc(4096) for _ in range(6)]
write(defs,'Q',defs+256)
write(po,'Q',pad)
write(anim,'f',.15)
write(objects,'Q',prop)
write(base+0x14b11c0,'QQQ',objects,objects+8,objects+8)
reg=m.reg_read
wreg=m.reg_write
hist=collections.deque(maxlen=15)
ct=collections.Counter()
def handle(uc,pc,size,u):
 rva=pc-base
 hist.append(rva)
 if rva not in srv:return
 ct[rva]+=1
 sp=reg(UC_X86_REG_RSP)
 assert sp%16==8,('misalignment',hex(rva),hex(sp),hex(read(sp)))
 a,b,c,d=[reg(r) for r in (UC_X86_REG_RCX,UC_X86_REG_RDX,UC_X86_REG_R8,UC_X86_REG_R9)]
 ret=srv[rva]
 if callable(ret):ret=ret(a,b,c,d)
 wreg(UC_X86_REG_RAX,ret)
 wreg(UC_X86_REG_RSP,sp+8)
 wreg(UC_X86_REG_RIP,read(sp))
def position(a,*_):
 write(a,'fff',2.,2.,3.)
 return a
def facing(*_):
 wreg(UC_X86_REG_XMM0,0)
 return 0
srv={syms[n]:0 for n in ('native_debug_menu','native_gadgets','native_shop','native_cutscene','native_replay')}
srv.update({0x4ffd70:po,0x397ed0:defs,0x1fd410:4,0x1fec60:1,0x00fa90:actor,0x91ed70:actor,
 0x1ee9c0:0,0x397190:0,0xfe280:lambda a,b,*_:int(a==b),0x4950:position,0x7c2ff0:facing,
 0x274550:0,0x4f1770:0,0x40f550:0,0x3bc930:anim,0x393ae0:prop,0x08bcd0:anim,0x424cf0:0,0x6a1180:0})
m.hook_add(UC_HOOK_BLOCK,handle)
def fail(uc,access,addr,size,val,ctx):
 print('invalid',access,hex(addr),size,'rva',hex(reg(UC_X86_REG_RIP)-base))
 return False
m.hook_add(UC_HOOK_MEM_INVALID,fail)
def invoke(addr,rcx,rdx=0,state=0):
 sp=0x101fff68
 end=0x10000100
 write(sp,'Q',end)
 wreg(UC_X86_REG_RSP,sp);wreg(UC_X86_REG_RCX,rcx);wreg(UC_X86_REG_RDX,rdx)
 wreg(UC_X86_REG_R8,state)
 nv=[UC_X86_REG_RBX,UC_X86_REG_RSI,UC_X86_REG_RDI,UC_X86_REG_RBP,*range(UC_X86_REG_R12,UC_X86_REG_R15+1),*range(UC_X86_REG_XMM6,UC_X86_REG_XMM15+1)]
 if addr==syms["ob_triangle_active"]:nv=[UC_X86_REG_RBX,UC_X86_REG_RBP,*range(UC_X86_REG_R12,UC_X86_REG_R15+1)]
 for r in nv:wreg(r,0xf0000000+r)
 try:
  m.emu_start(base+addr,end,count=80000)
  assert reg(UC_X86_REG_RIP)==end,hex(reg(UC_X86_REG_RIP))
  assert reg(UC_X86_REG_RSP)==sp+8
  for r in nv:assert reg(r)==0xf0000000+r,r
 except:
  print('blocks',list(map(hex,hist)))
  raise
 return reg(UC_X86_REG_RAX)&0xff
def site(r,k):
 assert read(base+r,'B')==232 and r+5+read(base+r+1,'i')==syms[k]
site(0x60c253,'ob_triangle_input')
for r in (0x410de6,0x48fd3a,0x453e89):
 site(r,'ob_triangle_button')
 assert read(base+r+5,'H')==0xc085
site(0x3c9f48,'ob_triangle_action')
site(0x1846b0,'ob_aim_hud')
# Expected artwork was captured by executing the supplied Sly 3 native
# CScreenPlayer and CHud::SpritePolys against embedded SCREENOBJ 8364.
import json
hud_oracle=json.loads((Path(__file__).parent/'data/aim_hud_native_oracle.json').read_text())
draw_batches=[]
def capture_draw(hud,vertices,count,color):
 assert hud==base+syms['hud'] and count in (12,48,96,180)
 rgba=struct.unpack('<4f',m.mem_read(color,16))
 assert rgba in ((255.,153.,0.,51.),(255.,255.,255.,57.),(255.,153.,0.,83.),(255.,153.,0.,89.))
 depth=read(reg(UC_X86_REG_RSP)+40,'f')
 assert .99949<depth<1.
 draw_batches.append({'points':list(struct.iter_unpack('<ff',m.mem_read(vertices,8*count))),
                      'color':rgba,'depth':depth})
 return 0
srv[syms['orig_fill']]=capture_draw
srv[syms['native_cross']]=0
def check_art(actual,expected,shift=(0.,0.),zbase=.9994999766):
 assert len(actual)==len(expected),(len(actual),len(expected))
 for ordinal,(batch,original) in enumerate(zip(actual,expected)):
  assert list(batch['color'])==list(original['color'])
  assert len(batch['points'])==len(original['points'])
  for i,((x,y),(a,b)) in enumerate(zip(batch['points'],original['points'])):
   assert abs(x-a-shift[0])<1.e-4 and abs(y-b-shift[1])<1.e-4, (ordinal,i,(x,y),(a,b),shift)
  assert abs(batch['depth']-(zbase+ordinal*1024/16777215))<1.e-7

def hud_result(center=None,display=(1.,1.,0.,0.),cross=(0.,0.)):
 # Capture actual triangles at the Windows x64 CHud::FillScreenTris ABI.
 # These are the original four strips plus four animated child strips,
 # including the authored asymmetric vertex and native GS rounding.
 write(base+syms['display']+0x48,'4f',*display)
 write(base+syms['cross_ndc'],'2f',*cross)
 old=ct[syms['native_cross']]
 before=len(draw_batches)
 invoke(syms['ob_aim_hud'],0)
 assert ct[syms['native_cross']]==old+(center is None)
 if center is None:
  assert len(draw_batches)==before
  return
 check_art(draw_batches[before:],hud_oracle['frames'][0]['batches'],
           (center[0]/2-320,center[1]/2-224))

frame=0
def step(buttons,aim=0,toggle=0,consume=0,state=0,jump=1):
 global frame
 frame+=jump
 write(actor+0x1410,'I',state)
 write(base+syms['native_frame'],'I',frame)
 write(base+0x93c390,'I',buttons)
 write(pad+0x28,'I',buttons)
 write(pad+0x7c,'f',100.)
 write(pad+0x88,'f',100.)
 result=invoke(syms['ob_triangle_input'],player,bool(buttons&16),state)
 assert result==aim,('aim',frame,buttons,result,aim)
 assert invoke(syms['ob_triangle_active'],0)==toggle,('hud',frame)
 assert (read(pad+0x7c,'f')!=100.)==consume,('triangle',frame)
 assert read(pad+0x88,'f')==100.
 assert read(pad+0x28,'I')==read(base+0x93c390,'I')==buttons
 if aim:
  assert read(base+0x14b1178)==0
  x,y,z=struct.unpack('<fff',m.mem_read(base+0x14b1188,12))
  assert x>1 and (y,z)==(2.,3.),(x,y,z)
def square(accepted):
 old=ct[0x424cf0]
 invoke(0x3ca000,player)
 invoke(0x48fcd0,player)
 assert ct[0x424cf0]==old+accepted,('dispatch',frame,dict(ct))
 if accepted:
  assert read(base+0x14b116c,'B') and read(base+0x14b11b0,'B')
  assert m.mem_read(base+0x14b1160,12)==m.mem_read(base+0x14b1188,12)
  write(base+0x14b11b0,'B',0)
  write(base+0x14b1454,'f',0.)
  write(base+0x14b1250,'f',0.)
if 'balance' in sys.argv:
 site(0x3c92c3,'perch_shoulder')
 site(0x60bfcd,'perch_before')
 # Simulate the rig and animation engine while running the native
 # combat input loop, pad buffer handling and upper-body dispatch.
 rig=alloc(2048)
 upper=alloc(512)
 write(root+0x110,'QQ',rig,rig+1024)
 def play(*args):
  write(read(reg(UC_X86_REG_RSP)+0x30),'Q',upper)
  return 1
 srv.update({0x3b0b70:0,0x425690:0,0x418e80:0,0x08f180:play,0x424870:0,
             0x394960:0,syms['skate_transitions']:0})
 def combat(fire):
  # Run from PcCarmBeforeCombatInput through the native cane checks
  # and PcCarmAfterCombatInput, stopping just before interaction update.
  if not (read(pad+0x28,'I') & 16):write(pad+0x7c,'f',-1.)
  if not (read(pad+0x28,'I') & 128):write(pad+0x88,'f',-1.)
  sp=0x101fff60
  wreg(UC_X86_REG_RSP,sp)
  wreg(UC_X86_REG_RBX,actor)
  wreg(UC_X86_REG_RSI,1)
  old=ct[0x08f180]
  m.emu_start(base+0x60bfc9,base+0x60c111,count=80000)
  assert reg(UC_X86_REG_RIP)==base+0x60c111 and reg(UC_X86_REG_RSP)==sp
  assert read(actor+0x1410,'i')==7 and read(actor+0x3d8,'i')==kind
  assert read(actor+0xc48)==prop and read(actor+0x1420,'i')==-1
  assert ct[0x424cf0]==0 and ct[0x08f180]==old+fire
  assert read(base+0x14b11b0,'B')==fire
  if fire:
   assert read(base+0x14b1468)==upper and read(base+0x14b116c,'B')
   assert m.mem_read(base+0x14b1160,12)==m.mem_read(base+0x14b1188,12)
   # Advance the upper clip to the release cue. Keep the engine projectile
   # factory stubbed, but require the release, aim refresh and ammo charge.
   saved=read(base+0x93eca0,'i')
   prev=ct[0x42d520]
   def emit(w,p,*args):
    assert w==world and p==player
    assert m.mem_read(base+0x14b1160,12)==m.mem_read(base+0x14b1188,12)
    return 1
   srv[0x42d520]=emit
   sp=0x101fc000
   write(sp+0x1e40,'Q',world)
   write(sp+0xd8,'Q',clock)
   write(upper+0x20,'f',.25)
   write(defs+256+0x44,'f',.18)
   wreg(UC_X86_REG_R12,defs+256)
   wreg(UC_X86_REG_RBX,player)
   wreg(UC_X86_REG_RSP,sp)
   m.emu_start(base+0x451452,base+0x4514b0,count=80000)
   assert reg(UC_X86_REG_RIP)==base+0x4514b0
   assert ct[0x42d520]==prev+1 and read(base+0x93eca0,'i')==saved-1
   assert not read(base+0x14b11b0,'B')
   write(base+0x93eca0,'i',saved)
   write(base+0x14b1468,'QQ',0,0)
   write(base+0x14b11b0,'B',0)
   write(base+0x14b1454,'f',0.)
   write(base+0x14b1250,'f',0.)
 step(0)
 for kind in (3,4):
  write(base+0x14b11dc,'I',2)
  write(actor+0x3d8,'i',kind)
  write(actor+0xc48,'Q',prop)
  step(0,state=7)
  assert invoke(0x3c9260,player)==1 and invoke(0x3c8ca0,player)==1
  step(16,1,1,1,state=7)
  hud_result((640,448))
  combat(False)
  step(0,1,1,state=7)
  combat(False)
  step(128,1,1,state=7)
  combat(True)
  step(16,0,0,1,state=7)
  hud_result()
  step(0,state=7)
  step(4|128,1,state=7)
  combat(True)
  step(0,state=7)
  step(16|128,1,1,1,state=7)
  combat(True)
  step(0,1,1)
  step(16,0,0,1)
  step(0,state=7)
  for addr,fmt,val in [(base+0x93ea18,'B',0),(actor+0x1420,'i',12),(actor+0xc48,'Q',0)]:
   prev=read(addr,fmt)
   write(addr,fmt,val)
   assert invoke(0x3c9260,player)==0,hex(addr)
   write(addr,fmt,prev)
  srv[0x1fd410]=0
  step(16,state=7)
  step(0,state=7)
  srv[0x1fd410]=4
  for mode in (2,0):
   write(base+0x14b11dc,'I',mode)
   for slot in (1,2,4):
    srv[0x1fd410]=slot
    step(0,state=7)
    step(1,1,state=7)
    combat(False)
    step(129,1,state=7)
    combat(True)
    step(0,state=7)
    step(16,1,1,1,state=7)
    hud_result((640,448))
    combat(False)
    step(0,1,1,state=7)
    step(128,1,1,state=7)
    combat(True)
    step(16,0,0,1,state=7)
    step(0,state=7)
    # Raw level survives if a prior controller layer took the pad edge.
    write(base+0x93c390,'I',16)
    assert invoke(syms['ob_triangle_input'],player,0,7)==1
    step(0,1,1,state=7)
    step(16,0,0,1,state=7)
    step(0,state=7)
   print('PASS',kind,'mode',mode,'L2 and Triangle fired separately for every slot')
  write(base+0x14b11dc,'I',1)
  step(16,state=7)
  step(1,state=7)
  step(0,state=7)
  write(base+0x14b11dc,'I',2)
  print('PASS',('tightrope'  if kind==3 else 'spire'),'- toggle, HUD, held gadget, simultaneous press, upper-body shots, attachment, exit, settings and invalid states')
 for kind in (-1,0,1,2,5,6,7,8,9,10,100):
  write(actor+0x3d8,'i',kind)
  assert invoke(0x3c9260,player)==0
 step(0)
 assert invoke(0x3c9260,player)==1
 print('PASS unrelated interactions remain blocked and ground aim still eligible')
 sys.exit(0)
step(0)
hud_result()
step(16,1,1,1)
hud_result((640,448))
hud_result((800,560),(.75,.5,-.125,.125),(.0625,0.))
hud_result(None,(0.,1.,0.,0.))
hud_result((640,448))
step(16,1,1,jump=0)
step(16,1,1)
step(0,1,1)
square(False)
step(128,1,1)
square(True)
write(base+0x93eca0,'I',0)
step(128,1,1)
square(False)
write(base+0x93eca0,'I',7)
step(16,0,0,1)
hud_result()
step(0)
step(4,1)
hud_result()
step(4|128,1)
square(True)
step(0)
for shoulder in [1,2,4]:
 srv[0x1fd410]=shoulder
 step(shoulder,1)
 step(0)
 step(16,1,1,1)
 step(0,1,1)
 step(16|shoulder,1,0,1)
 step(0)
srv[0x1fd410]=0
step(16)
step(0)
srv[0x1fd410]=4
srv[0x1fec60]=0
step(16)
step(0)
srv[0x1fec60]=1
write(base+0x14b11dc,'I',1)
step(16)
step(0)
write(base+0x14b11dc,'I',0)
step(16,1,1,1)
step(0,1,1)
step(16,0,0,1)
step(1,1)
step(0)
write(base+0x14b11dc,'I',2)
for n in ('native_debug_menu','native_gadgets','native_shop','native_cutscene','native_replay'):
 srv[syms[n]]=1
 step(16)
 srv[syms[n]]=0
 step(16)
 step(0)
for r,blocked,ok in [(syms['in_safehouse'],1,0),(syms['scene_rebuild'],1,0),(0x14041f0,1,0),(0x93c220,0,2),(0x93ec01,0,1)]:
 write(base+r,'B',blocked)
 step(16)
 write(base+r,'B',ok)
 step(0)
step(16,1,1,1)
step(0,jump=3)
step(16,1,1,1)
step(0,state=11)
step(0)
step(16,1,1,1)
write(world,'I',124)
write(pup+0x6c,'I',124)
assert not invoke(syms['ob_triangle_active'],0)
hud_result()
step(0)
print(f'PASS. {len(draw_batches)} original Sly 3 HUD batches and {ct[syms["native_cross"]]} native fallbacks. Exact donor vertices, RGBA, layer order and shifted display transform verified.')
print(f'PASS. {frame} frames, {ct[0x40f550]} native aim traces, {ct[0x424cf0]} aimed action callbacks. Toggle edges, hold/release, no false cane action, unassigned and locked loadouts, shoulder bindings, inventory, camera alignment, menus, interrupted states and world change verified in emulation.')

# Keep all controller, camera, inventory and action tests above unchanged.
# The following isolates only the rendering gate for a long native timeline.
srv[syms['ob_triangle_active']]=1
srv[syms['aim_shoulder_eligible']]=0
write(base+syms['display']+0x48,'4f',1.,1.,0.,0.)
write(base+syms['cross_ndc'],'2f',0.,0.)
for sample_no,sample in enumerate(hud_oracle['frames'],1000):
 write(base+syms['native_frame'],'I',sample_no)
 write(clock,'f',sample['time'])
 before=len(draw_batches)
 invoke(syms['ob_aim_hud'],0)
 check_art(draw_batches[before:],sample['batches'])
 # A repeated HUD pass in the same frame cannot advance the pulse twice.
 before=len(draw_batches)
 invoke(syms['ob_aim_hud'],0)
 check_art(draw_batches[before:],sample['batches'])
# Aspect changes do not stretch the original artwork. Only the aim center
# follows the native camera/display transform used by the firing ray.
last=hud_oracle['frames'][-1]['batches']
for d,c in [((.75,1.,0.,0.),(0.,0.)),((.5625,1.,0.,0.),(.12,-.2)),
            ((.75,.5,-.125,.125),(.0625,0.))]:
 write(base+syms['display']+0x48,'4f',*d)
 write(base+syms['cross_ndc'],'2f',*c)
 before=len(draw_batches)
 invoke(syms['ob_aim_hud'],0)
 dx=((c[0]-d[2])/d[0])*320;dy=-((c[1]-d[3])/d[1])*224
 check_art(draw_batches[before:],last,(dx,dy))
# Invalid camera state must not feed non-finite vertices to the renderer.
for d,c in [((0.,1.,0.,0.),(0.,0.)),((1.,1.,0.,0.),(float('nan'),0.))]:
 write(base+syms['display']+0x48,'4f',*d)
 write(base+syms['cross_ndc'],'2f',*c)
 before=len(draw_batches)
 invoke(syms['ob_aim_hud'],0)
 assert len(draw_batches)==before
print(f'PASS. Original SCREENOBJ 8364: {len(hud_oracle["frames"])} native-player timeline samples matched, repeated draws stable, 4:3/16:9/ultrawide and shifted camera alignment verified in CPU emulation.')

# Original SCREENOBJ 8362: manually driven part984 acquisition followed by
# original part982's automatic nested lock pulse. The transition is a visual
# Sly 2 adapter and never changes the game target or firing eligibility.
target_oracle=json.loads((Path(__file__).parent/'data/aim_target_native_oracle.json').read_text())
srv[syms['ob_triangle_active']]=0
invoke(syms['ob_aim_hud'],0)
srv[syms['ob_triangle_active']]=1
write(base+syms['display']+0x48,'4f',1.,1.,0.,0.)
write(base+syms['cross_ndc'],'2f',0.,0.)
# Deliberately unmapped address: the real native HUD tests pointer presence,
# so the adapter must not dereference an object whose lifetime it does not own.
write(base+syms['aim_lock'],'Q',0xdeadbeef12345678)
write(base+syms['aim_shoulder_target'],'B',0)
shots,traces=ct[0x424cf0],ct[0x40f550]
def target_batches(batches):return [b for b in batches if len(b['points']) in (96,180)]
for sample_no,sample in enumerate(target_oracle['frames'],2000):
 write(base+syms['native_frame'],'I',sample_no)
 write(clock,'f',sample['time'])
 before=len(draw_batches)
 invoke(syms['ob_aim_hud'],0)
 check_art(target_batches(draw_batches[before:]),sample['batches'],zbase=.9998500347)
 before=len(draw_batches)
 invoke(syms['ob_aim_hud'],0)
 check_art(target_batches(draw_batches[before:]),sample['batches'],zbase=.9998500347)
assert (ct[0x424cf0],ct[0x40f550])==(shots,traces)
# Match native_cross's two distinct target branches exactly. Do not use an
# old free-aim pointer when the shoulder trace explicitly reports no target.
first=target_oracle['frames'][0]['batches']
# Direct non-null to non-null change must restart acquisition on the new lock.
write(base+syms['aim_lock'],'Q',0xface001122334455)
before=len(draw_batches);invoke(syms['ob_aim_hud'],0)
check_art(target_batches(draw_batches[before:]),first,zbase=.9998500347)
assert (ct[0x424cf0],ct[0x40f550])==(shots,traces)
print('PASS: Direct target switch restarts acquisition without firing or tracing again.')
for shoulder,flag,lock,visible in [(1,0,0xdeadbeef12345678,False),(1,1,0,True),
                                  (0,1,0,False),(0,0,0xdeadbeef12345678,True),
                                  (0,0,0,False)]:
 srv[syms['aim_shoulder_eligible']]=shoulder
 write(base+syms['aim_shoulder_target'],'B',flag)
 write(base+syms['aim_lock'],'Q',lock)
 before=len(draw_batches)
 invoke(syms['ob_aim_hud'],0)
 art=target_batches(draw_batches[before:])
 if visible:check_art(art,first,zbase=.9998500347)
 else:assert not art
print(f'PASS. Original SCREENOBJ 8362: {len(target_oracle["frames"])} native-player acquisition/lock samples matched. Both native target branches, immediate loss, reacquisition and repeated draw stability verified; no target dereference or firing during HUD drawing.')
