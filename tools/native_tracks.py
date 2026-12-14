#!/usr/bin/env python3
"""Decode original Sly 3 ASEG curves and encode Sly 2 ASEG track data.
Based on supplied SafeHouse aseg3.cpp/trk3.cpp and Sly2-Release/aseg.cpp.
The reference conversion retains donor channel addresses and is NOT installable.
Cross-game events, change channels, and object options are always stripped.
"""
import argparse, collections, hashlib, json, math, struct
from pathlib import Path
SHA='04e2231956963d4555080214bbf3ca64e5a603fa4f4722b39eb221607c4938d4'

def require(condition, message):
    if not condition: raise ValueError(message)

def sign(x,n): return (x & ((1<<n)-1)) - ((x & (1<<(n-1)))<<1)
def pack(fmt,*a): return struct.pack('<'+fmt,*a)
def f32(v): return struct.unpack('<f',pack('f',v))[0]
class Reader:
    def __init__(self,b): self.b=b; self.i=0
    def raw(self,n):
        require(n>=0 and self.i+n<=len(self.b),f'Truncated input at {self.i}')
        v=self.b[self.i:self.i+n]; self.i+=n; return v
    def get(self,fmt):
        vals=struct.unpack('<'+fmt,self.raw(struct.calcsize('<'+fmt)))
        return vals[0] if len(vals)==1 else list(vals)
    def end(self): require(self.i==len(self.b),f'{len(self.b)-self.i} unconsumed bytes at {self.i}')

def vec(r): return r.get('3f')
def scale(s): return [1/16,1/1024,1/1024][s]
def tangent(s,u):
    return [f32(f32(math.tan(f32((u>>(5*j)&15)*f32(0.09817477))))*[60,10,10][s])*(-1 if u>>(5*j)&16 else 1) for j in range(3)]
def key(t,v,inn,out): return dict(frame=t,value=v,tangent_in=inn,tangent_out=out)
def times_head(r,tables):
    ix,n=r.get('HH'); require(ix<len(tables),'Invalid time index'); return tables[ix],ix,n

def position(r,k,tables):
    d={'kind':k}
    if k==-1: return d
    if k in (0,1): d['constant']=[float(k)]*3
    elif k==2: d['constant']=vec(r)
    elif k==3:
        s=r.get('b'); require(0<=s<=2,'Unknown scale'); d.update(scale_index=s,constant=[x*scale(s) for x in r.get('3h')])
    elif k in (4,5,6,7):
        cb=r.get('I'); t,ix,n=times_head(r,tables); grf=r.get('B'); require(0<=grf<=7,'Invalid axis flags'); axes=[j for j in range(3) if grf>>j&1]; constants=[j for j in range(3) if j not in axes]; vals=[0.]*3; keys=[]
        d.update(declared_size=cb,time_index=ix,head_word=n,axis_mask=grf)
        if k in (4,5):
            for j in constants: vals[j]=r.get('f')
            for frame in t:
                v=vals.copy(); inn=[0.]*3; out=[0.]*3
                for j in axes:
                    if k==4: inn[j],out[j],v[j]=r.get('3f')
                    else: inn[j],v[j]=r.get('2f'); out[j]=inn[j]
                keys.append(key(frame,v,inn,out))
        else:
            s=r.get('b'); require(0<=s<=2,'Unknown packed scale'); d['scale_index']=s
            for j in constants: vals[j]=r.get('h')*scale(s)
            for frame in t:
                tin=r.get('H'); tout=r.get('H') if k==6 else tin
                v=vals.copy()
                for j in axes: v[j]=r.get('h')*scale(s)
                keys.append(key(frame,v,tangent(s,tin),tangent(s,tout)))
        d['keys']=keys
    else: raise ValueError(f'Unsupported position kind {k} at {r.i}')
    return d

def scalar(r,k,tables):
    d={'kind':k}
    if k in (-1,2): pass
    elif k==0: d['constant']=r.get('f')
    elif k==1:
        t,ix,n=times_head(r,tables); d.update(time_index=ix,head_word=n,keys=[])
        for frame in t:
            v,a,b=r.get('3f'); d['keys'].append(key(frame,v,a,b))
    else: raise ValueError(f'Unsupported scalar kind {k}')
    return d

EVFMT={0:'hiiifff',1:'h',2:'hi',3:'Hhi',5:'Hf',7:'if',8:'if',13:'ii',14:'ii',15:'ii',16:'ii',17:'iif',20:'iif',21:'h',24:'24s',4:'i',11:'i',12:'i',22:'i',25:'i',26:'i'}
def eventlist(r,timed):
    evs=[]
    for _ in range(r.get('B')):
        k=r.get('b'); require(0<=k<=26,'Unrecognized event'); fr=r.get('H') if timed else None; raw=r.raw(struct.calcsize('<'+EVFMT.get(k,''))); evs.append(dict(kind=k,frame=fr,payload_hex=raw.hex()))
    return evs

def decode_sly3(b):
    
    r=Reader(b); opts=[]
    while True:
        oid=r.get('h')
        if oid==-1:break
        require(oid in (115,118),f'Unsupported ASEG option {oid}')
        opts.append((oid,r.get('f' if oid==115 else 'i')))
    opt=b[:r.i]
    if r.get('b')!=0:
        r.end();return dict(deferred=True,options=opts,options_hex=opt.hex())
    duration,nt,pool=r.get('3H'); tables=[]
    for _ in range(nt):
        wide,c=r.get('bB'); require(wide in (0,1),'Unknown time width'); t=[r.get('H' if wide else 'B') for i in range(c)]; require(c>=2 and all(a<b for a,b in zip(t,t[1:])) and t[-1]<=duration,'Bad key times'); tables.append(t)
    channels=[]; count=r.get('h'); require(0<=count<=1024,'Unexpected channel count')
    for _ in range(count):
        start=r.i; oid,sub=r.get('ih'); p=position(r,r.get('b'),tables); g=scalar(r,r.get('b'),tables); flags=r.get('B'); channels.append(dict(oid=sign(oid,20),sub=sign(sub,10),position=p,scalar=g,flags=flags,source_offset=start,source_bytes=r.i-start))
    chg=[]
    for _ in range(r.get('B')):
        kind,n,k=r.get('Bib'); chg.append(dict(kind=kind,n=n,scalar=scalar(r,k,tables)))
    events=[eventlist(r,timed) for timed in (False,True,False)]; r.end()
    return dict(deferred=False,options=opts,duration_frames=duration,time_pool_word=pool,tables=tables,channels=channels,changes=chg,events=events,options_hex=opt.hex(),source_bytes=r.i)

def write_position(d):
    k=d['kind']
    if k==-1: return pack('b',-1)
    if 'constant' in d: return pack('b3f',0,*d['constant'])
    # Full vectors preserve all axes, including packed tangents on nominally unkeyed axes.
    ks=d['keys']; two=k in (4,6); return pack('bH',1 if two else 2,len(ks))+b''.join(pack('H3f3f',x['frame'],*x['value'],*x['tangent_in'])+(pack('3f',*x['tangent_out']) if two else b'') for x in ks)
def write_scalar(d):
    k=d['kind']; out=pack('b',k)
    if k==0: return out+pack('f',d['constant'])
    if k==1: return out+pack('H',len(d['keys']))+b''.join(pack('Hfff',x['frame'],x['value'],x['tangent_in'],x['tangent_out']) for x in d['keys'])
    return out

def encode_sly2(d, mapping=None):
    # Mapping MUST be explicit for runtime use. The reference asset retains donor OIDs.
    out=pack('fh',d['duration_frames']/60,len(d['channels']))
    for c in d['channels']:
        oid,sub=c['oid'],c['sub']
        if mapping is not None: oid,sub=mapping[(oid,sub)]
        out+=pack('ih',oid,sub)+write_position(c['position'])+write_scalar(c['scalar'])+pack('B',c['flags'])
    # Suppress cross-game object references, script events, and state changes pending a target audit.
    out+=bytes(4) # change count + three event counts
    # Object option IDs are game specific. Playback speed and authored events
    # live in the separate metadata until a verified target runner maps them.
    out+=pack('h',-1)
    return out

def read_sly2(b):
    r=Reader(b); duration=r.get('f'); channels=[]
    for _ in range(r.get('h')):
        oid,sub=r.get('ih'); k=r.get('b'); p={'kind':k}
        if k==0: p['constant']=vec(r)
        elif k in (1,2):
            p['keys']=[]
            for _ in range(r.get('H')):
                frame=r.get('H'); v=vec(r); a=vec(r); z=vec(r) if k==1 else a.copy(); p['keys'].append(key(frame,v,a,z))
        else: require(k==-1,'Unexpected Sly2 position kind')
        k=r.get('b'); g={'kind':k}
        if k==0: g['constant']=r.get('f')
        elif k==1: g['keys']=[key(*r.get('Hfff')) for _ in range(r.get('H'))]
        else: require(k in (-1,2),'Unexpected Sly2 scalar kind')
        flags=r.get('B'); channels.append(dict(oid=sign(oid,20),sub=sign(sub,10),position=p,scalar=g,flags=flags))
    require(r.raw(4)==bytes(4),'Unsafe changes/events'); require(r.get('h')==-1,'Unsafe target options'); r.end(); return duration,channels

def eval_keys(keys,frame,axis=None):
    i=next((i for i in range(1,len(keys)-1) if frame<keys[i]['frame']),len(keys)-1); a,b=keys[i-1],keys[i]; dt=(b['frame']-a['frame'])/60; t=(frame-a['frame'])/(b['frame']-a['frame']); get=lambda k,n:k[n] if axis is None else k[n][axis]
    p,q=get(a,'value'),get(b,'value'); v,w=get(a,'tangent_out'),get(b,'tangent_in'); return (2*t**3-3*t*t+1)*p+(t**3-2*t*t+t)*dt*v+(-2*t**3+3*t*t)*q+(t**3-t*t)*dt*w

def validate(d,b):
    duration,ch=read_sly2(b); require(abs(duration-d['duration_frames']/60)<1e-7,'Duration mismatch'); require(len(ch)==len(d['channels']),'Channel count mismatch'); worst=0.; samples=0; keys=0
    for s,t in zip(d['channels'],ch):
        require((s['oid'],s['sub'],s['flags'])==(t['oid'],t['sub'],t['flags']),'Channel identity mismatch')
        for name in ('position','scalar'):
            a,z=s[name],t[name]; require(('constant' in a)==('constant' in z) and ('keys' in a)==('keys' in z),'Track mismatch'); axes=range(3) if name=='position' else (None,)
            if 'constant' in a:
                for axis in axes:
                    x,y=(a['constant'],z['constant']) if axis is None else (a['constant'][axis],z['constant'][axis]); require(math.isfinite(x) and abs(x-y)<1e-6,'Constant mismatch')
            if 'keys' in a:
                require([k['frame'] for k in a['keys']]==[k['frame'] for k in z['keys']],'Key times mismatch'); keys+=len(a['keys'])
                for i in range(d['duration_frames']*4+1):
                    for axis in axes:
                        x=eval_keys(a['keys'],i/4,axis); y=eval_keys(z['keys'],i/4,axis); require(math.isfinite(x) and math.isfinite(y),'Nonfinite curve'); worst=max(worst,abs(x-y)); samples+=1
    require(worst<1e-4,'Curve mismatch'); return dict(channels=len(ch),keys=keys,curve_samples=samples,max_abs_error=worst,converted_bytes=len(b),source_bytes=d['source_bytes'],position_kinds=dict(collections.Counter(c['position']['kind'] for c in d['channels'])),scalar_kinds=dict(collections.Counter(c['scalar']['kind'] for c in d['channels'])),source_changes=len(d['changes']),source_events=[len(x) for x in d['events']],target_changes=0,target_events=0)

def main():
    p=argparse.ArgumentParser(description=__doc__); p.add_argument('body',type=Path); p.add_argument('--out',type=Path,default=Path('Converted')); a=p.parse_args(); d=decode_sly3(a.body.read_bytes()); b=encode_sly2(d); report=validate(d,b); a.out.mkdir(parents=True,exist_ok=True); (a.out/'Carmelita_8834.sly2.unmapped.aseg.bin').write_bytes(b); (a.out/'NativeMeleeDecoded.json').write_text(json.dumps(d,indent=2,allow_nan=False)+'\n'); (a.out/'ConversionReport.json').write_text(json.dumps(report,indent=2)+'\n'); print(json.dumps(report,indent=2))

