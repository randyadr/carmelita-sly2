"""Build a standard Win32 resource directory with original icons and version data."""
from pathlib import Path
from struct import pack,pack_into,unpack_from

def pad(data):
 return data+b'\0'*(-len(data)%4)
def wide(text):
 return (text+'\0').encode('utf-16le')
def block(key,value=b'',text=True,children=()):
 raw=pad(pack('<HHH',0,len(value)//(2 if text else 1),int(text))+wide(key))+value
 for child in children:raw=pad(raw)+child
 return pack('<H',len(raw))+raw[2:]
def version():
 v=(155,5<<16)
 fixed=pack('<13I',0xFEEF04BD,0x10000,*v,*v,0x3f,0,0x40004,1,0,0,0)
 fields=dict(CompanyName='Randyadr',FileDescription='Carmelita for Sly 2',FileVersion='0.155.5',
             InternalName='Carmelita',OriginalFilename='Carmelita.exe',
             ProductName='Carmelita for Sly 2',ProductVersion='0.155.5')
 table=block('040904B0',children=[block(k,wide(v)) for k,v in fields.items()])
 lang=block('Translation',pack('<HH',0x409,1200),False)
 return block('VS_VERSION_INFO',fixed,False,[block('StringFileInfo',children=[table]),block('VarFileInfo',children=[lang])])
def resources():
 data=Path('icons.bin').read_bytes() if Path('icons.bin').is_file() else None
 def extract(off):
  pos,n=unpack_from('<II',data,off)
  pos-=0x2f000
  assert 0<pos and pos+n<=len(data)
  return data[pos:pos+n]
 tree={16:{1:{0x409:version()}}}
 if data is not None:
  tree[3]={k+1:{0x409:extract(0x88+k*40)} for k in range(8)}
  tree[14]={1:{0x409:extract(0x1e0)}}
 buf=bytearray()
 blobs=[]
 def emit(items):
  at=len(buf)
  buf.extend(pack('<IIHHHH',0,0,0,0,0,len(items))+bytes(8*len(items)))
  for index,(key,value) in enumerate(sorted(items.items())):
   if isinstance(value,dict):
    dest=emit(value)|0x80000000
   else:
    dest=len(buf);blobs.append((dest,value));buf.extend(bytes(16))
   pack_into('<II',buf,at+16+index*8,key,dest)
  return at
 emit(tree)
 refs=[]
 for dest,value in blobs:
  refs.append((dest,len(buf)))
  pack_into('<I',buf,dest+4,len(value));buf.extend(pad(value))
 Path('build/resources.bin').write_bytes(buf)
 prev=0
 asm='.section .rsrc,"dr"\niconbase:\n'
 for off,rva in sorted(refs):
  asm+=f'.incbin "build/resources.bin", {prev}, {off-prev}\n.rva iconbase + {rva}\n'
  prev=off+4
 return asm+f'.incbin "build/resources.bin", {prev}\n'
