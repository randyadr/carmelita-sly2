"""Check the Sly chin overlay in an actual patched PE with Unicorn.
Run python3 tests/chin.py /path/to/updated/Carmelita-Game.exe.
Dependencies: unicorn, pefile. No game or application code outside the bounded
wrapper, original branch, and displaced instruction trampoline is executed.
"""
from pathlib import Path
import sys,json,struct,math
import pefile
from unicorn import Uc,UC_ARCH_X86,UC_MODE_64,UC_HOOK_CODE
from unicorn.x86_const import *
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from chin import guide,stations,top,bottom
def capture():
    # Independently evaluate design coordinates in native sixteenths.
    rx=90.5
    ry=rx*14/15
    draws=[]
    for i,color in enumerate([0x80664e36,0x803f3f3f,0x80555555,0x80000000]):
        points=[]
        for j in range([1,1,3,0][i],[27,4,27,27][i]):
            x,y,z=stations[j]
            if i==0:y,z=z-.5,392+bottom[j-1]/2
            elif i<3:y,z=392+top[j-1]/2,y+1
            for ordinate in (y,z):
                points.append([int((x-308)*16*rx/261),int((ordinate-311)*16*ry/261)])
        draws.append(dict(xy=points,rgba=color))
    # The lower silhouette stays within half a design unit of
    # its shallow baseline and ends in a straight rising diagonal.
    edge=draws[-1]['xy'][1::2]
    outer=[(x*261/(16*rx)+308,y*261/(16*ry)+311) for x,y in edge]
    assert all(abs(y-(477-.119*(x-298)))<.6 for x,y in outer[1:9])
    assert all(abs(y-(469-1.5*(x-346)))<.6 for x,y in outer[11:16])
    # Measure the thicker ink after quantization in the native wrapper.
    for (_,a),(_,b) in zip(draws[-1]['xy'][22:32:2],draws[-1]['xy'][23:32:2]):
        assert 11.7<(b-a)*261/(16*ry)<12.3
    assert draws[1]['xy'][-2:]==draws[2]['xy'][:2]
    return dict(fixture=[475,55,620,235],draws=draws)
GOLD=capture()
def run(file):
    pe=pefile.PE(file,fast_load=True)
    assert pe.OPTIONAL_HEADER.CheckSum == pe.generate_checksum(), 'PE checksum'
    assert pe.get_data(0x381a780,133)==guide()
    assert len(guide())==133
    assert pe.get_data(0x1abf281,6)==bytes.fromhex('e93308000090')
    assert pe.get_data(0x1abfab4,5)==bytes.fromhex('e8e62f0000'), 'Shared large-Carmelita draw call'
    assert pe.get_data(0x1abc8e0,5)==bytes.fromhex('e97bd75601')
    assert pe.get_data(0x302a4b4,10)==bytes.fromhex('5541574156e92724a9fe')
    for imagebase in (pe.OPTIONAL_HEADER.ImageBase,0x188700000):
        u=Uc(UC_ARCH_X86,UC_MODE_64)
        for addr in (0x1abc000,0x1abf000,0x1ac0000,0x1ac1000,0x1ac9000,0x1aca000,0x302a000,0x381a000,0x299000):
            u.mem_map(imagebase+addr,4096)
            u.mem_write(imagebase+addr,bytes(pe.get_data(addr,4096)))
        cont=imagebase+0x1abc8e5
        draw=imagebase+0x299990
        right=imagebase+0x1acada0
        u.mem_write(cont,bytes.fromhex('415e415f5dc3')) # Return after the real prologue.
        u.mem_write(draw,b'\xc3')
        u.mem_map(0x800000,0x20000)
        stack=0x81f008
        stop=0x800000
        source=0x800800
        elem=0x800a00
        state=0x800c00
        hud=0x800d00
        u.mem_write(stack,struct.pack('<Q',stop))
        u.mem_write(source,struct.pack('<Q',elem))
        u.mem_write(source+148,struct.pack('<II',1,7))
        u.mem_write(source+112,struct.pack('<4f',0,0,470,410))
        source_st=[0.0]*16
        source_st[0]=.8;source_st[5]=.5;source_st[8]=788224;source_st[9]=788368
        u.mem_write(source+8,struct.pack('<16f',*source_st))
        layers=0x801000
        rows=[(0x80ffffff,255,0,0,470,410),(0x80664e36,1,0,0,470,410),
              (0x803f3f3f,12,120,250,350,400),(0x80555555,24,300,290,430,390),
              (0x80205571,13,160,360,290,410),(0x80c8c8c8,4,160,20,230,100),
              (0x80717171,18,340,320,410,365),(0x80ffffff,254,0,0,470,410)]
        poly_data=b''
        for i,(c,l,x0,y0,x1,y1) in enumerate(rows):
            ptr=0x802000+i*16
            u.mem_write(ptr,struct.pack('<8h',x0*16,y0*16,x1*16,y0*16,x1*16,y1*16,x0*16,y1*16))
            poly_data+=struct.pack('<BBBBIQQQ24x',1,0,l,0,c,ptr,ptr+16,ptr+16)
        u.mem_write(layers,poly_data)
        u.mem_write(elem,struct.pack('<IIQQQ',77,1,layers,layers+len(poly_data),layers+len(poly_data)))
        st=struct.pack('<17fi8f',*([0]*16),2064,17,0,0,12,0,.75,.6,.8,.25)
        u.mem_write(state,st)
        log=[]
        def on_code(cpu,a,size,data):
            r=cpu.reg_read
            read=cpu.mem_read
            if a==cont:
                assert not log
                assert r(UC_X86_REG_RSP)%16==0
                assert [r(i) for i in (UC_X86_REG_RDI,UC_X86_REG_RSI,UC_X86_REG_RDX,UC_X86_REG_RCX)]==params
                log.append('original')
            if a==draw:
                assert log and log[0]=='original' and r(UC_X86_REG_RSP)%16==8
                item=GOLD['draws'][len(log)-1]
                count=len(item['xy'])
                assert r(UC_X86_REG_RCX)==hud
                e=read(r(UC_X86_REG_RDX),32)
                idx,kind,p,pend,cap=struct.unpack('<IIQQQ',e)
                assert (idx,kind,pend-p,cap-p)==(77,1,56,56)
                w,c,xy,end,lim=struct.unpack('<IIQQQ',read(p,32))
                assert (w,c,end-xy,lim-xy)==(2 | (24<<16),item['rgba'],count*4,count*4)
                dest=read(r(UC_X86_REG_R8),104)
                assert st[64:68]==dest[64:68] and st[72:]==dest[72:]
                assert struct.unpack_from('<i',dest,68)[0]==32767
                points=[list(x) for x in struct.iter_unpack('<hh',read(xy,count*4))]
                if box==GOLD['fixture']:
                    assert points==item['xy']
                prev=-100000
                for (x,y1),(x2,y2) in zip(points[::2],points[1::2]):
                    assert x==x2 and x>prev and y1<y2
                    prev=x
                log.append(['blue','base','highlight','ink'][len(log)-1])
        u.hook_add(UC_HOOK_CODE,on_code)
        regs=(UC_X86_REG_RDI,UC_X86_REG_RSI,UC_X86_REG_RDX,UC_X86_REG_RCX)
        preserved=(UC_X86_REG_RBP,UC_X86_REG_RBX,UC_X86_REG_R12,UC_X86_REG_R13,UC_X86_REG_R14,UC_X86_REG_R15)
        cases=[
            (GOLD['fixture'],right,source,state,True),
            ([480,76,584,194],right,source,state,True),
            ([534,75,642,183],right,source,state,True),
            ([478,110,563,185],right,source,state,True),
            ([660,20,760,120],right,source,state,False),
            ([475,0,float('nan'),55],right,source,state,False),
            ([0,0,0,0],right,source,state,False),
            (GOLD['fixture'],0x800100,source,state,False),
            (GOLD['fixture'],right,0,state,False),
            (GOLD['fixture'],right,source,0,False),
            (GOLD['fixture'],right,0x800700,state,False)]
        for box,d,s,t,enabled in cases:
            log.clear()
            u.mem_write(right+112,struct.pack('<4f',*box))
            params=[hud,d,s,t]
            u.reg_write(UC_X86_REG_RSP,stack)
            for reg,val in zip(regs,params):u.reg_write(reg,val)
            for reg in preserved:u.reg_write(reg,0xcafeface+reg)
            u.emu_start(imagebase+0x1abc8e0,stop,count=100000)
            assert u.reg_read(UC_X86_REG_RIP)==stop
            assert u.reg_read(UC_X86_REG_RSP)==stack+8
            assert all(u.reg_read(reg)==0xcafeface+reg for reg in preserved)
            assert u.mem_read(state,104)==st and u.mem_read(layers,len(poly_data))==poly_data
            assert log==(['original','blue','base','highlight','ink'] if enabled else ['original'])
    print(f'PASS   {Path(file).name}   {len(cases)} cases at each of two image bases. PE checksum, exact wrapper and guide, original call, draw order, ABI, selected layer, native palette lookup, four repair draws and unchanged source state.')
if __name__=='__main__':
    for file in sys.argv[1:]:run(file)
