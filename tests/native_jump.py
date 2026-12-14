#!/usr/bin/env python3
"""Execute the native PE ASEG ownership/loader and real target XF/animation path.

Allocation/libc, math, logging/debug, class metadata lookup and two world
registration callbacks are bridged. The live-object registry stays native. PloNew ownership-list insertion, real ASEG constructor,
CBinaryInputStream, all decoded track classes, native Apply/Update/Retract and
the genuine target XF hierarchy remain native x64. No Windows GPU is claimed.
"""
from pathlib import Path
import argparse, collections, hashlib, json, math, struct
import pefile
from unicorn import Uc, UC_ARCH_X86, UC_MODE_64, UC_HOOK_CODE, UC_HOOK_MEM_INVALID
from unicorn.x86_const import *

def symbol_file(p):
 return {w[-1]:int(w[0],16) for l in p.read_text().splitlines() if len(w:=l.split())==3}

def fbits(f):return struct.unpack('<I',struct.pack('<f',f))[0]

class Machine:
 def __init__(self,exe,symbols,rigfile,targetfile,payload=None,base=0x140000000):
  self.base=base;self.s=symbols;self.rig={"rig_end":15+targetfile.stat().st_size,"xfs":[]}
  p=pefile.PE(str(exe),fast_load=False)
  if base!=p.OPTIONAL_HEADER.ImageBase:p.relocate_image(base)
  b=p.get_memory_mapped_image();self.u=Uc(UC_ARCH_X86,UC_MODE_64)
  self.u.mem_map(base,(max(len(b),p.OPTIONAL_HEADER.SizeOfImage)+4095)&~4095)
  self.u.mem_write(base,bytes(b))
  if payload:
   bb=payload.read_bytes();self.u.mem_map(base+0x6000000,(len(bb)+4095)&~4095);self.u.mem_write(base+0x6000000,bb)
  self.u.mem_map(0x800000,0x200000);self.u.mem_map(0x10000000,0x2000000)
  self.heap=0x10000000;self.live={};self.freed=[];self.calls=collections.Counter();self.boundary_calls=collections.Counter()
  self.trace=collections.deque(maxlen=24);self.events=[]
  self.stop=0x800000;self.u.mem_write(self.stop,b'\xcc')
  self.cls=self.alloc(0x100);self.wi(self.cls,0x6d);self.wq(self.cls+0x30,base+0x61e180)
  self.foxcls=self.alloc(0x100);self.wi(self.foxcls,0x3f)
  self.boundaries={0x91e560:'new',0x91e520:'delete',0x91e510:'delete',
    0x7c4df8:'memset',0x7c4de8:'memcpy',0x7c4df0:'memmove',0x7c4d98:'getenv',0x7c8270:'log',
    0x91ea20:'guard',0x91eb60:'guard',0xfe260:'class',0xfdbc0:'class_orig',
    0xfe280:'derived',0x43d0:'onadd',0x4b10:'register',0x7c2f20:'sin',0x7c2fa0:'cos',
    0x7c2ff0:'atan2',0x7c3020:'asin',0x7c3050:'acos',0x7c3bb0:'sqrt',0x7c52b0:'dummy'}
  self.u.hook_add(UC_HOOK_CODE,self.hook);self.u.hook_add(UC_HOOK_MEM_INVALID,self.badmem)
  self.wb(base+0x947040,1);self.liveset=self.alloc(0x40);self.wq(self.liveset,self.liveset+0x30);self.wq(self.liveset+8,1);self.wf(self.liveset+0x20,1.0);self.wq(base+0x948e00,self.liveset)
  for r in (0x1405a50,0x1405a40):self.wb(base+r,1)
  self.wq(self.rq(base+0xb23ff0),base+0x61d060)
  self.clock=self.rq(base+0xb23b30);self.wf(self.clock,10);self.wf(self.clock+4,1/120)
  # Every native list has spare capacity so first creation traverses actual
  # append/insertion without depending on unrelated actor/world initializers.
  self.world=self.alloc(0x1800);self.wi(self.world,80)
  self.wq(self.world+0x1350,self.alloc(0x240))  # Empty current task: native GSuck returns zero.
  for off in (0x1550,0x1588):
   self.wq(self.world+off,self.world+off+0x30);self.wq(self.world+off+8,1);self.wf(self.world+off+0x20,1.0)
  self.wq(base+self.s['world_ptr'],self.world)
  self.vector(self.world+0x28,0x200)
  self.vector(self.world+0x40+0x6d*24,0x200)
  self.vector(self.world+0x12e8,0x200)
  self.root=self.call(0x303020)
  self.wq(self.root+8,self.foxcls);self.wi(self.root+0x40,12712)
  self.wb(self.root+0x92,1);self.wb(self.root+0xa0,0)
  allp=self.rq(self.world+0x28);self.wq(allp,self.root);self.wq(self.world+0x30,allp+8)
  self.vector(self.root+0x208,0x200)
  raw=targetfile.read_bytes()
  if len(raw)==self.rig['rig_end']-15:raw=bytes(15)+raw
  self.buf=self.alloc(len(raw));self.u.mem_write(self.buf,raw)
  self.bis=self.alloc(64);self.call(0xc2a20,(self.bis,));self.call(0xc2b40,(self.bis,len(raw)-15,self.buf+15))
  self.call(0x5d400,(self.root,self.bis))
  assert self.rq(self.bis+0x18)==self.rig['rig_end']-15
  self.call(0xc5010,(self.bis,));self.call(0x757490,(self.root,))
  a=self.rq(self.root+0x110);self.xfs=[self.rq(a+i*8) for i in range(105)]
  for i,q in enumerate(self.rig['xfs']):
   assert self.ri(self.xfs[i]+0xe0)==q['kind'] and self.ri(self.xfs[i]+0xe4)==q['tag']
  self.initial_controllers=[self.rq(x+0x128) for x in self.xfs]
  self.baseline=set(self.live)
 def alloc(self,n):
  assert 0<n<0x2000000
  p=(self.heap+15)&~15;self.heap=p+n+16;assert self.heap<0x12000000
  self.u.mem_write(p,bytes(n)+b'G'*16);self.live[p]=n;return p
 def b(self,p,n):return bytes(self.u.mem_read(p,n))
 def rq(self,p):return struct.unpack('<Q',self.b(p,8))[0]
 def ri(self,p):return struct.unpack('<i',self.b(p,4))[0]
 def rf(self,p):return struct.unpack('<f',self.b(p,4))[0]
 def wq(self,p,n):self.u.mem_write(p,struct.pack('<Q',n))
 def wi(self,p,n):self.u.mem_write(p,struct.pack('<I',n&0xffffffff))
 def wf(self,p,n):self.u.mem_write(p,struct.pack('<f',n))
 def wb(self,p,n):self.u.mem_write(p,bytes([n]))
 def vector(self,p,capacity):
  a=self.alloc(capacity);self.wq(p,a);self.wq(p+8,a);self.wq(p+16,a+capacity)
 def ret(self,value=0,fp=None):
  self.u.reg_write(UC_X86_REG_RAX,value)
  if fp is not None:self.u.reg_write(UC_X86_REG_XMM0,fbits(fp))
  sp=self.u.reg_read(UC_X86_REG_RSP);self.u.reg_write(UC_X86_REG_RIP,self.rq(sp));self.u.reg_write(UC_X86_REG_RSP,sp+8)
 def badmem(self,u,access,addr,size,value,_):raise AssertionError('unmapped %x at RVA%x'%(addr,u.reg_read(UC_X86_REG_RIP)-self.base))
 def hook(self,u,pc,n,_):
  r=pc-self.base;self.calls[r]+=1;self.trace.append(hex(r))
  if r==0x90680:self.events.append(self.ri(u.reg_read(UC_X86_REG_RDX)+4))
  if r not in self.boundaries:return
  k=self.boundaries[r];self.boundary_calls[k]+=1
  a,b,c,d=(u.reg_read(q) for q in (UC_X86_REG_RCX,UC_X86_REG_RDX,UC_X86_REG_R8,UC_X86_REG_R9))
  if k=='new':self.ret(self.alloc(a));return
  if k=='delete':
   if a:
    assert a in self.live,('invalid/doublefree',hex(a),hex(r))
    size=self.live.pop(a);assert self.b(a+size,16)==b'G'*16;self.freed.append(size)
    self.u.mem_write(a,b'\xdd'*size)
   self.ret();return
  if k in ('memcpy','memmove'):self.u.mem_write(a,self.b(b,c));self.ret(a);return
  if k=='memset':self.u.mem_write(a,bytes([b&255])*c);self.ret(a);return
  if k=='class':assert a==0x6d;self.ret(self.cls);return
  if k=='derived':self.ret(int(a==b or (b==0x30 and a in (0x30,0x35,0x3f))));return
  if k in ('sin','cos','sqrt','acos','asin','atan2'):
   x=struct.unpack('<f',struct.pack('<I',u.reg_read(UC_X86_REG_XMM0)&0xffffffff))[0]
   y=struct.unpack('<f',struct.pack('<I',u.reg_read(UC_X86_REG_XMM1)&0xffffffff))[0]
   self.ret(fp=getattr(math,k)(x,y) if k=='atan2' else getattr(math,k)(x));return
  self.ret()
 def call(self,rva,args=(),floats=None):
  sp=0x9ff008;self.u.mem_write(sp,struct.pack('<Q',self.stop)+bytes(128));self.u.reg_write(UC_X86_REG_RSP,sp)
  nv=(UC_X86_REG_RBX,UC_X86_REG_RBP,UC_X86_REG_RDI,UC_X86_REG_RSI,UC_X86_REG_R12,UC_X86_REG_R13,UC_X86_REG_R14,UC_X86_REG_R15)
  xn=(UC_X86_REG_XMM6,UC_X86_REG_XMM7,UC_X86_REG_XMM8,UC_X86_REG_XMM9,UC_X86_REG_XMM10,UC_X86_REG_XMM11,UC_X86_REG_XMM12,UC_X86_REG_XMM13,UC_X86_REG_XMM14,UC_X86_REG_XMM15)
  saved={r:0x11220000+r for r in nv};saved.update({r:0x0123456789abcdef9988776655443322+r for r in xn})
  for r,v in saved.items():self.u.reg_write(r,v)
  for r,v in zip((UC_X86_REG_RCX,UC_X86_REG_RDX,UC_X86_REG_R8,UC_X86_REG_R9),args):self.u.reg_write(r,v)
  for i,v in enumerate(args[4:]):self.wq(sp+40+i*8,v)
  if floats:
   for i,v in floats.items():self.u.reg_write(UC_X86_REG_XMM0+i,fbits(v))
  try:self.u.emu_start(self.base+rva,self.stop,count=10000000)
  except Exception as e:raise RuntimeError('%s; nativeRVA=%x; trace %s'%(e,self.u.reg_read(UC_X86_REG_RIP)-self.base,list(self.trace))) from e
  assert self.u.reg_read(UC_X86_REG_RIP)==self.stop,hex(self.u.reg_read(UC_X86_REG_RIP)-self.base)
  assert self.u.reg_read(UC_X86_REG_RSP)==sp+8
  assert rva<0 or all(self.u.reg_read(r)==v for r,v in saved.items()),'Nonvolatile ABI changed'
  return self.u.reg_read(UC_X86_REG_RAX)

import sys
base=int(sys.argv[1],0) if len(sys.argv)>1 else 0x140000000
def test(leap):
 m=Machine(Path('build/Carmelita-Game.exe'),symbol_file(Path('Source/police/build/symbols.txt')),None,Path('tests/carm.rig'),base=base)
 pup=m.base+m.s['native_pup']
 m.wq(pup+8,m.world);m.wq(pup+16,m.root)
 live=m.alloc(0x1800);m.wq(m.base+m.s['world_ptr'],live)
 # Internal SysV clip selector, Windows public call sites tested separately.
 m.u.mem_write(0x801000,b'\x57\x48\x89\xcf\x48\xb8'+struct.pack('<Q',m.base+m.s['jump_clip'])+b'\xff\xd0\x5f\xc3')
 select=lambda:m.call(0x801000-m.base,(leap,))
 clip=select()
 assert clip and m.rq(clip+16)==m.root and m.ri(clip+64)==(509696 if leap else 509812)
 assert m.rq(m.base+m.s['world_ptr'])==live
 channels=m.rq(clip+0x118)
 assert all(m.ri(channels+i*32)==12712 for i in range(39))
 before=set(m.live);assert select()==clip and before==set(m.live) and m.calls[0x8a330]==1
 m.wi(m.xfs[23]+0xe4,312);assert not select();m.wi(m.xfs[23]+0xe4,4258)
 print('PASS native rig, creation, loader, reuse, world scope and rig rejection',m.ri(clip+64))
 m.wq(m.base+m.s['world_ptr'],m.world)
 slots=m.alloc(16)
 m.call(0x1dd0,(slots,slots+8,m.root,clip,fbits(0),fbits(1.0),1,0,0xffffffffffffffff,4,0))
 anim=m.rq(slots);assert anim and m.rq(anim+0x10)==clip and abs(m.rf(anim+0x4c)-1.0)<1e-6
 m.call(0x8cc50,(anim,),{1:10.08})
 modes=[struct.unpack('<h',m.b(x+0x130,2))[0] for x in m.xfs]
 controllers=[];c=m.rq(anim+0x28)
 while c:controllers.append(c);c=m.rq(c+0x50)
 assert len(controllers)==39
 assert all(m.rf(m.rq(c+0x18)+0x138)==struct.unpack('<f',struct.pack('<f',10.08))[0] for c in controllers if struct.unpack('<h',m.b(m.rq(c+0x18)+0x130,2))[0]==9)
 poses=[]
 for i in range(1,87 if leap else 26):
  t=10+i/60;m.wf(m.clock,t);m.wf(m.clock+4,1/60)
  m.call(0x91870)
  m.call(0x7536f0,(m.root,),{1:t,2:1/60})
  pose=[]
  for j in (3,18,23,35,94,97):
   mat=struct.unpack('<16f',m.b(m.xfs[j]+0x40,64));assert all(math.isfinite(v) for v in mat)
   pose.append(list(mat))
  poses.append({'wall_time':i/60,'time':m.rf(anim+0x20),'retracted':bool(m.b(anim+0x80,1)[0]),'matrices':pose})
 assert not m.calls[0x8d910], 'Native continuous playback must never seek/reverse'
 assert m.calls[0x8d910]==0
 assert poses[-1]['time']>poses[0]['time']
 spread=max(max(p['matrices'][k][14] for p in poses[7:])-min(p['matrices'][k][14] for p in poses[7:]) for k in range(6))
 if not leap:assert poses[0]["matrices"][0][14]-poses[8]["matrices"][0][14]>50
 assert spread>5 if leap else spread<0.1,spread
 print('PASS native playback',len(poses),'steps, 39 controllers, peak joint Z range',spread)
for n in (0,1):test(n)
