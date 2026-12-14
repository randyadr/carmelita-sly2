/* Sly 3 plays a local rotation on XF19. XFs20..23 use the same chain
 * settings as Sly 2 XFs9..12. Reuse the simulated joint deltas while
 * moving the chain onto the two different middle bind rotations. */
extern H MS float mm_cos(float);
typedef struct {MRot old,now;MV3 before,after;} TailJoint;
static struct {
 void *source,*world,*rig;unsigned serial,frame,epoch;
 float time,idle,walk,speed;MV3 position,angles;
} tailClock;
static MV3 tail_sample(const TailKey *keys,float t){
 int i=1;
 while(keys[i].frame<t)i++;
 const TailKey *a=keys+i-1,*b=a+1;
 float frames=b->frame-a->frame,x=(t-a->frame)/frames,y=1-x;
 MV3 blend=add(mul(a->value,y*y*(1+2*x)),mul(b->value,x*x*(1+2*y)));
 return add(blend,mul(sub(mul(a->out,y),mul(b->in,x)),x*y*frames/60.f));
}
static MV3 tail_mix(MV3 a,MV3 b,float w){
 w=w<0?0:w>1?1:w;return add(a,mul(sub(b,a),w*w*(3-2*w)));
}
static bool tail_play(void *rig,void *source,MRot *rot){
 if(!mm_world||U(mm_world,0)!=U(mm_pup,0x6c)||mm_safehouse)return false;
 uint32_t frame=native_frame;float now=F(clock_state,0);
 if(!finite(now))return false;
 bool same=tailClock.world==mm_world&&tailClock.serial==U(mm_world,0)&&
    tailClock.source==source&&tailClock.rig==rig;
 if(!same||tailClock.frame!=frame||tailClock.time!=now){
  MV3 pos;native_position(&pos,source);
  if(!vec_ok(pos))return false;
  float dt=now-tailClock.time;
  MV3 delta=sub(pos,tailClock.position);
  float d=root(delta.x*delta.x+delta.y*delta.y);
  if(!same||!(dt>=0&&dt<=.2f)||dot(delta,delta)>240.f*240.f){
   ++tailClock.epoch;
   tailClock.idle=tailClock.walk=tailClock.speed=0;
  }else if(dt>.00001f){
   float speed=d/dt;if(speed>650)speed=650;
   tailClock.speed+=(speed-tailClock.speed)*(dt/(.105f+dt*.5f));
   tailClock.idle+=60*dt;
   if(tailClock.idle>=500)tailClock.idle-=500;
   float rate=tailClock.speed/190.f;
   if(rate<.65f)rate=.65f;
   if(rate>2.35f)rate=2.35f;
   tailClock.walk+=dt*60*rate;
   if(tailClock.walk>=60)tailClock.walk-=60;
  }
  tailClock.rig=rig;tailClock.source=source;tailClock.serial=U(mm_world,0);
  tailClock.world=mm_world;tailClock.frame=frame;tailClock.time=now;tailClock.position=pos;
  MV3 idle=tail_sample(tail8801,tailClock.idle);
  MV3 walk=tail_sample(tail8828,tailClock.walk);
  MV3 run=tail_sample(tail8842,tailClock.walk*.5f);
  MV3 locomotion=tail_mix(walk,run,(tailClock.speed-215.f)/180.f);
  tailClock.angles=tail_mix(idle,locomotion,tailClock.speed/110.f);
 }
 MV3 a=tailClock.angles;
 float sx=mm_sin(a.x),sy=mm_sin(a.y),sz=mm_sin(a.z);
 float cx=mm_cos(a.x),cy=mm_cos(a.y),cz=mm_cos(a.z);
 *rot=(MRot){{{cy*cz,cy*sz,-sy},{sx*sy*cz-cx*sz,sx*sy*sz+cx*cz,sx*cy},
              {cx*sy*cz+sx*sz,cx*sy*sz-sx*cz,cx*cy}}};
 return true;
}
#include "follow.inc"
static __attribute__((noinline)) bool tail_prepare(void *rig,void **xf,TailJoint *joints){
 if(!xf[7]||!xf[8]||I(xf[8],0xe4)!=7181||!xf[9]||I(xf[9],0xe4)!=7182||
    !xf[10]||I(xf[10],0xe4)!=7183||!xf[11]||!xf[12])return false;
 MRot parent,root;
 if(!xf_basis(&parent,xf[7])||!tail_play(rig,P(mm_pup,0x60),&root))return false;
 for(int i=0;i<5;i++){
  TailJoint *a=joints+i;
  if(!xf_basis(&a->old,xf[8+i]))return false;
  a->before=joint(xf[8+i]);if(!vec_ok(a->before))return false;
  if(!i){a->after=a->before;a->now=product(&parent,&root);continue;}
  TailJoint *b=a-1;MV3 step=sub(a->before,b->before);
  if(!(dot(step,step)>.1f&&dot(step,step)<18000.f))return false;
  a->after=add(b->after,apply_rot(&b->now,relative(&b->old,step)));
  MRot local;
  for(int n=0;n<3;n++)local.col[n]=relative(&b->old,a->old.col[n]);
  if(i==2)local=product(&local,&tailRest10);
  if(i==3)local=product(&local,&tailRest11);
  a->now=product(&b->now,&local);
 }
 follow(&fur,joints,5,0);
 return true;
}
/* Called on the fresh draw palette only. Match actual XF pointers so
 * duplicate tip slots work and the tagged face, hair and gear stay intact. */
H void mm_tail_scene(void *rig,void **xf,void *groups,void *skins,void *binds,size_t count){
 TailJoint chain[5],pony[2];bool ready=false,haveHair=false,attempted=false;
 if(!mm_world||mm_safehouse){tailClock.rig=0;return;}
 for(size_t g=0;g<count;g++){
  int tag=I(groups,g*400+0x18);
  if(tag!=12712&&tag!=12781)continue;
  unsigned char *bind=P(binds,g*24);float *mat=P(skins,g*24);
  uintptr_t len=(uintptr_t)P(binds,g*24+8)-(uintptr_t)bind;
  uintptr_t bytes=(uintptr_t)P(skins,g*24+8)-(uintptr_t)mat;
  if(!bind||!mat||len<216||len>72*128||len%72||bytes!=len/72*64)continue;
  for(size_t i=0;i<len/72;i++){
   void *bone=P(bind,72*i);
   if(!bone)continue;
   TailJoint *t;
   if(bone==xf[69]||bone==xf[72]){
    if(!attempted){
     MRot root;
     if(!tail_play(rig,P(mm_pup,0x60),&root))return;
     haveHair=pony_prepare(xf,pony);attempted=true;
    }
    if(!haveHair)continue;
    t=pony+(bone==xf[72]);
   }else{
    if(tag!=12712||len<360)continue;
    int j=0;while(j<5&&xf[j+8]!=bone)j++;
    if(j==5)continue;
    if(!ready){if(!tail_prepare(rig,xf,chain))return;ready=true;}
    t=chain+j;
   }
   for(int c=0;c<4;c++){
    float *p=mat+16*i+4*c;
    MV3 v={p[0],p[1],p[2]};
    if(c==3)v=sub(v,t->before);
    v=apply_rot(&t->now,relative(&t->old,v));
    if(c==3)v=add(v,t->after);
    p[0]=v.x;p[1]=v.y;p[2]=v.z;
   }
  }
 }
}
