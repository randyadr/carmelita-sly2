/* Fresh draw palettes only. Never write to rig, physics or shared binds. */
extern H MS void dress_native(void*,void*);
extern H MS OBVector *dress_bindings(void*);
extern H MS bool dress_tango(void*,OBVector*);
extern H MS int dress_slot(void*,void*,int);
static size_t dress_size(const OBVector *v,size_t stride,size_t limit){
    if(!v||!v->begin)return 0;
    uintptr_t n=(uintptr_t)v->end-(uintptr_t)v->begin;
    return (n%stride||n>stride*limit)?0:n/stride;
}
static void hem(OBVector *bind,OBVector *skin,void **xf){
    size_t count=dress_size(skin,64,256);
    if(!count||!dress_size(bind,72,256))return;
    int waist=dress_slot(bind->begin,bind->end,5);
    if((unsigned)waist>=count)return;
    float *base=skin->begin,*pelvis=base+16*waist;
    /* Each matrix takes points from the same mesh space to world space.
     * Reduce opposing leg rotations toward the pelvis, increasingly at the
     * ankle. Limit side pull to the horizontal hip axis even on steep steps. */
    float x=F(xf[91],0x70)-F(xf[89],0x70);
    float y=F(xf[91],0x74)-F(xf[89],0x74);
    float d=x*x+y*y;
    if(!(d>1.f&&d<10000.f))return;
    float scale=1.f/__builtin_sqrtf(d);x*=scale;y*=scale;
    float stride=0.f;
    float ax=F(xf[94],0x70)-F(xf[97],0x70);
    float ay=F(xf[94],0x74)-F(xf[97],0x74);
    stride=__builtin_fabsf(ax*y-ay*x);
    if(!(stride>=0.f&&stride<400.f))return;
    stride=stride<90.f?stride/90.f:1.f;
    const int bone[6]={89,90,97,91,92,94};
    /* A step across the center line can fold one long panel clear
     * through the other. Limit the inward travel in the moving hip frame.
     * Never swap sides based on screen coordinates or which foot leads. */
    float spread=ax*x+ay*y;
    if(!(spread>=-400.f&&spread<=400.f))return;
    float closing=(16.f-spread)/32.f;
    closing=closing<0?0:closing>1?1:closing;
    closing=closing*closing*(3.f-2.f*closing);
    const float soften[3]={.018f,.095f,.23f},ease[3]={.65f,2.f,3.8f},lift[3]={0.f,.8f,3.2f};
    const float fan[3]={.5f,3.3f,6.f},untwist[3]={.02f,.22f,.46f};
    /* Running and turning can put the rear boot above its knee.
     * Limit how much this pulls the hem up, and keep the skirt's
     * trailing edge near the stride midpoint on wide steps. */
    float dz=F(xf[94],0x78)-F(xf[97],0x78);
    if(!(dz>=-400.f&&dz<=400.f))return;
    float height=__builtin_fabsf(dz);
    float kick=(height-8.f)/50.f;
    kick=kick<0?0:kick>1?1:kick;
    kick=kick*kick*(3.f-2.f*kick);
    float longitudinal=ay*x-ax*y;
    float excess=__builtin_fabsf(longitudinal)-44.f;
    excess=excess<0?0:excess>80.f?80.f:excess;
    float tuck=excess*excess/(excess+18.f)*.19f;
    if(longitudinal<0)tuck=-tuck;
    /* On a wire both boots can stay level and nearly touching while a
     * knee travels almost horizontally. Measure thigh flex separately
     * from the boot delta in the current hip frame, on each side. */
    float bend[2]={0},advance[2]={0};
    bool live[2]={false,false};
    for(int i=0;i<2;i++){
        void *hip=xf[bone[i*3]],*knee=xf[bone[i*3+1]];
        if(!knee)continue;
        float dx=F(knee,0x70)-F(hip,0x70),dy=F(knee,0x74)-F(hip,0x74);
        float down=F(hip,0x78)-F(knee,0x78);
        float thigh=dx*dx+dy*dy+down*down;
        if(!(thigh>144.f&&thigh<22500.f))continue;
        live[i]=true;
        float len=__builtin_sqrtf(thigh);
        float t=(.84f-down/len)/.71f;
        t=t<0.f?0.f:t>1.f?1.f:t;
        bend[i]=t*t*(3.f-2.f*t);
        advance[i]=(dy*x-dx*y)*bend[i];
    }
    int used[6];
    for(int k=0;k<6;k++){
        int s=dress_slot(bind->begin,bind->end,bone[k]);
        used[k]=s;if((unsigned)s>=count||s==waist)continue;
        bool duplicate=false;
        for(int j=0;j<k;j++)if(used[j]==s)duplicate=true;
        if(duplicate)continue;
        float *a=base+16*s;
        int level=k%3;
        float lifted=(k<3?dz<0:dz>0)?kick:0.f;
        float mix=soften[level]*(.65f+.35f*stride)+closing*untwist[level]*.48f;
        mix+=(level==2?.19f:level==1?.065f:0.f)*lifted;
        float out=(k<3?-1.f:1.f)*(ease[level]*(1.f+.32f*stride)+fan[level]*closing+(level==1?2.2f:level==2?2.9f:.45f)*stride);
        /* Ease the upper panel over the knee. Let the longer panels
         * borrow the other leg's motion so they do not scissor apart.
         * Support the trailing cloth even when the ankles are level. */
        int side=k/3;
        float flex=bend[side],other=bend[1-side];
        float joint_bend=.75f*flex+.25f*other;
        mix+=joint_bend*(level==0?.055f:level==1?.135f:.17f);
        if(mix>.80f)mix=.80f;
        float flare=level==0?2.35f:level==1?2.9f:1.0f;
        out+=(side?1.f:-1.f)*(flex*flare-closing*joint_bend*fan[level]*.55f);
        /* Relax the twist around each joint, preserving the location of
         * the cloth at that joint. A simple matrix fade shrinks the hem
         * into the leg and lets the heel tug the trailing edge sideways.
         * Rows of the adjugate give the joint's mesh-space anchor. */
        float rot=untwist[level]*(.38f+.42f*stride+.20f*closing);
        rot+=joint_bend*(level==0?.10f:level==1?.19f:.16f);
        /* On a moving leg the old fade toward the pelvis displaced
         * the whole knee rearward. Keep most of that fade for the hem,
         * but let the thigh turn with the knee. */
        if(live[side]){
            if(level==0){rot*=.29f;mix*=.38f;}
            if(level==1)rot*=.68f;
            /* Native cloth already splays the panels in deep flexion. */
            out*=1.f-joint_bend*(level==2?.32f:.49f);
        }
        void *joint=xf[bone[k]];
        float pivot[3]={0.f,0.f,0.f};
        bool anchored=false;
        if(joint&&rot>0){
            float cx=F(joint,0x70)-a[12],cy=F(joint,0x74)-a[13],cz=F(joint,0x78)-a[14];
            float u=a[5]*a[10]-a[6]*a[9],v=a[6]*a[8]-a[4]*a[10],w=a[4]*a[9]-a[5]*a[8];
            float det=a[0]*u+a[1]*v+a[2]*w;
            if(__builtin_fabsf(det)>.0001f){
                float pos[3]={(cx*u+cy*v+cz*w)/det,
                    (cx*(a[9]*a[2]-a[10]*a[1])+cy*(a[10]*a[0]-a[8]*a[2])+cz*(a[8]*a[1]-a[9]*a[0]))/det,
                    (cx*(a[1]*a[6]-a[2]*a[5])+cy*(a[2]*a[4]-a[0]*a[6])+cz*(a[0]*a[5]-a[1]*a[4]))/det};
                if(pos[0]*pos[0]+pos[1]*pos[1]+pos[2]*pos[2]<1000000.f){
                 anchored=live[side];
                 for(int j=0;j<3;j++)pivot[j]=pos[j];
                 for(int col=0;col<3;col++)for(int row=0;row<3;row++){
                    int j=col*4+row;
                    float diff=(pelvis[j]-a[j])*rot;
                    a[j]+=diff;a[12+row]-=diff*pos[col];
                 }
                }
            }
        }
        for(int j=0;j<16;j++)a[j]+=mix*(pelvis[j]-a[j]);
        if(anchored){
            /* Measure the joint after palette blending. Restore the
             * knee anchor, then widen the surrounding cloth in the
             * horizontal plane around that point. No world-origin
             * scaling, leg edits, or changes to pelvis/foot contact.
             * Compensate for lost row length on large rotations. */
            float preserve=level==1?.94f:level==0?.92f:.32f;
            float room=level==1?.18f:level==0?.115f:.09f;
            room+=joint_bend*(level==1?.21f:level==0?.13f:.07f);
            room+=closing*(level==1?.075f:.04f)+stride*.04f;
            /* The horizontal Gram matrix has the same eigenvalues
             * at any heading. Measure its shorter axis once so yaw
             * never changes the amount of fabric around the legs. */
            float xx=a[0]*a[0]+a[4]*a[4]+a[8]*a[8];
            float yy=a[1]*a[1]+a[5]*a[5]+a[9]*a[9];
            float xy=a[0]*a[1]+a[4]*a[5]+a[8]*a[9];
            float short2=.5f*(xx+yy-__builtin_sqrtf((xx-yy)*(xx-yy)+4.f*xy*xy));
            float gain=room;
            if(short2<1.f){
                float loss=1.f-__builtin_sqrtf(short2>0.f?short2:0.f);
                gain+=loss*(level==2?.35f:.85f);
            }
            if(gain>.62f)gain=.62f;
            for(int r=0;r<3;r++){
                float off=a[r]*pivot[0]+a[4+r]*pivot[1]+a[8+r]*pivot[2];
                float restore=F(joint,0x70+4*r)-(a[12+r]+off);
                if(restore>36.f)restore=36.f;
                if(restore< -36.f)restore=-36.f;
                a[12+r]+=restore*preserve;
                if(r==2)continue;
                for(int c=0;c<3;c++)a[4*c+r]*=1.f+gain;
                a[12+r]-=off*gain;
            }
        }
        float pull=(k<3?1.f:-1.f)*tuck*(level==2?1.f:level==1?.28f:0.f);
        float panel=(level==0?.085f:level==1?.095f:.065f)*advance[side]
                   +(level==0?.02f:.045f)*advance[1-side];
        pull+=panel>10.f?10.f:panel< -10.f?-10.f:panel;
        if(count==10)pull*=.08f;
        a[14]-=(count==10?.10f:1.f)*joint_bend*(level==0?1.9f:level==1?4.7f:5.6f);
        a[12]+=x*out-y*pull;a[13]+=y*out+x*pull;
        float drop=height<60.f?height:60.f;
        a[14]+=lift[level]*(1.f+stride+.52f*closing)-lifted*drop*(level==2?.18f:level==1?.048f:0.f);
    }
}
/* OID 12712 has separate ten-slot dress and 22-slot body groups
 * carrying the same tag. The four lower dress entries are linked to
 * child objects 13047 / 13044, not Carmelita ankle XFs 94 and 97. */
extern H void mm_tail_scene(void*,void**,void*,void*,void*,size_t);
static bool mapped_slot(OBVector *bind,void **xf,int s,int n){
 return xf[n]&&P(bind->begin,72*s)==xf[n];
}
static void skirt_links(OBVector *bind,OBVector *skin,void **xf){
 if(dress_size(bind,72,256)!=10||dress_size(skin,64,256)!=10||
    !mapped_slot(bind,xf,0,5)||!mapped_slot(bind,xf,1,91)||!mapped_slot(bind,xf,2,92)||
    !mapped_slot(bind,xf,5,89)||!mapped_slot(bind,xf,6,90)||!mapped_slot(bind,xf,9,15))return;
 float *m=skin->begin;
 for(int side=0;side<2;side++){
  int shin=side?6:2;
  float *lower=m+16*shin;
  /* Keep the child flutter but prevent the ends of the same panel
   * from being pulled in opposite directions during a crossing. */
  for(int j=1;j<=2;j++){
   float *child=lower+16*j;
   float weight=j==1?.74f:.81f;
   for(int c=0;c<4;c++)for(int r=0;r<3;r++){
    int n=c*4+r;child[n]+=(lower[n]-child[n])*weight;
   }
  }
 }
 /* Offset each panel perpendicular to the actual leg axis. Expanding
  * only in world XY gives no extra space above a raised knee. The
  * pivot for the narrow lower panel follows the calf, including
  * both hanging links. Keep a shared center at the hip seam. */
 for(int k=0;k<2;k++){
  int start=k?5:1;
  int thigh=k?89:91,ankle=k?97:94;
  float rise=F(xf[thigh],0x78)-F(xf[thigh+1],0x78);
  float bend=(63.f-rise)/33.f;
  bend=bend<0?0:bend>1?1:bend;
  float dx=F(xf[ankle],0x70)-F(xf[thigh],0x70);
  float dy=F(xf[ankle],0x74)-F(xf[thigh],0x74);
  float side=(k?-1.f:1.f)*(dx*(F(xf[91],0x70)-F(xf[89],0x70))+
                           dy*(F(xf[91],0x74)-F(xf[89],0x74)));
  float cross=(-side-80.f)/440.f;
  cross=cross<0?0:cross>1?1:cross;
  /* Project the ankle excursion on the moving forward axis. Match
   * the fold at long steps without flaring it during a short shuffle. */
  float hx=F(xf[91],0x70)-F(xf[89],0x70),hy=F(xf[91],0x74)-F(xf[89],0x74);
  float len=hx*hx+hy*hy;
  float reach=len>1.f?(__builtin_fabsf(dx*hy-dy*hx)/__builtin_sqrtf(len)-14.f)/43.f:0;
  reach=reach<0?0:reach>1?1:reach;
  for(int s=0;s<4;s++){
   float *a=m+16*(start+s);
   float center[3]={s?30.f:4.8f,k?-12.f:12.f,s?-64.9f:-1.f};
   float vx=s?-37.65f:25.2f,vz=s?-48.76f:-63.9f;
   float gain=s?.16f+.15f*bend+.08f*cross:.10f+.07f*bend;
   float width=s?.08f+.10f*cross:.05f;
   for(int r=0;r<3;r++){
    float ortho=(a[r]*vz-a[8+r]*vx)*gain/(vx*vx+vz*vz);
    float u=ortho*vz,v=a[4+r]*width,w=-ortho*vx;
    if(s)a[12+r]+=4.f*(k?-1.f:1.f)*cross*a[4+r];
    a[r]+=u;a[r+4]+=v;a[r+8]+=w;
    a[12+r]-=u*center[0]+v*center[1]+w*center[2];
   }
   /* Let the inside of the fold travel up the thigh as the knee
    * bends. Translate in the panel frame so turning or a sloped
    * landing does not change the side that receives clearance. */
   float front=s?-1.089f-.231f*bend+1.208f*reach+2.702f*cross:
                  .019f-4.421f*bend+1.12f*reach-.667f*cross;
   float sideShift=(k?-1.f:1.f)*(s?1.754f-.451f*bend-.488f*cross-2.561f*reach:
                -2.49f+3.715f*cross-3.303f*bend+3.154f*reach);
   float up=s?-1.134f*bend+.824f*reach+1.956f*cross:9.44f*bend+2.99f*reach+3.09f*cross;
   for(int r=0;r<3;r++)
    a[12+r]+=front*a[r]+sideShift*a[4+r]+up*a[8+r];
  }
 }
}
/* Tuck the covered skin towards each bind-space leg axis. Preserve
 * length along the leg, the boot matrices and the whole upper body.
 * Coordinates are relative to the group owner, XF2. */
static void under_skirt(OBVector *bind,OBVector *skin,void **xf){
 if(dress_size(bind,72,256)!=22||dress_size(skin,64,256)!=22||
    !mapped_slot(bind,xf,0,97)||!mapped_slot(bind,xf,1,94)||!mapped_slot(bind,xf,2,5)||
    !mapped_slot(bind,xf,3,91)||!mapped_slot(bind,xf,4,92)||!mapped_slot(bind,xf,5,89)||
    !mapped_slot(bind,xf,6,90)||!mapped_slot(bind,xf,10,32))return;
 static const float axis[2][3][3]={
  {{4.8f,15.9f,-1.f},{30.f,16.6f,-64.9f},{-7.65f,15.85f,-113.66f}},
  {{4.8f,-15.9f,-1.f},{30.1f,-15.9f,-64.9f},{-7.65f,-15.85f,-113.66f}}};
 for(int side=0;side<2;side++)for(int joint=0;joint<2;joint++){
  float *a=(float*)skin->begin+16*(3+2*side+joint);
  const float *p=axis[side][joint],*q=axis[side][joint+1];
  float v[3],d=0;
  for(int i=0;i<3;i++){v[i]=q[i]-p[i];d+=v[i]*v[i];}
  float tuck=joint?.13f:.19f;
  for(int r=0;r<3;r++){
   float along=(a[r]*v[0]+a[4+r]*v[1]+a[8+r]*v[2])/d;
   for(int i=0;i<3;i++){
    float change=tuck*(along*v[i]-a[4*i+r]);
    a[4*i+r]+=change;a[12+r]-=change*p[i];
   }
  }
 }
}

MS void carm_dress_scene(void *root,void *scene){
    dress_native(root,scene);
    if(!root||!scene||P(native_pup,0x10)!=root||!P(native_pup,0x60))return;
    void *set=P(root,0x230);
    if(!set||dress_size((OBVector*)((char*)root+0x110),8,512)<98)return;
    OBVector *groups=(OBVector*)((char*)set+0x50),*skins=(OBVector*)((char*)scene+0x78);
    size_t n=dress_size(groups,400,2048);
    if(!n||dress_size(skins,24,2048)<n)return;
    void **xf=P(root,0x110);
    if(!xf[89]||!xf[91]||!xf[94]||!xf[97])return;
    if(xf[8]&&I(xf[8],0xe4)==7181){
        OBVector *all=dress_bindings(root);
        if(dress_size(all,24,2048)>=n)
            mm_tail_scene(root,xf,groups->begin,skins->begin,all->begin,n);
    }
    if(I(native_pup,0)!=2)return;
    OBVector *bindings=0;
    for(size_t i=0;i<n;i++){
        void *g=(char*)groups->begin+400*i;
        if(I(g,0x18)!=0x21a2)continue;
        if(!bindings)bindings=dress_bindings(root);
        if(dress_size(bindings,24,2048)<=i)return;
        OBVector *bind=(OBVector*)bindings->begin+i;
        if(!dress_size(bind,72,256))continue;
        OBVector *skin=(OBVector*)skins->begin+i;
        if(dress_tango(g,bind)){
            hem(bind,skin,xf);
            skirt_links(bind,skin,xf);
        }else under_skirt(bind,skin,xf);
    }
}
