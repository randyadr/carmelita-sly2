"""Emulate release hooks with in-memory file, game path and outfit services."""
from pathlib import Path
import math
exec(Path('tests/verify_game.py').read_text().split("state={'current'")[0])
def wf(p,f):write(p,struct.pack('<f',f))
def vec(p):return struct.unpack('<3f',read(p,12))
def put(p,x,y=0,z=0):write(p,struct.pack('<3f',x,y,z))
def path(a):return read(a,256).decode('utf-16-le',errors='ignore').split('\0')[0]
files={}
folder='D:\\Games\\雪\\User'
write(0x160000,(folder+'\0').encode('utf-16-le'))
wq(addr('user_override'),0x160000);wq(addr('user_override')+8,len(folder))
world,actor,lo,leader,other,job,child,offset,goal,org=range(0x200000,0x2a0000,65536)
state=dict(writes=0,blocked=0,recover=False,plans=0,nav=[],asset=True)
def services(u,pc,size,ctx):
 r=pc-B
 a,c,n,z=[R(reg) for reg in REG]
 if r in [S['hf_original_load'],S['game_log'],S['hf_request'],S['native_save_settings']]:ret()
 elif r==S['native_file_attributes']:ret(0x80 if path(a) in files else 0xffffffff)
 elif r==0x3cd250:ret(1)
 elif r==0x3b0b70:ret()
 elif r==S['hf_user_directory']:
  wq(a,0x162000);wq(a+8,7);write(0x162000,('C:\\Temp\0').encode('utf-16-le'));ret(a)
 elif r==S['hf_path_destroy']:ret()
 elif r==S['native_wfopen']:
  state['file']=path(a)
  if read(c,2)==b'w\0':
   if state['blocked']:state['blocked']-=1;ret()
   else:ret(1)
  else:ret(int(path(a) in files))
 elif r==S['native_fread']:
  data=files[state['file']][:n];write(a,data);ret(len(data))
 elif r==S['native_fwrite']:
  state['writes']+=1;files[state['file']]=read(a,n);ret(n)
 elif r==S['native_fclose']:ret()
 elif r==S['native_move_file']:
  assert n==9 and path(a)==path(c)+'.tmp'
  files[path(c)]=files.pop(path(a));ret(1)
 elif r==0x3004160:ret(int(state['asset']))
 elif r==S['hf_field']:wd(z,2);ret()
 elif r==S['native_player']:ret(state.get('player',leader))
 elif r==S['native_actor']:ret(actor if a==lo else lead_actor if a==leader else 0)
 elif r==0x91ed70:
  assert a==actor and n==B+0xee29f0
  ret(actor)
 elif r==S['gang_motion']:state['gaits']+=1;ret()
 elif r==S['gang_face']:state['faces'].append((a,xf(1)));ret()
 elif r in (S['native_sin'],S['native_cos'],S['native_atan2']):
  v=math.sin(xf(0)) if r==S['native_sin'] else math.cos(xf(0)) if r==S['native_cos'] else math.atan2(xf(0),xf(1))
  W(UC_X86_REG_XMM0,struct.unpack('<I',struct.pack('<f',v))[0]);ret()
 elif r==S['native_drop']:
  x,y,_=vec(a);wf(a+8,0);ret(int(state['floor'](x,y)))
 elif r==S['native_clear']:ret(int(state['clear'](vec(a),vec(c))))
 elif r==0x15ec0:ret()
 elif r==0x336500:ret(world)
 elif r==0x35a70:wq(a,0);ret()
 elif r==0x1586f0:
  assert a==actor and d(c+8)==12
  state['rescues'].append(vec(c+28));wd(a+0xf4,1);ret()
 elif r==S['gang_recover']:ret(int(state['recover']))
 elif r==S['gang_assign']:state['offset']=vec(n);ret()
 elif r==S['gang_plan']:
  state['plans']+=1;write(a+0x6c,read(leader,12));ret()
 elif r in (S['native_position'],0x26fe50):write(a,read(c,8)+bytes(4));ret(a)
 elif r==S['gang_nav']:
  state['nav'].append(vec(n));ret(int(len(state['nav'])>=state['success']))
U.hook_add(UC_HOOK_BLOCK,services)
hair=folder+'\\Carmelita_Hair.ini'
def reset():
 for key in ['hf_initialized','hf_pending_write','hf_durable_file','hf_readonly_file','hf_attempt_allowed']:wb(addr(key),0)
 for key in ['hf_live','hf_preferred']:write(addr(key),struct.pack('<3i',0,0,2))
 call('hf_load')
def styles():return struct.unpack('<3i',read(addr('hf_live'),12))
reset()
assert styles()==(0,0,2)
for slot,style in enumerate((6,10,11)):
 wd(addr('hf_active'),slot)
 if slot==0:state['blocked']=1
 call(0x3cd1b0,style)
 assert styles()==(style,)*3 and files[hair].count(('='+str(style)+'\r\n').encode())==3
 reset();assert styles()==(style,)*3
 for i in range(3):
  wd(addr('hf_live')+4*i,0);call('hf_change_outfit',world,i)
  assert styles()==(style,)*3
  call('hf_read',0,1,0,addr('hf_live')+4*i)
  assert styles()==(style,)*3
before=files[hair]
state['asset']=False
call(0x3cd1b0,6);call(0x3cd1b0,99)
assert files[hair]==before and styles()==(11,)*3
state['asset']=True;state['blocked']=3
call(0x3cd1b0,3);assert files[hair]==before
call('hf_change_outfit',world,1)
reset();assert styles()==(3,)*3
alt=folder+'\\Carmelita_Hair_Last.ini'
assert alt in files
files.pop(alt)
files[hair]=b'version=9\r\n'
reset();call(0x3cd1b0,2);assert files[hair]==b'version=9\r\n'
reset();assert styles()==(2,2,2)
print('PASS hair across three outfits, restart, temporary write failures and unsupported-file recovery')
# Execute the actual F9 action, label and safehouse path.
wd(addr('hf_active'),0)
for style in (1,3,4,6,9,10,11,0,2):
 call(branch(0x16cce7))
 assert styles()==(style,)*3,(style,styles())
 label=cstr(call(branch(0x17e161)))
 assert label==cstr(call(branch(0x1843b8)))
 reset()
 assert styles()==(style,)*3 and label==cstr(call(branch(0x17e161)))
call(0x41b290)
reset()
assert styles()==(1,1,1) and cstr(call(branch(0x17e161)))==b'Long Flow'
# If the launcher override arrives late, loading must rebind to its profile.
wq(addr('user_override')+8,0);reset()
assert styles()==(0,0,2)
wq(addr('user_override')+8,len(folder))
assert call('hf_choice')==1 and styles()==(1,1,1)
# Reproduce renderer fallback. Keep the menu, disk and eventual mesh in sync.
wq(addr('world_ptr'),world);wd(world,10)
state['asset']=False
wd(addr('hf_live'),0)
assert call(branch(0x4937c2))==0 and call('hf_choice')==1
state['asset']=True
wf(addr('clock_state'),2);assert call(branch(0x4937c2))==1
for k in range(3):
 wd(world,11+k);wd(addr('hf_active'),k);wd(addr('hf_live')+4*k,0)
 assert call(branch(0x4937c2))==1
reset();assert styles()==(1,1,1)
print('PASS F9 cycling all nine choices, safehouse, late profile selection and restoring a temporary mesh fallback')
backup=folder+'\\Carmelita_Backup.ini'
assert call('ob_mode')==2
assert cstr(call('ob_mode_name'))==b'Interpol Officers'
for mode in (1,0,2):
 files[backup]=('version=1\nbackup_mode=%d\n'%mode).encode()
 wd(addr('chosen'),-1);assert call('ob_mode')==mode
print('PASS Interpol default and saved backup modes')
def xf(i):return struct.unpack('<f',struct.pack('<I',R(UC_X86_REG_XMM0+i)&0xffffffff))[0]
lead_actor=0x2b0000
wb(addr('scene_rebuild'),0)
# The port registers these class ranges at startup. Only exact matches are needed here.
for cls in (0xc2,0x36):wd(B+0x938120+64*cls+8,cls+1)
state.update(floor=lambda x,y:True,clear=lambda a,b:True,gaits=0,faces=[],rescues=[])
wd(lead_actor+0xf4,-1);wd(actor+0xf4,-1)
wd(job+0x28,0xc2);wq(actor+0x2a8,0x2c0000);wq(actor+0x2b0,0x2c0008);wq(0x2c0000,job)
wq(job,0x2d0000);wq(0x2d0050,B+0x16980)
def set_murray(x,y=0):
 put(lo,x,y);wq(lo+8,0x2e0000);wd(0x2e0000,0x36)
g=addr('gang_state')
wq(addr('world_ptr'),world);wd(world,102);wd(g,102);wb(g+0x68,1);wd(g+0x64,3)
for i,obj in enumerate((leader,lo,other,0x2a0000)):wq(g+8+i*8,obj);wb(obj+0x92,1)
wq(actor+8,lo);wq(job+0x38,actor);wq(job+0x48,child);wq(job+0x58,leader)
put(offset,-420);put(leader,825);set_murray(0);wf(addr('clock_state'),1)
call(branch(0x39d565),actor,leader,offset)
assert state['offset']==(-275,0,0),state
call(branch(0x16f83),job);assert state['plans']==1 and vec(job+0x60)==(-185,0,0)
call('gang_refresh',job);assert state['plans']==1
set_murray(540);wf(addr('clock_state'),2);call('gang_refresh',job)
assert state['plans']==2 and vec(job+0x60)==(-275,0,0)
put(leader,935);wf(addr('clock_state'),3);call('gang_refresh',job)
assert state['plans']==3
state['recover']=True;put(leader,1250);wf(addr('clock_state'),4)
assert call('gang_refresh',job)&255 and state['plans']==3
put(goal,605);put(org,540)
def route(success):
 state.update(nav=[],success=success)
 W(UC_X86_REG_RBX,job)
 result=call(branch(0x16463),world,org,goal,actor+0x2c0)&255
 return result,[x[0] for x in state['nav']]
assert route(1)==(1,[605])
assert route(2)==(1,[605,770])
assert route(3)==(1,[605,770,935])
assert route(4)==(0,[605,770,935])
for off,val in [(0x64,1),(0,101),(0x68,0)]:
 old=d(g+off);wd(g+off,val);assert route(3)==(0,[605]);wd(g+off,old)
wq(actor+8,other);assert route(3)==(0,[605])
call('gang_start',actor,leader,offset);assert state['offset']==(-420,0,0)
print('PASS Murray formation, catch-up and turn, recovery preserved, route failures, solo, other members, dismissal and stale world')
# Actual companion Update, including its transition into RecoverActorTo.
# Synthetic contact tests stand in for the level collision mesh.
wb(B+0x16fd1+0x13ed20f,1)  # Debug() initialized and disabled.
def start(gap=480):
 state.update(plans=0,player=leader,faces=[],rescues=[],recover=False,
              floor=lambda x,y:True,clear=lambda a,b:True,gaits=0)
 wq(actor+8,lo);wq(job+0x48,child);wd(job+0x78,0);wd(actor+0xf4,-1)
 wd(lead_actor+0xf4,-1);set_murray(0);put(leader,gap)
 put(job+0x94,-999);put(actor+0x14,0,500)
 put(other,0,-1000);put(0x2a0000,0,1000)
 call('gang_start',actor,leader,offset)
def tick(t):
 wf(addr('clock_state'),t)
 call(0x16d70,job)
def gait():call(branch(0x232dee),actor,0,1)
for hz in [30,60,120]:
 start()
 for i in range(2*hz):
  t=i/hz
  set_murray(0,35*math.sin(t*14))
  tick(t)
  if state['rescues']:break
  gait()
  if t<.47:assert not state['faces']
 assert 1.4<=t<=1.65 and len(state['rescues'])==1,(t,state)
 assert d(job+0x78)==1 and not q(job+0x48)
 assert 274<math.dist(state['rescues'][0],vec(leader))<276
 assert state['faces'] and all(obj==lo and abs(rad+math.pi/2)<.10 for obj,rad in state['faces'])
 assert state['gaits']==i and state['plans']==2,state
 print('PASS lateral running at',hz,'Hz, turn then native recovery at',round(t,3),'s')
start(950)
for i in range(45):
 set_murray(i*40);put(leader,950+i*40);tick(i*.1);gait()
assert not state['faces'] and not state['rescues']
start(1180)
for i in range(26):set_murray(i*23);tick(i*.1);gait()
assert state['plans']==1 and not state['faces'] and not state['rescues'],state
start(280)
for i in range(26):tick(.1*i);gait()
assert not state['faces'] and not state['rescues']
start(480)
for i in range(7):tick(.1*i)
assert vec(job+0x60)[0]==0
set_murray(175);tick(.8);gait()
assert vec(job+0x60)[0]==-275 and not state['faces']
print('PASS moving leader, healthy long path, stationary formation and return to normal spacing')
for condition in ['edge','wall','ceiling','jump','switch','scene','suspended','reassign']:
 start()
 if condition=='edge':state['floor']=lambda x,y:abs(y)<25
 if condition=='wall':state['clear']=lambda a,b:False
 if condition=='ceiling':state['clear']=lambda a,b:b[2]<300
 if condition=='jump':wd(lead_actor+0xf4,3)
 if condition=='switch':state['player']=lo
 if condition=='scene':wb(addr('scene_rebuild'),1)
 if condition=='suspended':wd(job+0x54,1)
 for i in range(22):
  if condition=='reassign' and i%4==0:call('gang_start',actor,leader,offset)
  tick(i*.1);gait()
 assert not state['rescues'] and vec(job+0x94)[0]==-999,condition
 if condition!='jump':assert not state['faces'],condition
 wb(addr('scene_rebuild'),0);wd(job+0x54,0)
start()
put(other,205)
for i in range(19):
 tick(i*.1)
 if state['rescues']:break
assert math.dist(state['rescues'][0],vec(other))>=170
print('PASS edge, wall, overhead, jump, player switch, scene, suspended follow, reassign, avoiding occupied recovery point')
start()
for i in range(7):tick(i*.1)
wd(job+0x78,2);gait();wd(job+0x78,0)
wq(actor+0x2b0,0x2c0000);gait();wq(actor+0x2b0,0x2c0008)
state['player']=lo;gait();state['player']=leader
assert not state['faces']
gait();assert len(state['faces'])==1
wf(addr('clock_state'),1.5);gait()
assert len(state['faces'])==1
print('PASS same-frame attack, removed job, player control, valid steering and timeout')
