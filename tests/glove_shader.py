"""Compile the packaged GL programs and read back synthetic Tango glove pixels on Mesa EGL."""
from ctypes import *
from pathlib import Path
import os
os.environ.setdefault('EGL_PLATFORM','surfaceless')
E=CDLL('libEGL.so.1')
G=CDLL('libGL.so.1')
P,U,I,F=c_void_p,c_uint,c_int,c_float
def fn(lib,name,res,*arg):
 f=getattr(lib,name);f.argtypes=arg;f.restype=res;return f
d=fn(E,'eglGetDisplay',P,P)(None)
assert d and fn(E,'eglInitialize',U,P,P,P)(d,None,None)
assert fn(E,'eglBindAPI',U,U)(0x30a2)
cfg=P();n=I()
props=(I*13)(0x3033,1,0x3040,8,0x3024,8,0x3023,8,0x3022,8,0x3021,8,0x3038)
assert fn(E,'eglChooseConfig',U,P,P,P,I,P)(d,props,byref(cfg),1,byref(n)) and n.value==1
p=fn(E,'eglCreatePbufferSurface',P,P,P,P)(d,cfg,(I*5)(0x3057,1,0x3056,1,0x3038))
ctx=fn(E,'eglCreateContext',P,P,P,P,P)(d,cfg,None,(I*5)(0x3098,4,0x30fb,3,0x3038))
assert p and ctx and fn(E,'eglMakeCurrent',U,P,P,P,P)(d,p,p,ctx)
print(fn(G,'glGetString',c_char_p,U)(0x1f02))
def verify(o,kind,pname):
 ok=I()
 getattr(G,'glGet'+kind+'iv')(o,pname,byref(ok))
 if not ok.value:
  log=create_string_buffer(8192)
  getattr(G,'glGet'+kind+'InfoLog')(o,len(log),None,log)
  raise RuntimeError(log.value)
def program(vert,frag,geom=None):
 prog=G.glCreateProgram()
 for t,code in [(0x8b31,vert),(0x8b30,frag),(0x8dd9,geom)]:
  if not code:continue
  s=G.glCreateShader(t);src=c_char_p(code)
  G.glShaderSource(s,1,byref(src),None);G.glCompileShader(s);verify(s,'Shader',0x8b81)
  G.glAttachShader(prog,s)
 G.glLinkProgram(prog);verify(prog,'Program',0x8b82)
 return prog
b=Path('build/Carmelita-Game.exe').read_bytes()
def source(marker):
 i=b.index(marker);start=b.rindex(b'#version 430 core',0,i)
 return b[start:b.index(b'\0',i)]
vert=source(b'vFurRest.xyz=aPos')
frag=source(b'abs(vFurRest.y)>93.0')
geom=source(b'Sly 2 glob triangles clipped')
program(vert,frag)
program(vert.replace(b'core\n',b'core\n#define GEOM\n',1),frag,geom)
print('PASS release vertex and fragment programs with and without geometry stage')
simple=b"""#version 430 core
uniform vec4 marker;
noperspective out vec4 vColor;
out vec2 vUv;
noperspective out float vFog;
flat out uint vCarmSilhouette;
flat out vec4 vFurOrigin;
flat out vec4 vFurEdges;
out vec2 vFurCoord;
out vec4 vFurRest;
void main(){
 gl_Position=vec4(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.,0.,1.);
 vColor=vec4(128.);vUv=vec2(.5);vFog=0.;vCarmSilhouette=0u;
 vFurOrigin=vec4(0.,0.,marker.w,0.);vFurRest=vec4(marker.xyz,0.);
 vFurEdges=vec4(0.);vFurCoord=vec2(0.);
}"""
prog=program(simple,frag);G.glUseProgram(prog)
vao=U();tex=U()
G.glGenVertexArrays(1,byref(vao));G.glBindVertexArray(vao)
G.glGenTextures(1,byref(tex));G.glBindTexture(0xde1,tex)
G.glTexParameteri(0xde1,0x2801,0x2600);G.glTexParameteri(0xde1,0x2800,0x2600)
G.glUniform1i(G.glGetUniformLocation(prog,b'fTextured'),1)
marker=G.glGetUniformLocation(prog,b'marker');assert marker>=0
def sample(color,where):
 G.glUniform4f(marker,*map(F,where))
 G.glTexImage2D(0xde1,0,0x8058,1,1,0,0x1908,0x1401,(c_ubyte*4)(*color))
 G.glDrawArrays(4,0,3)
 out=(c_ubyte*4)()
 G.glReadPixels(0,0,1,1,0x1908,0x1401,out)
 assert not G.glGetError()
 return tuple(out)
blue=(49,63,169,80)
for side in (-1,1):
 pt=(-4,114*side,37,-1)
 original=sample(blue,(*pt[:3],0));fixed=sample(blue,pt)
 print('Blue sample',side,original,'to',fixed)
 assert original[2]>150 and max(fixed[:3])-min(fixed[:3])<=6 and original[3]==fixed[3]
 for color in [(29,30,31,128),(64,61,60,73),(3,4,5,0),(134,90,67,128)]:
  assert sample(color,pt)==sample(color,(*pt[:3],0))
 for q in [(0,0,0,-1),(0,54,42,-1),(0,103,15,-1),(23,115,37,-1)]:
  assert sample(blue,q)==original
print('PASS both glove surfaces, dark shading, alpha, warm colors and unrelated regions')
