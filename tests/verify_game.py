"""Offline tests of the shipped code, with a bounded Windows/engine fixture."""
import sys,struct
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from pe_patch import symbols
from game_build import SITES
import pefile
from unicorn import *
from unicorn.x86_const import *
S=symbols('Source/police/build/symbols.txt')
B=int(sys.argv[1],0) if len(sys.argv)>1 else 0x140000000
U=Uc(UC_ARCH_X86,UC_MODE_64)
pe=pefile.PE('build/Carmelita-Game.exe',fast_load=True)
if B!=0x140000000:pe.parse_data_directories(directories=[5])
if pe.OPTIONAL_HEADER.ImageBase!=B:pe.relocate_image(B)
U.mem_map(B,(pe.OPTIONAL_HEADER.SizeOfImage+4095)&~4095)
U.mem_write(B,pe.get_memory_mapped_image())
U.mem_map(0x100000,0x300000)
U.mem_map(0x10000000,0x1000000)
REG=[UC_X86_REG_RCX,UC_X86_REG_RDX,UC_X86_REG_R8,UC_X86_REG_R9]
R,W=U.reg_read,U.reg_write
read=lambda a,n:bytes(U.mem_read(a,n))
write=U.mem_write
q=lambda a:struct.unpack('<Q',read(a,8))[0]
d=lambda a:struct.unpack('<I',read(a,4))[0]
b=lambda a:read(a,1)[0]
def wq(a,x):write(a,struct.pack('<Q',x))
def wd(a,x):write(a,struct.pack('<I',x&0xffffffff))
def wb(a,x):write(a,bytes([x]))
def cstr(a):return read(a,256).split(b'\0')[0]
def addr(k):return B+S[k]
stop=0x110000; stack=0x3f0008
heap=0x10000000
alloc={}
def new(n):
 global heap
 assert 0<n<0x100000
 x=heap;heap+=((n+31)//16)*16;assert heap<0x10ff0000
 alloc[x]=n
 return x
def free(x):
 assert x in alloc,hex(x)
 write(x,b'\xdd'*alloc.pop(x))
def ret(x=0):
 sp=R(UC_X86_REG_RSP)
 W(UC_X86_REG_RIP,q(sp));W(UC_X86_REG_RSP,sp+8)
 W(UC_X86_REG_RAX,x&0xffffffffffffffff)
def call(a,*args):
 if isinstance(a,str):a=S[a]
 for reg,x in zip(REG,args):W(reg,x)
 W(UC_X86_REG_RSP,stack);wq(stack,stop)
 try:
  U.emu_start(B+a,stop,count=1800000)
  assert R(UC_X86_REG_RIP)==stop and R(UC_X86_REG_RSP)==stack+8
 except Exception:
  print('At',hex(R(UC_X86_REG_RIP)-B),'calling',hex(a),'return',hex(q(R(UC_X86_REG_RSP))-B))
  raise
 return R(UC_X86_REG_RAX)
def branch(a):return a+5+struct.unpack('<i',read(B+a+1,4))[0]
for pc,(_,name) in SITES.items():assert branch(pc)==S[name]
assert branch(0x18109d)==S['pj_menu'] and branch(0x41fd80)==S['hf_load']
state={'current':0,'sly':1,'saved':None,'writes':[],'preview':0}
entry_points=set(S.values())
def code(u,pc,size,ctx):
 r=pc-B
 if r>=0x4b02000 and r not in entry_points:return
 a,c,n,z=[R(reg) for reg in REG]
 if r in (0x91e560,0x91e5d0):ret(new(a))
 elif r==0x91e520:free(a);ret()
 elif r==0x7c4e70:ret(len(cstr(a)))
 elif r==0x7c4de0:ret((read(a,n)>read(c,n))-(read(a,n)<read(c,n)))
 elif r in (0x7c4de8,0x7c4df0):write(a,read(c,n));ret(a)
 elif r==0x7c4df8:write(a,bytes([c&255])*n);ret(a)
 elif r==0x7c4e40:ret((cstr(a)>cstr(c))-(cstr(a)<cstr(c)))
 elif r==0x7c4e78:ret((cstr(a)[:n]>cstr(c)[:n])-(cstr(a)[:n]<cstr(c)[:n]))
 elif r in (S['file_open'],S['game_log'],S['mg84_current_bentley']):ret()
 elif r==S['native_wfopen']:
  path=read(a,256).decode('utf-16-le',errors='ignore').split('\0')[0]
  state['lastpath']=path
  ret(1 if read(c,2)==b'w\0' else int(path.endswith('Carmelita_Movement.ini') and 'prefs' in state))
 elif r==S['native_fread']:
  data=state['prefs'][:n];write(a,data);ret(len(data))
 elif r==S['native_file_attributes']:ret(0xffffffff)
 elif r==S['native_fwrite']:state['writes'].append(read(a,n));ret(n)
 elif r==S['native_fclose']:ret()
 elif r==S['native_move_file']:ret(1)
 elif r==S['native_player']:ret(state['current'])
 elif r==S['pj_is_class']:ret(int(a==state['current'] and c==0x35 and state['sly']))
 elif r==0xfe280:ret(int(a==c==0x35))
 elif r==0x5daa10:ret(1)
 elif r in (S['hf_original_load'],S['hf_load_file']):ret()
 elif r==0x4a9a80:ret(0x1a0000) # empty TestKeys vector
 elif r==0x78b1d0:ret(int(c==state['held']))
 elif r==0x5fb2c0:ret(0)
 elif r==S['original_binoc_scene']:state['scenes'].append((a,c,n,z&0xffffffff));ret()
 elif 0x7c4c00<=r<=0x7c5400:raise RuntimeError('Unexpected library call '+hex(r))
U.hook_add(UC_HOOK_BLOCK,code)
def check_retired():
 data=Path('build/Carmelita-Game.exe').read_bytes()
 for lab in (b'Mirror gun arm pose',b'Replace Sly on Binocucom',b'mirror_gun_arm',b'binocucom_replacement'):
  assert lab not in data,lab
 for a,t in [(0x17df8a,0x17e036),(0x17ebf8,0x17eca4),(0x4203e8,0x420416),(0x420744,0x420772),(0x4135f8,0x413636),(0x414154,0x414194),(0x411650,0x412250),(0x3cd130,S['binoc_owner'])]:
  assert b(B+a)==0xe9 and branch(a)==t
 assert b(B+0x93ec93)==0
 for v in [1,0,1]:
  call(0x3cd060,v)
  assert b(B+0x93ec93)==0 and (call(0x3cd050)&255)==0
  wb(B+0x93ec93,v)
  assert read(B+0x411514,9)==bytes([144])*9 and read(B+0x44eb48,13)==bytes([144])*13
  wb(B+0x93ec93,0)
  call(0x3cd140,v)
  assert b(B+0x14b1260)==0
 print('PASS F9 row removal, no legacy keys, setters disabled, non-mirror idle and movement routes')
def check_keys():
 flag=B+0x14b168f
 wb(flag,0)
 assert branch(0x928f86)==0x4aa020
 call(0x4aa020)
 assert b(flag)==1
 wq(addr('world_ptr'),0x150000)
 wq(q(B+0xb23d10),0x180000)
 assert branch(0x219263)==0x1a4a000
 def cam(v,expect):
  state['held']=0x122 if v else 0
  call(branch(0x219263),0x180000,0x122)
  assert b(B+0x1408121)==expect
 cam(0,0);cam(1,1);cam(1,1);cam(0,1);cam(1,0);cam(0,0)
 def key(v,expect):
  state['held']=v
  wq(stack+40,0x180018);wq(stack+48,0x180020)
  call(0x169ed0,0,0x180000,0x180008,0x180010)
  assert b(B+0x1408248)==expect,(v,expect,b(B+0x1408248))
 for shortcut,page in [(0x12b,0),(0x12a,13),(0x12b,0)]:
  key(0,0);key(shortcut,1)
  assert d(q(B+0x1408238)-16)==page
  key(shortcut,1);key(0,1);key(shortcut,0);key(0,0)
 free(q(B+0x1408230));write(B+0x1408230,bytes(24))
 # Tear down the native global status string after the menu test.
 st=B+0x93bc40
 if q(st)!=st+16:
  print('Menu status',cstr(q(st)));free(q(st));write(st,bytes(32));wq(st,st+16)
 wq(addr('world_ptr'),0);wq(q(B+0xb23d10),0);assert not alloc,alloc
 print('PASS native debug startup, F1 free camera, F10 debug page, F9 Carmelita page, held keys and repeated toggles')
def check_menu():
 folder=0x120000;write(folder,'V:\\Test'.encode('utf-16le')+b'\0\0')
 wq(addr('user_override'),folder);wq(addr('user_override')+8,7)
 vec=0x121000;control=0x121040;direction=0x1210d0
 def string(p):
  s=read(q(p),q(p+8));assert b(q(p)+len(s))==0
  if len(s)<=15:assert q(p)==p+16
  else:assert q(p) in alloc
  return s.decode('ascii')
 def add(label):
  write(control,bytes(136));write(0x122000,label.encode()+b'\0')
  call('f9_string_init',control,0x122000)
  call('f9_string_init',control+32,0x122000+len(label))
  call('pj_item_emplace',vec,control);call('pj_item_destroy',control)
 def build():
  write(vec,bytes(24))
  for lab in ('Replace Sly by default','Health HUD','Voice','Landing SFX','Save mod settings now'):add(lab)
  call(branch(0x18109d),vec)
  start,end,cap=q(vec),q(vec+8),q(vec+16)
  assert start in alloc and start<end<=cap and (end-start)%136==0
  rows=[(string(p).strip(),string(p+32),p) for p in range(start,end,136)]
  return rows
 def destroy():
  for p in range(q(vec),q(vec+8),136):call('pj_item_destroy',p)
  free(q(vec));assert not alloc,alloc
 def action(label,delta=0):
  *_,p=next(row for row in rows if row[0]==label)
  fun=p+(104 if delta else 72);wd(direction,delta)
  assert q(fun+16) and q(fun+24)
  call(q(fun+24)-B,fun,direction)
 def labels():return [r[0] for r in rows]
 def value(label):return dict((k,v) for k,v,_ in rows)[label]
 voice='Sly 3 "Carmelita Voice"';eggs='[+] Easter Eggs'
 rows=build();print('Collapsed',labels(),flush=True)
 assert voice not in labels() and eggs in labels() and 'Skateboard' not in labels()
 walk='Walk animation';run='Run animation'
 assert walk not in labels() and run not in labels()
 rope='Rope walk'
 assert rope not in labels() and '[+] Animations' in labels()
 action('[+] Animations');destroy()
 for mask,choice,delta in [(3,walk,-1),(2,run,0),(0,walk,1),(1,run,-1)]:
  rows=build()
  assert labels().index('[-] Animations')<labels().index(walk)<labels().index(run)<labels().index(rope)<labels().index(eggs)
  assert value(rope)=='Experimental Rope Walk 1'
  assert value(walk)==('Sly 3' if mask&1 else 'Original') and value(run)==('Sly 3' if mask&2 else 'Original')
  assert call('cv_motion_choice')==mask
  action(choice,delta);destroy()
  saved=mask^(1 if choice==walk else 2)
  assert state['writes'][-1]==('walk=%d\r\nrun=%d\r\nrope=3\r\n'%(saved&1,saved>>1)).encode()
  assert state['lastpath'].endswith('Carmelita_Movement.ini.tmp')
  state['prefs']=state['writes'][-1];wb(addr('motion_loaded'),0);wd(addr('motion_flags'),3-saved)
  assert call('cv_motion_choice')==saved
 names=['Default 1','Default 1.5','Default 2','Experimental Rope Walk 1','Experimental Rope Walk 2','High Heels Ropewalk']
 for mask in range(4):
  base=('walk=%d\r\nrun=%d\r\n'%(mask&1,mask>>1)).encode()
  for suffix,idx in [(b'',3),(b'heels=0\r\n',3),(b'heels=1\r\n',5)]:
   state['prefs']=base+suffix
   wb(addr('motion_loaded'),0);wd(addr('motion_flags'),0)
   rows=build();assert value(rope)==names[idx]
   destroy()
  for delta in [1,1,1,1,1,0,-1,-1,-1,-1,-1,-1]:
   rows=build()
   assert value(rope)==names[idx]
   action(rope,delta);destroy()
   idx=(idx+(1 if delta>=0 else -1))%6
   assert state['writes'][-1]==base+('rope=%d\r\n'%([1,5,2,3,6,4][idx])).encode(),state['writes'][-1]
   state['prefs']=state['writes'][-1];wb(addr('motion_loaded'),0);wd(addr('motion_flags'),0)
   assert call('cv_motion_choice')==mask+[8,16,12,0,20,4][idx]
  rows=build();action(walk);destroy()
  rows=build();assert value(rope)==names[idx]
  action(walk);destroy()
  assert call('cv_motion_choice')==mask+4
 for bad in [b'rope=9\r\n',b'rope=1\r\n!',b'heels=2\r\n']:
  state['prefs']=base+bad;wb(addr('motion_loaded'),0);wd(addr('motion_flags'),3)
  rows=build();assert value(rope)=='Experimental Rope Walk 1'
  before=len(state['writes']);action(rope);destroy();assert before==len(state['writes'])
  wb(addr('motion_readonly'),0)
 wd(addr('motion_flags'),3)
 del state['prefs']
 rows=build();action('[-] Animations',-1);destroy()
 rows=build();assert rope not in labels();action(eggs);destroy()
 rows=build();action('[+] Animations',1);destroy()
 rows=build();assert rope in labels() and 'Skateboard' not in labels()
 action(eggs);destroy()
 rows=build();assert rope not in labels() and 'Skateboard' in labels()
 action('[+] Animations');destroy()
 print('PASS Experimental Rope Walk 1 default, six rope styles, next/previous, legacy two-line and heels profiles, malformed input, persistence, native menu grouping')
 print('PASS F9 walk/run grouping, independent choices, four combinations, profile save and reload')
 rows=build();action('[+] Voice / Sound');destroy()
 rows=build();print('Voice',labels(),flush=True)
 assert labels().index('[-] Voice / Sound')<labels().index(voice)<labels().index('[+] HUD / icons')
 assert value(voice)=='OFF' and 'Preview Sly 3' not in labels()
 action(voice);destroy()
 assert state['lastpath'].endswith('Carmelita_Voice.ini.tmp')
 rows=build()
 assert value(voice)=='ON' and 'Preview Sly 3' in labels() and labels().index('Preview Sly 3')==labels().index(voice)+1
 assert state['writes'][-1]==b'version=1\r\nsly3_voice=1\r\n'
 action(voice,-1);destroy()
 rows=build();assert 'Preview Sly 3' not in labels() and value(voice)=='OFF'
 assert state['writes'][-1]==b'version=1\r\nsly3_voice=0\r\n'
 action(eggs);destroy()
 rows=build();print('Extras',labels(),flush=True)
 assert voice not in labels() and labels()[-4:]==['[-] Easter Eggs','[+] Magnet Pole','Skateboard','[+] Jetpack']
 action('[+] Jetpack');action('[+] Magnet Pole');destroy()
 for target in ('Stealth Slide','Original Board','KH II Board','Stealth Slide'):
  rows=build()
  assert value('Skateboard')==target and 'Equip pole' in labels() and 'Power drain' in labels()
  assert value('Equip pole')=='Use Bentley'
  action('Skateboard',1);destroy()
 rows=build();action('[-] Easter Eggs',-1);destroy()
 rows=build();assert eggs in labels() and 'Equip pole' not in labels() and 'Skateboard' not in labels()
 action(eggs,1);destroy()
 rows=build();action('[+] Voice / Sound',1);destroy()
 rows=build();assert voice in labels() and eggs in labels() and 'Skateboard' not in labels()
 destroy()
 print('PASS actual F9 grouping, labels, expansion, native string/vector lifetimes, toggle, preview visibility, settings writes, gadgets and board cycle')
def check_hud():
 player=0x130000;other=0x140000;world=0x150000;cls=0x160000
 root=0x170000;pup=addr('native_pup')
 def setup():
  state.update(current=player,sly=1)
  wq(addr('world_ptr'),world);wd(world,19)
  wq(addr('intro_title_object'),0)
  wb(addr('in_safehouse'),0);wb(addr('hud_guest'),0)
  wb(addr('intro_saved_default'),1);wb(addr('hud_automatic'),1);wb(addr('hud_menu_selection'),0)
  wd(addr('mm_outfit'),0);wd(pup,0);wq(pup+16,root);wq(pup+0x60,player);wb(pup+0x68,1);wd(pup+0x6c,19)
  wq(player+8,cls);wd(cls,0x35);wb(B+0x93ec01,1)
  wq(B+0x93c1f8,player);wq(B+0x93c200,0x180000)
  wb(B+0x14b1260,1)
 def check(expected,binoc=None):
  if binoc is None:binoc=expected
  for old in [0,1]:
   wb(B+0x14b1260,old)
   assert call(0x3cd130)&255==binoc
   state['scenes']=[]
   for target in [0,1]:
    call(branch(0x204a15),0x110100,0x110200,0x110300,target)
   assert state['scenes']==([(0x110100,0x110200,0x110300,t) for t in (0,1)] if binoc else [])

  for r in ['hud_owner','hud_health','hud_symbols','hud_ammo']:
   got=call(r,player)&255
   assert got==expected,(r,got,expected)
  if not expected:assert not (call('hud_cross')&255)
 setup();check(1)
 for k in [1,2]:wd(addr('mm_outfit'),k);wd(pup,k);check(1)
 wb(addr('intro_saved_default'),0);check(0)
 wb(addr('hud_automatic'),0);check(0)
 wb(addr('hud_menu_selection'),1);check(1)
 for pos,val,size in [(addr('world_ptr'),0,8),(addr('intro_title_object'),root,8),(addr('in_safehouse'),1,1),(addr('hud_guest'),1,1),(pup+0x68,0,1),(pup+0x6c,18,4),(pup+0x60,other,8),(pup+16,0,8),(pup,1,4),(addr('mm_outfit'),-1,4)]:
  setup();{1:wb,4:wd,8:wq}[size](pos,val);check(0,int(pos==pup+0x68))
 setup();state['sly']=0;check(0)
 for k in range(6):
  state['sly']=1;state['current']=other;check(0)
  state['current']=player;check(1)
 assert call('hud_ammo',other)&255==0
 print('PASS automatic Binocucom scene and HUD in default and manual play, three outfits, Sly with stale puppet, legacy ON and OFF, hidden model, intro, SafeHouse, other character, level transitions and repeat switches')
check_retired();check_keys();check_menu();check_hud()
print('PASS full executable fixture at',hex(B))
