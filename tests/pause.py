"""Execute the installed pause portrait lifecycle, including original drawing.

The 1479 chin test stopped the original replacement immediately after its
prologue. This test instead executes portrait_begin/portrait_draw/the complete
original replacement and its small-portrait path/portrait_end in the final PE.
Only the GPU emission and external engine/environment services are stubbed.
Use --expect-missing to reproduce the missing large portrait on the 1479 PE.
"""
import argparse
import json
import math
import struct
from pathlib import Path

import pefile
from unicorn import Uc, UC_ARCH_X86, UC_MODE_64, UC_HOOK_CODE
from unicorn.x86_const import *


class NativePause:
    def __init__(self, pe, base):
        self.base = base
        self.u = Uc(UC_ARCH_X86, UC_MODE_64)
        image = pe.get_memory_mapped_image()
        self.u.mem_map(base, (max(len(image), pe.OPTIONAL_HEADER.SizeOfImage)+4095)&~4095)
        self.u.mem_write(base, bytes(image))
        self.u.mem_map(0x800000, 0x100000)
        self.next = 0x801000
        self.stack = 0x8ff000
        self.stop = 0x800000
        self.log = []
        self.carm = True
        for rva, code in ((0x129500,b'\x31\xc0\xc3'), (0x376d70,b'\xc3'),
                          (0x3cbc60,b'\xb8\x01\x00\x00\x00\xc3'),
                          (0x545100,b'\x89\xc8\xc3'),
                          (0x7c4d98,b'\x31\xc0\xc3'),
                          (0x7c4d48,b'\x31\xc0\xc3'), (0x299990,b'\xc3')):
            self.u.mem_write(base+rva,code)
        self.u.hook_add(UC_HOOK_CODE,self.hook)

    def alloc(self,data,align=16):
        p=(self.next+align-1)&~(align-1)
        self.next=p+len(data)
        assert self.next < self.stack-0x20000
        self.u.mem_write(p,data)
        return p

    def vec(self,p,n,sz):
        return struct.pack('<QQQ',p,p+n*sz,p+n*sz)

    def call(self,rva,args=(),native_callsite=False):
        regs=(UC_X86_REG_RCX,UC_X86_REG_RDX,UC_X86_REG_R8,UC_X86_REG_R9)
        for r,v in zip(regs,args): self.u.reg_write(r,v)
        nonvolatile=(UC_X86_REG_RBP,UC_X86_REG_RBX,UC_X86_REG_RDI,UC_X86_REG_RSI,
                     UC_X86_REG_R12,UC_X86_REG_R13,UC_X86_REG_R14,UC_X86_REG_R15)
        for r in nonvolatile:
            self.u.reg_write(r,0x55550000+r)
        xmm=[UC_X86_REG_XMM6+i for i in range(10)]
        for r in xmm:self.u.reg_write(r,(0x12345678<<64)|r)
        # The screen's begin site is a CALL; DrawSprite is a tail-JMP.
        sp=self.stack if native_callsite else self.stack-8
        self.u.reg_write(UC_X86_REG_RSP,sp)
        self.u.mem_write(sp,struct.pack('<Q',self.stop))
        self.u.mem_write(self.stack+32,bytes(64))
        end=self.base+rva+5 if native_callsite else self.stop
        self.u.emu_start(self.base+rva,end,count=3000000)
        assert self.u.reg_read(UC_X86_REG_RIP)==end
        assert self.u.reg_read(UC_X86_REG_RSP)==(self.stack if native_callsite else sp+8)
        assert all(self.u.reg_read(r)==0x55550000+r for r in nonvolatile), 'Win64 nonvolatile register'
        assert all(self.u.reg_read(r)==((0x12345678<<64)|r) for r in xmm), 'Win64 nonvolatile XMM'

    def hook(self,u,address,size,data):
        if address != self.base+0x299990: return
        assert u.reg_read(UC_X86_REG_RSP)%16==8
        e=u.reg_read(UC_X86_REG_RDX)
        idx,kind,p,end,cap=struct.unpack('<IIQQQ',u.mem_read(e,32))
        assert kind==1 and p<=end<=cap and (end-p)%56==0
        st=bytes(u.mem_read(u.reg_read(UC_X86_REG_R8),104))
        vals=struct.unpack('<17fi8f',st)
        assert all(math.isfinite(x) for x in vals)
        colors=[]
        for a in range(p,end,56):
            colors.append(struct.unpack('<I',u.mem_read(a+4,4))[0])
        self.log.append({'idx':idx,'count':(end-p)//56,'st':st,'colors':colors})

    def state(self,depth):
        m=[0.0]*16
        m[0]=.8;m[5]=.5;m[8]=788224;m[9]=788368
        return struct.pack('<17fi8f',*m,depth,32767,*([0.0]*4),*([1.0]*4))

    def sprite(self,idx,x,y,w,h,color):
        polys=b''
        for i in range(12):
            x0=x+w*(i%3)//3; x1=x+w*(i%3+1)//3
            y0=y+h*(i//3)//4; y1=y+h*(i//3+1)//4
            xy=self.alloc(struct.pack('<8h',x0*16,y0*16,x1*16,y0*16,x1*16,y1*16,x0*16,y1*16))
            polys+=struct.pack('<BBBBI',1,0,0,0,color)+self.vec(xy,4,4)+bytes(24)
        pp=self.alloc(polys)
        e=self.alloc(struct.pack('<II',idx,1)+self.vec(pp,12,56)+bytes(168))
        return e,polys

    def frame(self,pieces,screen_id=0x370,group=0):
        raw=b''
        states=[]
        for i,e in enumerate(pieces):
            st=self.state(16+1024*i)
            raw+=struct.pack('<IIQ',group,0,e)+st+bytes(8)
            states.append(self.alloc(st))
        p=self.alloc(raw)
        v=self.alloc(self.vec(p,len(pieces),128))
        sc=self.alloc(struct.pack('<I',screen_id)+bytes(20)+struct.pack('<II',640,480)+bytes(64))
        self.log.clear()
        self.call(0x67aba6,(sc,v,0,0),True)
        for e,st in zip(pieces,states):self.call(0x674495,(0,e,st))
        self.call(0x1abfad0,(0,))
        assert bytes(self.u.mem_read(p,len(raw)))==raw,'Borrowed pieces changed'
        return list(self.log)


def run(file,expect_missing=False):
    pe=pefile.PE(file,fast_load=True)
    assert pe.OPTIONAL_HEADER.CheckSum==pe.generate_checksum()
    shared=pe.get_data(0x1abfab4,5)
    assert shared==(b'\x90'*5 if expect_missing else bytes.fromhex('e8e62f0000'))
    reports=[]
    for base in (pe.OPTIONAL_HEADER.ImageBase,0x188700000):
        q=NativePause(pe,base)
        sly,sp=q.sprite(11,0,0,470,410,0x80646464)
        fox,fp=q.sprite(12,475,55,145,180,0x802478ae)
        bent,bp=q.sprite(13,45,285,145,145,0x803a873d)
        bg,bgp=q.sprite(14,0,0,640,448,0x803b3020)
        initial=q.frame([bg,sly,fox,bent])
        large=[x for x in initial if x['idx']==12]
        small=[x for x in initial if x['idx']==11]
        assert len(large)==(0 if expect_missing else 1), 'Large Carmelita emission'
        assert len(small)>=2,'Small Sly and backing missing'
        assert initial[0]['idx']==14 and initial[-1]['idx']==13
        if large:
            st=struct.unpack('<17fi8f',large[0]['st'])
            assert st[0]>.8 and st[16]==1040 and st[17]==32767
            assert large[0]['count']==12 and large[0]['colors']==[0x802478ae]*12
            assert abs((st[0]*547.5+st[8]-788224)*1.25-235)<.2
            assert abs((st[5]*145+st[9]-788368)*2-205)<.2
        # Same native draw callback after end must not retain either swap.
        q.log.clear();s=q.alloc(q.state(16));q.call(0x674495,(0,sly,s))
        assert len(q.log)==1 and q.log[0]['idx']==11 and q.log[0]['count']==12
        # Device controls and all non-pause screens retain their own art.
        for sid,group in ((0x370,20),(0x375,0),(0x371,0)):
            out=q.frame([bg,sly,fox,bent],sid,group)
            assert [x['idx'] for x in out]==[14,11,12,13]
            assert all(x['count']==12 for x in out)
        # Native partial-range branch must keep unrelated artwork and draw
        # both replacements from a single combined source element.
        ps=q.alloc(bgp+sp+fp+bp)
        mixed=q.alloc(struct.pack('<II',99,1)+q.vec(ps,48,56)+bytes(168))
        out=q.frame([mixed])
        warm=[x for x in out if x['colors']==[0x802478ae]*12]
        assert len(warm)==(0 if expect_missing else 1),'Combined-source Carmelita emission'
        assert out[0]['colors']==[0x803b3020]*12 and out[-1]['colors']==[0x803a873d]*12
        assert any(x['count']==1 and x['colors']==[0x80000000] for x in out),'Chin overlay missing'
        # Re-opening must reset the prior combined-source identity.
        out=q.frame([bg,sly,fox,bent])
        assert len([x for x in out if x['idx']==12])==(0 if expect_missing else 1)
        reports.append({'base':hex(base),'large_portrait_draws':len(large),
                        'small_portrait_draws':len(small),'cases':7})
    print(json.dumps({'file':str(file),'expected_missing':expect_missing,
                      'result':'PASS','native_pause_lifecycle':reports,
                      'gpu_emission_stubbed':True,'live_windows_gameplay':False},indent=2))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('file',type=Path)
    p.add_argument('--expect-missing',action='store_true')
    a=p.parse_args();run(a.file,a.expect_missing)
