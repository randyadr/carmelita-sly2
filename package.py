"""Package a SafeHouse root overlay using the verified standard input."""
from pathlib import Path
import hashlib,re,subprocess,sys,tempfile,zipfile
def sha(b):return hashlib.sha256(b).hexdigest()
source=Path(sys.argv[1])
assert sha(source.read_bytes())=='b3770deec0fba29b784ea95e74065512cd91d33822063b9c5f5f127b2513c7ca'
out=Path('Carmelita_Sly2_0.155.5_GameBanana_Randyadr.zip')
s=Path('build/bin')
s.mkdir(exist_ok=True,parents=True)
stem='bin/Carmelita-SFW/'
ident=dict(re.findall(r'\{L"([^"]+)","([a-f0-9]{64})"',Path('launcher/identity.h').read_text()))
mod=['Carmelita-Game.exe','Carmelita-SFW.edition','Carmelita_JobComplete.frames','Sly2-Official-Carmelita.exe']
files={'Carmelita.exe':Path('build/Carmelita.exe').read_bytes()}
with zipfile.ZipFile(source) as old:
 for n in mod:
  data=Path('build/Carmelita-Game.exe').read_bytes() if n==mod[0] else old.read(stem+n)
  assert sha(data)==ident[n] and ident[n].encode() in files['Carmelita.exe']
  files[n]=data
 guide=old.read(stem+'Docs/Controls_and_features.txt').decode('utf8').replace('\r','')
 guide=guide[guide.index('SKATEBOARD CONTROLS'):].replace('Select either board in F9.', 'Select a board under Easter Eggs in F9.').replace('The shake sounds and\nF9 Hover Pack settings from the prior update are included.', 'Find the\nJetpack settings under F9 > Easter Eggs.')
 guide=guide[:guide.index('Circle no longer triggers')]+'Hold Circle to crouch before the jump. Standard interactions and the\nexisting jump controls stay active. Patrol Kick remains removed.\n\n'+guide[guide.index("On foot, Carmelita uses"):]
 files['Carmelita_Readme.txt']=(Path('install.txt').read_text()+guide).replace('\n','\r\n').encode()
 notices=sorted(n for n in old.namelist() if n.startswith(stem+'Docs/') and not n.endswith('Controls_and_features.txt'))
 assert len(notices)==36
 combined=b'CARMELITA   /   CREDITS AND NOTICES\r\n\r\n'
 for n in notices:
  combined+=b'\r\n'+b'='*74+b'\r\n'+n[len(stem+'Docs/'):].encode()+b'\r\n'+b'='*74+b'\r\n\r\n'+old.read(n)+b'\r\n'
 assert all(old.read(n) in combined for n in notices)
 files['Carmelita_Credits_and_Notices.txt']=combined
for n,raw in files.items():(s/n).write_bytes(raw)
subprocess.run([sys.executable,'tests/run.py',s.resolve()],check=True)
launcher=files['Carmelita.exe']
entries={'Carmelita.exe':launcher,**{'bin/'+k:v for k,v in files.items()},
         'bin/Carmelita-SFW/Carmelita.exe':launcher}
with zipfile.ZipFile(out,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as z:
 for n,raw in entries.items():
  zi=zipfile.ZipInfo(n,(2026,12,13,0,0,0));zi.create_system=0;zi.external_attr=32
  z.writestr(zi,raw,compress_type=zipfile.ZIP_DEFLATED,compresslevel=6)
with zipfile.ZipFile(out) as z,tempfile.TemporaryDirectory() as tmp:
 assert z.testzip() is None and len(z.namelist())==9 and set(entries)==set(z.namelist())
 assert {n.split('/')[0] for n in entries}=={'Carmelita.exe','bin'}
 assert all(not n.lower().endswith(('.dll','.ini','.cmd','.bat','/sly2-release.exe')) for n in z.namelist())
 root=Path(tmp)/'PC Ports'/'SafeHouse ü 東京'
 existing={'bin/Sly2-Release.exe':b'existing game','bin/SDL2.dll':b'existing DLL','bin/Carmelita_Mod.ini':b'choices','bin/Carmelita-Launch.ini':b'paths','Carmelita-Profile/Saves/save.bin':b'progress','bin/Carmelita-SFW/Carmelita-Launch.ini':b'legacy'}
 for k,v in existing.items():
  p=root/k;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(v)
 for n in entries:(root/n).write_bytes(b'previous release')
 z.extractall(root)
 for k,v in existing.items():assert (root/k).read_bytes()==v
 for k,v in entries.items():assert (root/k).read_bytes()==v
 print('PASS root overlay, all three launcher paths, original notices, checksums and mock upgrade')
 print('Release SHA256',sha(out.read_bytes()))
