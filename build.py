"""Cross-compile the launcher on Debian with GCC, LLVM 19 and GNU binutils."""
from pathlib import Path
import subprocess as sp, ctypes as ct, re,struct
P=ct.c_void_p
S=ct.c_char_p
I=ct.c_int
lib=ct.CDLL("libLLVM-19.so")
def api(name,ret,*args):
 f=getattr(lib,"LLVM"+name)
 f.restype=ret
 f.argtypes=args
 return f
for key in ("TargetInfo","Target","TargetMC","AsmParser","AsmPrinter"):
 api("InitializeX86"+key,None)()
triple=b"x86_64-pc-windows-msvc"
target=P(); err=S()
assert not api("GetTargetFromTriple",I,S,P,P)(triple,ct.byref(target),ct.byref(err)),err.value
machine=api("CreateTargetMachine",P,P,S,S,S,I,I,I)(target,triple,b"generic",b"",2,0,0)
def assemble(asm,out):
 mod=api("ModuleCreateWithName",P,S)(b"launcher")
 api("SetTarget",None,P,S)(mod,triple)
 raw=asm.encode()
 api("SetModuleInlineAsm2",None,P,S,ct.c_size_t)(mod,raw,len(raw))
 assert not api("TargetMachineEmitToFile",I,P,P,S,I,P)(machine,mod,str(out).encode(),1,ct.byref(err)),err.value
 api("DisposeModule",None,P)(mod)
def run(*args): sp.run(args,check=True)
b=Path('build')
b.mkdir(exist_ok=True)
libs=[]
for f in sorted(Path('launcher').glob('*.def')):
 names=f.read_text().split('EXPORTS')[1].split()
 # Build standard import libraries from the Win32 export declarations.
 assemble('.text\n'+''.join(f'.globl {n}\n{n}: ret\n' for n in names),b/'exports.obj')
 dest=b/(f.stem+'.a')
 run('ld','-mi386pep','--no-insert-timestamp','-shared','--out-implib',dest,'-o',b/'exports.dll',f,b/'exports.obj')
 (b/'exports.dll').unlink()
 libs.append(dest)
run('gcc','-S','-std=c11','-fshort-wchar','-mabi=ms','-mno-red-zone','-ffreestanding','-fno-stack-protector','-fno-builtin','-fno-asynchronous-unwind-tables','-fno-merge-constants','-fPIE','-Os','-D__declspec(x)=','launcher/launch.c','-o',b/'tmp.s')
asm=(b/'tmp.s').read_text()
asm=re.sub(r'^\s*\.(?:local|type|file|ident|size|section\s+\.note)\b.*','',asm,flags=re.M)
asm=re.sub(r'\.section\s+\.(?:rodata|data.rel.ro.local).*','.section .rdata,"dr"',asm)
asm=re.sub(r'\.comm\s+([^,]+),(\d+),(\d+)',r'.bss\n.balign \3\n\1: .zero \2',asm)
asm=asm.replace('@PLT','').replace('.string\t','.asciz\t').replace('.align\t','.balign\t')
(b/'win.s').write_text(asm)
assemble(asm,b/'launch.obj')
from version_info import resources
assemble(resources(),b/'icons.obj')
run('ld','-mi386pep','-s','--subsystem','windows:6.0','--major-os-version','6','--minor-os-version','0','--no-insert-timestamp','--dynamicbase','--high-entropy-va','--nxcompat','-e','mainCRTStartup','-o',b/'Carmelita.exe',b/'launch.obj',b/'icons.obj',*libs)
