"""Read back the model, part table and texture directly from both game files."""
from pathlib import Path
import struct,sys,math,zlib
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from pe_patch import fo
from cell import mesh, PARTS
def read(path):
 data=Path(path).read_bytes()
 result=[]
 for i,(rva,n,_) in enumerate(PARTS):
  addr,count,mat=struct.unpack_from('<Qii',data,fo(data,0xed6a60+16*i))
  assert addr==0x140000000+rva and count==n
  pos=fo(data,rva)
  result+=list(struct.iter_unpack('<8f',data[pos:pos+n*32]))
 return data,result
def bounds(points):
 return [(min(col),max(col)) for col in list(zip(*points))[:3]]
before,original=read(sys.argv[1])
after,current=read('build/Carmelita-Game.exe')
print('Native pickup bounds',bounds(original))
print('Replacement bounds',bounds(current))
for ab,cd in zip(bounds(original),bounds(current)):
 assert all(a==b for a,b in zip(ab,cd))
for p,q in zip(current,mesh(),strict=True):
 assert all(abs(a-b)<.00001 for a,b in zip(p,q))
 assert abs(math.hypot(*p[3:6])-1)<.0001 and all(0<=f<=1 for f in p[6:])
for i in range(0,len(current),3):
 a,b,c=current[i:i+3]
 u=[y-x for x,y in zip(a,b)];v=[y-x for x,y in zip(a,c)]
 cross=[u[(k+1)%3]*v[(k+2)%3]-u[(k+2)%3]*v[(k+1)%3] for k in range(3)]
 assert sum(x*y for x,y in zip(cross,a[3:6]))>0
assert [struct.unpack_from('<i',after,fo(after,0xed6a6c+16*i))[0] for i in range(4)]==[0,1,1,1]
png=Path('Source/cell/cell.png').read_bytes()
assert after[fo(after,0xdb3520):fo(after,0xdb3520)+len(png)]==png
offset=8;raw=b''
while offset<len(png):
 length,tag=struct.unpack_from('>I4s',png,offset);end=offset+8+length
 assert zlib.crc32(png[offset+4:end])==struct.unpack_from('>I',png,end)[0]
 if tag==b'IDAT':raw+=png[offset+8:end]
 offset=end+4
assert tag==b'IEND' and len(zlib.decompress(raw))==1024*(1+1536*3)
assert before[fo(before,0x468d90):fo(before,0x46a585)]==after[fo(after,0x468d90):fo(after,0x46a585)]
print('PASS 372 triangles, winding, normals, texture integrity, four material slots, pickup bounds and native model setup')
