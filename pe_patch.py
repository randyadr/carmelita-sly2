"""Exact-image PE helpers for the Long Flow release. No mutations on import."""
import hashlib,struct

def sha(b):return hashlib.sha256(b).hexdigest()
def u16(b,i):return struct.unpack_from('<H',b,i)[0]
def u32(b,i):return struct.unpack_from('<I',b,i)[0]
def w32(b,i,v):struct.pack_into('<I',b,i,v)
def align(x,a):return (x+a-1)//a*a
def info(b):
    p=u32(b,60)
    if b[:2]!=b'MZ' or b[p:p+4]!=b'PE\0\0' or u16(b,p+4)!=0x8664:raise ValueError('Not an x64 PE image')
    o=p+24
    return p,o,o+u16(b,p+20),u16(b,p+6)
def fo(b,r):
    p,o,s,n=info(b)
    for j in range(n):
        vs,va,sz,raw=struct.unpack_from('<IIII',b,s+40*j+8)
        if va<=r<va+min(vs,sz):return raw+r-va
    raise ValueError(f'RVA {r:#x} is not file-backed')
def rel(site,dest,op=0xe8):
    d=dest-site-5
    if not -(1<<31)<=d<(1<<31):raise ValueError('Relative branch out of range')
    return bytes([op])+struct.pack('<i',d)
def symbols(path):
    return {p[-1]:int(p[0],16) for l in open(path) if len(p:=l.split())==3}
def checksum(b):
    _,o,_,_=info(b);w32(b,o+64,0)
    if len(b)%2:raise ValueError('Expected aligned image')
    v=sum(memoryview(b).cast('H'))
    for _ in range(3):v=(v&65535)+(v>>16)
    w32(b,o+64,v+len(b))
def append_payload(b,payload,start):
    p,o,s,n=info(b);last=s+40*(n-1)
    if n!=28 or b[last:last+8]!=b'.cmstate':raise ValueError('Unexpected final section')
    vs,va,rs,raw=struct.unpack_from('<IIII',b,last+8)
    if raw+rs!=len(b) or u32(b,o+56)!=start or va+align(vs,u32(b,o+32))!=start:raise ValueError('Image layout changed')
    if u32(b,last+36)&0xe0000000!=0xe0000000:raise ValueError('Payload section permissions changed')
    off=raw+start-va
    if off<len(b):raise ValueError('Payload overlaps base image')
    b.extend(bytes(off-len(b)));b.extend(payload)
    newvs=len(b)-raw;newrs=align(newvs,u32(b,o+36));b.extend(bytes(raw+newrs-len(b)))
    edits=[]
    for i,value in [(o+8,u32(b,o+8)+newrs-rs),(last+8,newvs),(last+16,newrs),(o+56,va+align(newvs,u32(b,o+32)))]:
        w32(b,i,value);edits.append((i,i+4))
    checksum(b);edits.append((o+64,o+68))
    if b[fo(b,start):fo(b,start)+len(payload)]!=payload:raise AssertionError('Payload verification failed')
    return edits
def check_preserved(original,b,edits):
    original,b=memoryview(original),memoryview(b)
    end=0
    for a,z in sorted(edits):
        if a<end:raise ValueError('Overlapping patch ranges')
        if original[end:a]!=b[end:a]:raise AssertionError(f'Unexpected modification before {a:#x}')
        end=z
    if original[end:]!=b[end:len(original)]:raise AssertionError('Unexpected base-image modification')
