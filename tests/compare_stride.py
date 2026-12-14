"""Pass the 0.155.1 and 0.155.2 build directories to check each rope walk."""
from pathlib import Path
import os,sys,subprocess,json
def sample(root,mask=3):
 src=(Path.cwd()/'tests/animation.py').read_text()
 def part(a,b):return src[src.index(a):src.index(b,src.index(a))]
 code=src[:src.index('for outfit in range(3):')]+part('rig=json.loads','worst=0')+part('ids=[15,18,21,23,25,27,29,32','def check_straps')+part('wire,player_xf,draw_matrix=','def wire_sample')+part('curve=0x2fa000','for slope in (-.43')+part('def body(i,p=None):','for slope in (-.65')
 import textwrap
 code+=textwrap.dedent(part('   def measure():','   pts=measure()'))
 code+=part('locations=[','wd(addr(\'motion_flags\'),23)') .replace('0,356','0,280').replace('0,303','0,280')
 setup=part("hybrid=addr('mm_hybrid_pose')"," return result")
 setup=setup.replace('lengths[2]-40+3*n','lengths[2]-108+3*n').replace('lengths[2]+(15 if i==0 else -15)','distance+(15 if i==0 else -15)').replace('28 if i==raised else 8','8')
 code+=setup+"""
 return result
state.update(aim=0,shot=0,size=1,lift=0)
for n in range(73):
 pts=sourceframe(n,3,1,300)
 if n>=9:
  print('step',json.dumps(pts))
"""
 code=code.replace('sourceframe(n,3,1,300)',f'sourceframe(n,{mask},1,300)')
 env=os.environ.copy()
 env['PYTHONPATH']=str(root/'tests')+os.pathsep+env.get('PYTHONPATH','')
 run=subprocess.run([sys.executable,'-c',code],cwd=root,env=env,capture_output=True,text=True)
 if run.returncode:raise RuntimeError(run.stderr)
 return [json.loads(line[5:]) for line in run.stdout.splitlines() if line.startswith('step ')]
import math
before=sample(Path(sys.argv[1]).resolve())
after=sample(Path.cwd(),23)
assert before==sample(Path.cwd(),3)
assert after==sample(Path(sys.argv[2]).resolve())
print("PASS Experimental 1 and 2 reproduce both released boot trajectories exactly")
assert len(before)==len(after)==64
for label,seq in [('0.155.1',before),('0.155.2',after)]:
 heights=[[p[2]-280 for p in pair] for pair in seq]
 peaks=list(map(max,zip(*heights)))
 slip=max(min(math.dist(i,j) for i,j in zip(a,b)) for a,b in zip(seq,seq[1:]))
 print(label,'boot lift',peaks,'maximum support slip',slip)
 if seq is before:
  assert max(peaks)<.01 and slip>2.9
 else:
  assert min(peaks)>14.99 and slip<.01 and all(abs(min(h))<.01 for h in heights)
  for n in (28,56):
   h=heights[n-9:]
   foot=0 if h[7][0]>h[7][1] else 1
   assert h[0][foot]<.01 and h[4][foot]>5 and h[7][foot]>10
   assert seq[n-9+7][foot][0]-seq[n-9][foot][0]>30
print('PASS both boots alternate even when the source ankles remain at the same height')
