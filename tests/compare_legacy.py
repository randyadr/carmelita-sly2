"""Compare the old executable with High Heels Ropewalk on in this build.
Run from the current build directory with the previous built directory
as argument. Each fixture runs with its own build's symbols and loader.
"""
from pathlib import Path
import hashlib,sys,subprocess,os,json
def collect(root):
 code=Path(root,'tests/animation.py').read_text()
 legacy="for heels in (1,0):" not in code
 key="  pts=measure()" if legacy else "   pts=measure()"
 assert code.count(key)==1
 indent=key.split('pts')[0]
 code=code[:code.index('matrix(player_xf+64,(0,0,280))',code.index(key))]
 code=code.replace("for heels in (1,0):","for heels in (1,):")
 code=code.replace(key,key+"\n"+indent+"""print('sample',json.dumps([*pts,*[body(j) for j in (89,90,91,92,94,97)]]))""")
 env=os.environ.copy()
 env['PYTHONPATH']=str(Path(root,'tests').resolve())+os.pathsep+env.get('PYTHONPATH','')
 r=subprocess.run([sys.executable,'-c',code],cwd=root,env=env,capture_output=True,text=True)
 if r.returncode:raise RuntimeError(r.stderr)
 return [json.loads(line[7:]) for line in r.stdout.splitlines() if line.startswith('sample ')]
old=collect(Path(sys.argv[1]).resolve())
new=collect(Path.cwd())
assert len(old)==len(new)==186
peak=max(abs(a-b) for f,g in zip(old,new) for v,w in zip(f,g) for a,b in zip(v,w))
print('Compared',len(new),'frames, two hips, knees, ankles and soles. Maximum coordinate difference',peak)
assert peak<.001
print('PASS 0.154.8 compared with High Heels Ropewalk ON across flat, uphill, downhill, stop and reversal')
# Exercise identical poses in the two binaries, including the upper body.
def upper(root):
 code=Path(root,'tests/balance_pose.py').read_text()
 code=code.replace("  assert cs<wire[0][2]*sign<heels[0][2]*sign<1","  print('capture',heels)")
 code=code.replace(" hold=arm_pose(3,index,0)"," wd(addr('motion_flags'),7);hold=arm_pose(3,index,0);print('capture',hold)")
 env=os.environ.copy()
 env['PYTHONPATH']=str(Path(root,'tests').resolve())+os.pathsep+env.get('PYTHONPATH','')
 r=subprocess.run([sys.executable,'-c',code],cwd=root,env=env,capture_output=True,text=True)
 if r.returncode:raise RuntimeError(r.stderr)
 return [line for line in r.stdout.splitlines() if line.startswith('capture ')]
a=upper(Path(sys.argv[1]).resolve())
b=upper(Path.cwd())
assert len(a)==20 and a==b
print('PASS identical High Heels upper body in 18 torso poses and both arm endpoint checks')
