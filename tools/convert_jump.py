"""Run with the Sly 3 world 003/087 carmelita and original Sly 2 Prologue Objects.bin."""
from pathlib import Path
from native_tracks import decode_sly3,encode_sly2,validate,f32
from parse_rigs import parse
import sys,struct,hashlib,json
dest=Path(__file__).resolve().parents[1]/'Source/police'
donor,original=[Path(p).read_bytes() for p in sys.argv[1:]]
src=parse(donor,game=3)['xfs']
dst=parse(original,game=2)['xfs']
assert (len(src),len(dst))==(114,105)
# Sly 3 states 18 and 8 use slots 25 and 24 respectively.
# Keep movement on the Sly 2 actor. Ignore visibility, expressions,
# costume-specific ear/hair transforms and foreign scripts and sound IDs.
bind={9:95,11:97,104:89,12:93,13:94,106:91,14:3,16:5,19:8,
      24:13,26:15,27:16,29:18,30:19,32:21,34:23,36:25,38:27,40:29,
      41:30,43:32,45:35,47:37,48:38,49:39,50:40,52:42,57:46,59:48,62:50,
      88:73,90:75,91:76,93:78,94:79,96:81,97:82,99:84,100:85}
assert len(set(bind.values()))==len(bind)
meta=[]
blob=b''
for kind,clip,at,frames in [('hold',8812,211408,30),('jump',696,329976,90)]:
 cid,oid,frame,length=struct.unpack_from('<hihi',donor,at)
 assert (cid,oid,frame)==(130,clip,-1)
 source=donor[at+12:at+12+length]
 d=decode_sly3(source)
 assert d['duration_frames']==frames
 out=[]
 for c in d['channels']:
  i=c['sub']
  if c['flags']&1 or i not in bind:continue
  j=bind[i]
  assert c['oid']==28 and src[i]['kind']==dst[j]['kind'] and c['flags']==0
  # Body and foot targets in Sly 3 inherit an additional offset from XF8.
  if i in (9,12,14):
   assert src[i]['parent']==8 and dst[j]['parent']==2
   for k in c['position'].get('keys',[c['position']]):
    for a in range(3):
     dx=src[8]['mat'][a][3]
     assert abs(src[i]['mat'][a][3]+dx-dst[j]['mat'][a][3])<.001
     v=k.get('value',k.get('constant'));v[a]=f32(v[a]+dx)
  c.update(oid=12712,sub=j)
  out.append(c)
 d['channels']=out
 assert len(out)==len(bind)
 data=encode_sly2(d)
 metrics=validate(d,data)
 meta.append(dict(name=kind,oid=clip,frames=frames,offset=len(blob),source_hash=hashlib.sha256(source).hexdigest(),**metrics))
 blob+=data
print(json.dumps(meta,indent=2))
(dest/'highjump.bin').write_bytes(blob)
(dest/'highjump.h').write_text('#define HOLD_BYTES %d\n#define LEAP_BYTES %d\n#define JUMP_CHANNELS %d\n'%(meta[1]['offset'],len(blob)-meta[1]['offset'],len(bind)))
