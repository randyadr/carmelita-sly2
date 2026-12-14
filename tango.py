"""Apply a local glove color correction before lighting and fog."""
def apply_glove(source,replace):
 def shader(label,needle,code):
  # Keep the original string length, address, version and feature defines.
  i=source.index(b'#version 430 core\n// '+label)
  old=source[i:source.index(b'\0',i)]
  assert old.count(needle)==1
  lines=old.splitlines(keepends=True)
  new=b''.join(line for line in lines if not line.lstrip().startswith(b'//'))
  new=new.replace(needle,code+needle)
  assert len(new)<=len(old)
  replace(i,old,new.ljust(len(old)))
 # Mesh space is constant through animation and reserved only for this draw.
 shader(b'Sly 2 glob program',b'    vec3 local=aPos;',b'''    if(draw.furOrigin.z==-1.0)vFurRest.xyz=aPos;
''')
 # The two original Tango gloves share texture pages with the rest of
 # the costume. Keep the original shadows, black linework and opacity.
 shader(b'Sly 2 glob fragments',b'        c = floor(t * vColor / 128.0);',b'''        if(vFurOrigin.z==-1.0 && abs(vFurRest.y)>93.0 &&
           abs(vFurRest.x)<17.0 && abs(vFurRest.z-37.0)<12.0) {
            float excess=t.b-max(t.r,t.g);
            float tint=smoothstep(4.0,17.0,excess);
            float shade=min(74.0,dot(t.rgb,vec3(.36,.55,.09)));
            t.rgb=mix(t.rgb,shade*vec3(.96,1.0,1.025),tint);
        }
''')
