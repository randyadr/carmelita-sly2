"""Pickup geometry adapted from the two supplied gameplay references.
Use the existing four vertex arrays, materials, draw origin and pickup bounds.
Regenerate the packed UV artwork with Inkscape and ImageMagick from label.svg.
"""
import math,struct
from pathlib import Path
from pe_patch import fo
PARTS=[(0xed6aa0,372,0),(0xed9920,192,1),(0xedb120,180,2),(0xedc7a0,372,2)]
WIDTH=12.708823204040527
def mesh():
    tris=[]
    def ring(a,b,count,tex):
        # Walk from the lower ring to the upper. Top and bottom disks
        # use radius zero on one side, with consistent outward winding.
        dr=b[0]-a[0];dz=b[1]-a[1]
        for i in range(count):
            angle=math.tau*(i+.5)/count
            norm=math.hypot(dr,dz)
            normal=(dz*math.cos(angle)/norm,dz*math.sin(angle)/norm,-dr/norm)
            def vertex(j,r,z,t):
                u=j/count
                x,y=r*math.cos(math.tau*u),r*math.sin(math.tau*u)
                if tex=='wrap':uv=(u,(9+768*(1-t))/1024)
                elif tex=='lid':uv=((136+8.64*x)/1536,(914-8.64*y)/1024)
                else:uv=(tex/1536,910/1024)
                return (x,y,z,*normal,*uv)
            l=vertex(i,*a,0);r=vertex(i+1,*a,0)
            p=vertex(i,*b,1);q=vertex(i+1,*b,1)
            if a[0]:tris.extend([l,r,q])
            if b[0]:tris.extend([l,q,p])
    # Dark underplate, upper lip and the recessed terminal washer.
    ring((0,-22),(11.95,-22),32,0)
    ring((WIDTH,18.8),(12.0,19.5),32,0)
    ring((6.2,19.53),(3.9,19.53),14,0)
    ring((WIDTH,-21.22),(WIDTH,18.8),32,'wrap')
    ring((11.95,-22),(WIDTH,-21.22),32,560)
    ring((12.,19.5),(0,19.5),32,'lid')
    # Shallow, stepped octagonal terminal.
    prev=(4.95,19.53)
    for r,z,tex in [(4.95,19.8,320),(4.48,20.18,440),(4.48,21.33,560),
                    (3.99,21.91,680),(3.50,22,800),(0,22,680)]:
        ring(prev,(r,z),8,tex);prev=(r,z)
    assert len(tris)==sum(n for _,n,_ in PARTS)
    return tris
def apply_cell(source,replace):
    png=Path('Source/cell/cell.png').read_bytes()
    limit=0x123537
    off=fo(source,0xdb3520)
    assert png[0:24]==source[off:off+24] and len(png)<limit
    replace(off,source[off:off+limit],png.ljust(limit,b'\0'))
    vertices=mesh()
    for i,(rva,n,mat) in enumerate(PARTS):
        table=fo(source,0xed6a60+i*16)
        assert struct.unpack_from('<Qii',source,table)==(0x140000000+rva,n,mat)
        if mat==2:replace(table+12,struct.pack('<I',mat),struct.pack('<I',1))
        dst=fo(source,rva)
        buf=b''.join(struct.pack('<8f',*p) for p in vertices[:n])
        replace(dst,source[dst:dst+len(buf)],buf)
        vertices=vertices[n:]
    assert not vertices
