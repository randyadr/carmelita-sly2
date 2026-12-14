"""Usage from the 0.155.5 source root: python tests/compare_defaults.py ../rev12 ../rev13"""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import os,sys,subprocess,json
def fixture(root,styles):
 src=(root/'tests/animation.py').read_text()
 def part(a,b):return src[src.index(a):src.index(b,src.index(a))]
 setup=src[:src.index('for outfit in range(3):')]+part('rig=json.loads','worst=0')+part('ids=[15,18,21,23,25,27,29,32','def check_straps')+part('wire,player_xf,draw_matrix=','def wire_sample')+part('curve=0x2fa000','for slope in (-.43')
 code=setup+'\nstyles='+repr(styles)+'''
state.update(aim=0,shot=0,size=1,lift=0)
for mode in styles:
 wd(addr('motion_flags'),mode)
 for idx,slope in enumerate((-.53,0,.55)):
  write(curve+512,struct.pack('<6f',-300,0,280-300*slope,300,0,280+300*slope))
  x=0.
  for frame in range(36):
   speed=[0,20,40,58,64,80][frame] if frame<6 else 180 if frame<21 else -128 if frame<32 else 0
   x+=speed/30
   matrix(player_xf+64,(x,0,280+x*slope))
   wf(pup+0x164,speed);wf(addr('clock_state'),400+idx*10+frame/30)
   wd(addr('native_frame'),frame)
   for j,k,r in ((91,94,1),(89,97,-1)):
    step=26*r*math.cos(frame*.42)
    high=max(0,15*r*math.sin(frame*.42))
    z=280+x*slope
    matrix(bone(j)+64,(x,r*14,z+125+3*math.sin(frame*.4)))
    matrix(bone(j+1)+64,(x+32+step*.5,r*12,z+62+high/2))
    putmat(bone(k)+64,(r,0,0),(0,1,0),(0,0,r),(x-9+step,r*9,z+13.25+step*slope+high))
   draw();assert call(branch(0x5a6594),root,draw_matrix)&255
   def pos(i,delta=(0,0,0)):return point(draw_matrix,output(i,add(at(i),delta)))
   print('frame',json.dumps([pos(i) for i in (89,90,91,92,94,97)]+[pos(i,(9,0,-13.25)) for i in (94,97)]))
'''
 env=os.environ.copy()
 env['PYTHONPATH']=str(root/'tests')+os.pathsep+env.get('PYTHONPATH','')
 run=subprocess.run([sys.executable,'-c',code],cwd=root,env=env,capture_output=True,text=True)
 if run.returncode:raise RuntimeError(run.stderr)
 return [json.loads(line[6:]) for line in run.stdout.splitlines() if line.startswith('frame ')]
with ThreadPoolExecutor(3) as pool:
 builds=[pool.submit(fixture,Path(p).resolve(),[3]) for p in sys.argv[1:3]]
 current=fixture(Path.cwd(),[11,15])
 assert len(current)==216
 for idx,job in enumerate(builds):
  old=job.result();new=current[idx*108:idx*108+108]
  assert len(old)==len(new)==108
  assert old[9]!=old[12]
  error=max(abs(u-v) for a,b in zip(old,new) for c,d in zip(a,b) for u,v in zip(c,d))
  print('Default',idx+1,'compared with 0.154.'+str(idx+2),len(old),'frames, max absolute difference',error,flush=True)
  assert error<.001
 assert current[:108]!=current[108:]
 print('PASS original boot, hip, ankle and knee positions, three slopes, start, stride, reverse and stop')
