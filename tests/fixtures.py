"""Synthetic PE export tables only. No executable code in these fixtures."""
from pathlib import Path
import re,struct,json
def runtime_images():
 src=Path('launcher/imports.h').read_text()
 result={}
 for lib,number,count in re.findall(r'{L"(.+?)",symbols(\d+),(\d+),',src):
  names=json.loads('['+src.split('symbols'+number+'[]={')[1].split('};')[0].strip().rstrip(',')+']')
  n=len(names)
  assert names==sorted(names) and n==int(count)
  b=bytearray(65536)
  def put(off,fmt,*values):struct.pack_into('<'+fmt,b,off,*values)
  put(0,'H',0x5a4d)
  put(60,'I',128)
  put(128,'IHH',0x4550,0x8664,1)
  put(148,'HHH',240,0x2022,0x20b)
  put(152+56,'I',0x11000)
  put(152+108,'III',16,4096,2048)
  put(392+8,'IIII',65024,4096,65024,512)
  def rva(offset):return offset+4096-512
  put(512+20,'IIIII',n,n,rva(600),rva(600+4*n),rva(600+8*n))
  pos=600+10*n
  for i,name in enumerate(names):
   put(600+4*i,'I',0x10000)
   put(600+4*n+4*i,'I',rva(pos))
   put(600+8*n+2*i,'H',i)
   raw=name.encode()+b'\0'
   b[pos:pos+len(raw)]=raw
   pos+=len(raw)
  assert pos<65536
  result[lib]=bytes(b)
 assert len(result)==10
 return result
