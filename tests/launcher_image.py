"""Exercise the compiled Win64 entry point against a simulated SafeHouse.
Win32 calls are fixtures. The separate host test reads the real payload."""
import re,struct,hashlib,sys,zipfile
from fixtures import runtime_images
from pathlib import Path
import pefile
from unicorn import *
from unicorn.x86_const import *
pe=pefile.PE('build/Carmelita.exe')
assert pe.verify_checksum()
ident=dict(re.findall(r'\{L"([^"]+)","([a-f0-9]{64})"',Path('launcher/identity.h').read_text()))
root=r'V:\PC Ports\SafeHouse-Launcher-Windows-x86_64-Portable'
folder=root+'\\bin'
game=folder+'\\Carmelita-Game.exe'
data=root+'\\data\\installations\\sly2'
def run(portable,base,alt=None,errors=(),label='known files',launch=folder):
 pe=pefile.PE('build/Carmelita.exe')
 alt=alt or {}
 mapped=set()
 u=Uc(UC_ARCH_X86,UC_MODE_64)
 if base!=pe.OPTIONAL_HEADER.ImageBase:pe.relocate_image(base)
 u.mem_map(base,pe.OPTIONAL_HEADER.SizeOfImage);u.mem_write(base,pe.get_memory_mapped_image())
 u.mem_map(0x100000,0x200000)
 view=0x4000000
 u.mem_map(view,0x1000000)
 def wq(p,n):u.mem_write(p,struct.pack('<Q',n))
 def wd(p,n):u.mem_write(p,struct.pack('<I',n))
 def rq(p):return struct.unpack('<Q',u.mem_read(p,8))[0]
 def ws(p,s):u.mem_write(p,(s+'\0').encode('utf-16le'));return len(s)
 def wide(p):
  v=bytes(u.mem_read(p,2048));end=0
  while v[end:end+2]!=b'\0\0':end+=2
  return v[:end].decode('utf-16le')
 imports={};api=0x100000
 for dll in pe.DIRECTORY_ENTRY_IMPORT:
  for sym in dll.imports:
   imports[api]=sym.name.decode()
   wq(base+sym.address-pe.OPTIONAL_HEADER.ImageBase,api);api+=16
 profile=root+r'\data\user\sly2' if portable else root
 marker=folder+r'\Sly2-Release.exe'
 assert 'Sly2-Release.exe' not in ident and 'Sly2-Official-Carmelita.exe' in ident
 dirs={root,folder,data,profile,launch}
 files={marker}|{folder+'\\'+n for n in ident}|{data+'\\extraction_manifest.json'}
 st=dict(last=0,started=0,ended=False)
 config={};verified=set()
 def service(uc,address,size,ctx):
  f=imports[address];get=u.reg_read
  a,c,n,v=[get(reg) for reg in (UC_X86_REG_RCX,UC_X86_REG_RDX,UC_X86_REG_R8,UC_X86_REG_R9)]
  sp=get(UC_X86_REG_RSP)
  arg=lambda i:rq(sp+i*8)
  result=1
  if f=='GetModuleFileNameW':result=ws(c,launch+'\\Carmelita.exe')
  elif f=='GetFileAttributesW':
   p=wide(a);result=16 if p in dirs else 0 if p in files else 0xffffffff
   st['last']=2 if result==0xffffffff else 0
  elif f=='GetLastError':result=st['last']
  elif f=='GetEnvironmentVariableW':result=ws(c,'')
  elif f=='GetPrivateProfileStringW':result=ws(v,'')
  elif f=='WritePrivateProfileStringW':config[wide(c)]=wide(n)
  elif f=='GetAsyncKeyState':result=0
  elif f=='CreateFileW':
   path=wide(a)
   assert path!=marker,'Stock EXE opened for content verification'
   if path in files:st['input']=path.split('\\')[-1]
   else:assert path in ('NUL',folder+r'\Carmelita_LastLaunch.log')
   result=77
  elif f=='ReadFile':wd(v,0)
  elif f.startswith('BCrypt'):
   if f=='BCryptOpenAlgorithmProvider':wq(a,11)
   if f=='BCryptCreateHash':wq(c,12)
   if f=='BCryptFinishHash':
    name=st['input']
    verified.add(name)
    digest=bytes.fromhex(ident[name])
    if name in alt:
     check=hashlib.sha256(alt[name]).digest()
     assert digest!=check
     digest=check
    u.mem_write(c,digest)
   result=0
  elif f=='GetFileSizeEx':
   assert a==77
   wq(c,len(alt[st['input']]))
  elif f=='CreateFileMappingW':
   assert a==77 and c==0 and n==2 and v==0 and arg(5)==0 and arg(6)==0
   result=221
  elif f=='MapViewOfFile':
   assert a==221 and c==4 and n==v==arg(5)==0 and not st.get('mapped')
   datafile=alt[st['input']]
   mapped.add(st['input'])
   st['mapped']=True
   u.mem_write(view,datafile)
   result=view
  elif f=='UnmapViewOfFile':
   assert a==view and st['mapped']
   st['mapped']=False
  elif f=='CreateProcessW':
   assert not errors and not st.get('mapped')
   assert verified==set(ident)
   assert wide(a)==game and wide(arg(8))==folder
   expected=' '.join('"'+p+'"' for p in [game,'--data-dir',data,'--user-dir',profile])
   assert wide(c)==expected,(wide(c),expected)
   assert config['User']==profile and config['SafeHouseRoot']==root
   st['started']+=1;wq(arg(10),101);wq(arg(10)+8,102)
  elif f=='WaitForSingleObject':result=0
  elif f=='GetExitCodeProcess':wd(c,0)
  elif f=='ExitProcess':
   assert verified==set(ident)
   assert mapped==set(alt) and not st.get('mapped')
   if errors:assert a==1 and st['started']==0 and st.get('dialog') and not config
   else:assert a==0 and st['started']==1
   st['ended']=True;uc.emu_stop();return
  elif f=='MessageBoxW':
   msg=wide(c)
   assert errors and all(t in msg for t in errors) and not st.get('dialog'),msg
   st['dialog']=msg
  elif f in ('CoInitializeEx','CoUninitialize','CloseHandle'):pass
  else:raise AssertionError('Unexpected API '+f)
  u.reg_write(UC_X86_REG_RAX,result);u.reg_write(UC_X86_REG_RSP,sp+8);u.reg_write(UC_X86_REG_RIP,rq(sp))
 u.hook_add(UC_HOOK_CODE,service,begin=0x100000,end=api)
 u.reg_write(UC_X86_REG_RSP,0x2f0008)
 u.emu_start(base+pe.OPTIONAL_HEADER.AddressOfEntryPoint,0,count=30000000)
 assert st['ended']
 print('PASS',hex(base),label,'blocked in one dialog' if errors else 'no dialogs, expected game, profile and directory')
run(False,0x140000000)
run(True,0x180000000)
run(False,0x140000000,label="root launcher",launch=root)
run(True,0x180000000,label="legacy shortcut",launch=folder+r'\Carmelita-SFW')
images=runtime_images()
run(False,0x180000000,images,label='all ten alternate export tables')
sdl=images['SDL2.dll']
bad=sdl.replace(b'SDL_CreateWindow',b'SDL_CreateWindox')
run(False,0x140000000,{'SDL2.dll':bad,'libc++.dll':bytes(256)},('SDL2.dll','SDL_CreateWindow','libc++.dll','invalid'),'two runtime errors')
run(False,0x140000000,{'SDL2.dll':sdl[:132]+b'\x4c\x01'+sdl[134:]},('SDL2.dll','requires x64'),'wrong architecture')
run(False,0x140000000,{'SDL2.dll':sdl[:540]+b'\xff'*4+sdl[544:]},('SDL2.dll','invalid'),'bad export offset')
for file in sys.argv[1:]:
 path=Path(file)
 if path.suffix=='.whl':
  with zipfile.ZipFile(path) as z:
   raw=z.read(next(p for p in z.namelist() if p.lower().endswith('/sdl2.dll')))
 else:raw=path.read_bytes()
 print(path.name,hashlib.sha256(raw).hexdigest())
 run(False,0x180000000,{'SDL2.dll':raw},label='alternate Windows SDL2')
