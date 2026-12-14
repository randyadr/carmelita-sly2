/* Carmelita 1478: visual rope reach. Treasure rendering restored to native.
 * All game simulation, pickup ownership, timer and native bone save/restore
 * remain native. These entry points are reached only by exact call patches.
 */
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#define MS __attribute__((ms_abi))
#define H __attribute__((visibility("hidden")))
#define P(p,o) (*(void * const *)((const unsigned char *)(p)+(o)))
#define I(p,o) (*(const int32_t *)((const unsigned char *)(p)+(o)))
#define U(p,o) (*(const uint32_t *)((const unsigned char *)(p)+(o)))
#define B(p,o) (*(const uint8_t *)((const unsigned char *)(p)+(o)))
#define F(p,o) (*(const float *)((const unsigned char *)(p)+(o)))
typedef struct { float x,y,z; } MV3;
typedef struct { MV3 elbow,end; bool valid; unsigned char pad[3]; } MSolve;
extern H unsigned char mm_pup[],mm_hybrid_pose[];
extern H unsigned char mm_safehouse;
extern H int mm_outfit;
extern H void *mm_world;
extern H MS void *mm_actor(void *);
extern H MS bool mm_aim(void),mm_shooting(void),mm_is_hybrid(const void *);
extern H MS MSolve *mm_old_solve(MSolve *,const MV3 *,const MV3 *,const MV3 *,float,float);

static float absf(float x){return x<0?-x:x;}
static bool finite(float x){return x>=-10000000.f&&x<=10000000.f;}
static bool vec_ok(MV3 p){return finite(p.x)&&finite(p.y)&&finite(p.z);}
static MV3 add(MV3 a,MV3 b){return (MV3){a.x+b.x,a.y+b.y,a.z+b.z};}
static MV3 sub(MV3 a,MV3 b){return (MV3){a.x-b.x,a.y-b.y,a.z-b.z};}
static MV3 mul(MV3 a,float s){return (MV3){a.x*s,a.y*s,a.z*s};}
static float dot(MV3 a,MV3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static float root(float x){float y;__asm__("sqrtss %1,%0":"=x"(y):"x"(x));return y;}
/* Same live player/world identity used by the other puppet integrations.
 * A frozen donor root or previous-world source must never affect a new actor. */
static void *live_actor(void **root_out){
 void *source=P(mm_pup,0x60),*visible=P(mm_pup,0x10);
 if(mm_safehouse||(unsigned)mm_outfit>2u||!source||!visible||!mm_world
  ||U(mm_world,0)!=U(mm_pup,0x6c)||!mm_is_hybrid(source))return 0;
 void *actor=mm_actor(source);
 if(!actor||P(actor,8)!=source)return 0;
 *root_out=visible;return actor;
}

extern H int native_frame;
extern H unsigned char clock_state[];
extern H MS MV3 *native_position(MV3 *,const void *);
extern H MS float mm_sin(float);
static struct {
 void *actor,*world,*root;uint32_t serial,frame;
 MV3 pos;float phase,weight,time,wave,lead,lean;
} gait;
/* Both arm passes share one continuous balance cycle. Integrate in
 * simulation time, with a bounded contribution from the path length.
 * Keep a slower correction at rest, even if the donor root is fixed. */
static float balance(void *actor,void *visible){
 uint32_t frame=(uint32_t)native_frame;
 float now=F(clock_state,0),dt=now-gait.time;
 bool same=gait.actor==actor&&gait.world==mm_world&&gait.root==visible&&gait.serial==U(mm_world,0);
 if(same&&frame==gait.frame&&now==gait.time)return gait.wave;
 MV3 pos;native_position(&pos,P(actor,8));
 if(!vec_ok(pos)||!finite(now)){gait.actor=0;gait.weight=gait.wave=gait.lean=gait.lead=0;return 0;}
 MV3 delta=sub(pos,gait.pos);float dist=root(dot(delta,delta));
 if(dt==0.f&&frame!=gait.frame)dt=F(clock_state,4);
 if(!same||frame-gait.frame>12u||!(dt>=0.f&&dt<=.15f)||dist>220.f){
  gait.phase=gait.weight=gait.wave=gait.lean=0.f;gait.lead=1.f;
 }else if(dt>.00001f){
  float speed=dist/dt;
  if(speed>245.f)speed=245.f;
  float target=speed/130.f;if(target>1.f)target=1.f;
  /* Trapezoid discretization of a first order filter. */
  float alpha=dt/(.090f+.5f*dt);
  gait.weight+=(target-gait.weight)*alpha;
  if(gait.weight<.0001f)gait.weight=0;
  float slope=delta.z/(dist+dt*60.f);
  gait.lean+=(slope-gait.lean)*alpha;
  gait.phase+=dt*(2.85f+.021f*speed);
  if(gait.phase>=6.2831853f)gait.phase-=6.2831853f;
  gait.wave=mm_sin(gait.phase);
  gait.lead=mm_sin(gait.phase+1.57079633f);
 }
 gait.pos=pos;gait.time=now;gait.actor=actor;gait.root=visible;
 gait.frame=frame;gait.world=mm_world;gait.serial=U(mm_world,0);
 return gait.wave;
}

typedef struct { MV3 col[3]; } MRot;
extern H MS void mm_set_bone(void*,int,const MRot*,const MV3*);
static MV3 cross(MV3 a,MV3 b){
 return (MV3){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
static bool normalize(MV3 *v){
 float d=dot(*v,*v);if(!(d>.00001f&&d<1.e7f))return false;
 *v=mul(*v,1.f/root(d));return true;
}
static MV3 column(const void *m,int i){
 return (MV3){F(m,16*i),F(m,16*i+4),F(m,16*i+8)};
}
static bool basis(MRot *m,const void *src){
 MV3 a=column(src,0),b=column(src,1),c=column(src,2);
 if(!normalize(&a)||!normalize(&b)||!normalize(&c)||absf(dot(a,b))>.16f)return false;
 MV3 normal=cross(a,b);
 if(!normalize(&normal)||dot(normal,c)<.96f)return false;
 *m=(MRot){{a,cross(normal,a),normal}};return true;
}
static MV3 relative(MRot *m,MV3 v){
 return (MV3){dot(v,m->col[0]),dot(v,m->col[1]),dot(v,m->col[2])};
}
static MV3 apply_rot(MRot *m,MV3 v){
 return add(add(mul(m->col[0],v.x),mul(m->col[1],v.y)),mul(m->col[2],v.z));
}
/* BuildPcCarmHybridRig resolves Sly's arm chains by tag. The records
 * begin at +0xb0 (32/35/37) and +0x1f0 (18/21/23), stride 0x140.
 * Unlike the cane contact, +0x28 is the hand joint. +0x10 with the
 * local endpoint at +0x18 also covers rigs with a virtual wrist. */
extern H MS MV3 *mm_sly_end(MV3 *,const void *);
typedef struct {
 void *actor,*rig,*source,*world;
 uint32_t serial,frame;
 float time;
 bool mapped;
 MV3 twist;
} ArmSample;
static ArmSample arms[2];
static bool shoulder_frame(MV3 line,MRot *m){
 MV3 forward={-line.y,line.x,0};
 if(dot(forward,forward)<1.f||!normalize(&forward)||!normalize(&line))return false;
 *m=(MRot){{line,forward,cross(line,forward)}};
 return true;
}
static MV3 joint(const void *x){
 return (MV3){F(x,0x70),F(x,0x74),F(x,0x78)};
}
static bool segment(MV3 *v){
 float len=dot(*v,*v);
 if(!(len>1.f&&len<160000.f))return false;
 *v=mul(*v,1.f/root(len));return true;
}
/* Remove Sly's rest wrist and the current forearm rotation so only
 * authored wrist articulation is applied on top of Carmelita's glove.
 * Store axis * tan(angle/2). Cap exaggerated cane rolls at 32 degrees. */
static MV3 wrist_delta(const unsigned char *arm,MRot *src,MRot *dst){
 MRot fore,hand,f0,h0;
 MV3 zero={0},axis={0};
 if(!P(arm,0x28)||!basis(&fore,(unsigned char*)P(arm,8)+64)||
    !basis(&hand,(unsigned char*)P(arm,0x28)+64)||
    !basis(&f0,arm+0xbc)||!basis(&h0,arm+0x30))return zero;
 float trace=1.f;
 for(int j=0;j<3;j++){
  MV3 fixed=apply_rot(&fore,relative(&f0,h0.col[j]));
  axis=add(axis,cross(fixed,hand.col[j]));
  trace+=dot(fixed,hand.col[j]);
 }
 if(!(trace>.001f))return zero;
 float len=root(dot(axis,axis));
 if(len>.286745f*trace)axis=mul(axis,.286745f/len);
 else axis=mul(axis,1.f/trace);
 if(trace<.12f)axis=mul(axis,trace/.12f);
 return apply_rot(dst,relative(src,axis));
}
#include "rope_styles.h"
extern H unsigned cv_motion_choice(void);
static bool use_live_balance(void){
 if(P(mm_pup,0x188))return false;
 unsigned style=cv_motion_choice()&ROPE_MASK;
 return style==ROPE_EXPERIMENTAL||style==ROPE_EXPERIMENTAL_2;
}
static bool sly_arm(MSolve *out,const MV3 *start,float upper,float lower,
                    int index,void **xf,ArmSample *sample){
 const unsigned char *a=mm_hybrid_pose+(index==18?0x1f0:0xb0);
 const unsigned char *b=mm_hybrid_pose+(index==18?0xb0:0x1f0);
 if(I(a,0x70)!=index||I(a,0x74)!=index+3||I(a,0x78)!=index+5||
    I(b,0x70)!=50-index||!P(a,0)||!P(b,0)||!P(a,8))return false;
 MV3 shoulder=joint(P(a,0)),elbow=joint(P(a,8));
 MV3 u=sub(elbow,shoulder),v={0};
 if(!segment(&u))return false;
 bool hand=false;
 if(P(a,0x28)){
  v=sub(joint(P(a,0x28)),elbow);
  hand=segment(&v);
 }
 if(!hand){
  if(!P(a,0x10))return false;
  MV3 end;
  mm_sly_end(&end,a);
  v=sub(end,elbow);
  if(!segment(&v))return false;
 }
 MRot src,dst;
 if(!shoulder_frame(sub(shoulder,joint(P(b,0))),&src)||
    !shoulder_frame(sub(joint(xf[index]),joint(xf[50-index])),&dst))return false;
 /* The two directions already describe a solved pose. Rebuild it from
  * her shoulder with her two lengths, without a second pole-vector
  * solve that could flip the elbow near full extension. */
 u=apply_rot(&dst,relative(&src,u));
 v=apply_rot(&dst,relative(&src,v));
 /* On the rope the donor's cane arm can sweep up behind the head.
  * Retain its timing but blend the segment directions into an open
  * balance pose. Normalize each link before applying her own lengths.
  * Spires and active aim/shot solves retain the original behavior. */
 bool balanceArm=I(sample->actor,0x3d8)==3&&!P(mm_pup,0x188)&&!classic_rope(cv_motion_choice());
 if(balanceArm){
  MV3 side=dst.col[0];side.z=0;
  if(!normalize(&side))return false;
  MV3 front=mul(dst.col[1],index==18?1.f:-1.f);
  MV3 upperRest=add(mul(side,.91f),mul(front,-.17f));
  upperRest.z=-.32f;
  MV3 lowerRest=add(mul(side,.94f),mul(front,.25f));
  lowerRest.z=-.08f;
  /* Follow Sly more closely while the arm is held out for balance.
   * Keep the existing restraint for the over-the-head cane sweep. */
  if(use_live_balance()){
   float a=dot(side,u),b=dot(side,v);
   a=a<0?0:a>.8f?.8f:a;b=b<0?0:b>.8f?.8f:b;
   a=.38f+.45f*a; b=.35f+.45f*b;
   u=add(mul(upperRest,1-a),mul(u,a));
   v=add(mul(lowerRest,1-b),mul(v,b));
  }else{
  u=add(mul(upperRest,.62f),mul(u,.38f));
  v=add(mul(lowerRest,.65f),mul(v,.35f));
  }
  if(!normalize(&u)||!normalize(&v))return false;
 }
 out->elbow=add(*start,mul(u,upper));
 out->end=add(out->elbow,mul(v,lower));
 out->valid=true;
 sample->mapped=true;
 if(hand)sample->twist=mul(wrist_delta(a,&src,&dst),balanceArm?.55f:1.f);
 return true;
}

#include "rope_body.inc"
H MS MSolve *mm_rope_solve(MSolve *out,const MV3 *hip,const MV3 *goal,
 const MV3 *pole,float upper,float lower,int upper_index){
 MV3 adjusted,bend;void *visible=0,*actor=0;
 if((upper_index==18||upper_index==32||upper_index==89||upper_index==91)&&hip&&goal&&pole
  &&upper>0.01f&&upper<1000.f&&lower>0.01f&&lower<1000.f
  &&vec_ok(*hip)&&vec_ok(*goal)&&vec_ok(*pole)
  &&(actor=live_actor(&visible))&&I(actor,0x1410)==7
  &&(unsigned)(I(actor,0x3d8)-3)<=1u
  &&P(mm_hybrid_pose,0)==visible&&P(mm_hybrid_pose,8)==P(actor,8)
  &&B(mm_hybrid_pose,0x14)&&!mm_aim()&&!mm_shooting()){
   if(upper_index>40){
    if(sly_leg(out,hip,goal,upper_index,upper,lower))return out;
    return mm_old_solve(out,hip,goal,pole,upper,lower);
   }
   float span=upper+lower;
   ArmSample *sample=arms+(upper_index==18);
   *sample=(ArmSample){actor,visible,P(actor,8),mm_world,U(mm_world,0),
                      (uint32_t)native_frame,F(clock_state,0),false,{0}};
   void **xf=P(visible,0x110);
   uintptr_t bytes=(uintptr_t)P(visible,0x118)-(uintptr_t)xf;
   bool ready=xf&&bytes>=33*8&&bytes<=512*8&&bytes%8==0&&xf[18]&&xf[32];
   if(ready&&sly_arm(out,hip,upper,lower,upper_index,xf,sample))return out;

   /* Only a missing or degenerate donor chain needs the old cycle. */
   float swing=balance(actor,visible)*(upper_index==18?1.f:-1.f);
   if(ready){
    void *a=xf[upper_index],*b=xf[50-upper_index];
    MV3 side={F(a,0x70)-F(b,0x70),F(a,0x74)-F(b,0x74),0};
    float d2=dot(side,side);
    if(d2>1.f&&d2<40000.f){
     side=mul(side,1.f/root(d2));
     /* Raise one hand while the other sweeps back. The phase offset
        creates an oval path. Let the elbow fold on the low half of
        the step, then extend as the wrist comes up. A smaller second
        harmonic shifts the weight without locking either elbow. */
     float rise=F(a,0x78)-F(b,0x78);
     float roll=finite(rise)?.08f*rise/(span*.22f+absf(rise)):0.f;
     float handed=upper_index==18?1.f:-1.f;
     MV3 along=mul((MV3){-side.y,side.x,0},handed);
     float drive=gait.weight,lead=handed*gait.lead;
     float fore=(.095f+.13f*drive)*lead-.055f*swing+.075f*gait.lean;
     float drop=-.235f+.067f*drive+(.119f+.146f*drive)*swing
                +.027f*swing*lead-roll;
     float reach=.937f+.012f*drive+(.022f+.010f*drive)*(.87f*swing+.45f*lead);
     MV3 dir=add(mul(side,root(reach*reach-drop*drop-fore*fore)),mul(along,fore));
     dir.z=drop;
     adjusted=add(*hip,mul(dir,span));
     bend=add(*hip,mul(side,upper*.42f));
     bend=add(bend,mul(along,upper*(.17f+.14f*lead)));
     bend.z-=upper*(.75f+.09f*swing);
     return mm_old_solve(out,hip,&adjusted,&bend,upper,lower);
    }
   }
   swing*=gait.weight;
   adjusted=*goal;
   adjusted.z+=span*.083f*swing;
   goal=&adjusted;
   MV3 d=sub(*goal,*hip);float distance2=dot(d,d);
   float limit=span*(.93f-.025f*absf(swing));
   /* Avoid changing impossible unequal-length or degenerate fixture rigs. */
   if(limit>absf(upper-lower)+.01f&&finite(distance2)&&distance2>limit*limit){
    adjusted=add(*hip,mul(d,limit/root(distance2)));goal=&adjusted;
   }
 }
 return mm_old_solve(out,hip,goal,pole,upper,lower);
}

/* Both native limb loops write the end-effector rotation separately
 * after solving the elbow. Use the live lower arm with the wrist's
 * neutral twist from BuildPcCarmHybridRig. The original setter still
 * performs parent inversion, local placement and hierarchy propagation. */
static bool rope_hand(void *ctx,int hand,const MV3 *point,MRot *out){
 ArmSample *sample=arms+(hand==23);
 if(!ctx||!point||!vec_ok(*point)||!P(ctx,0)||sample->frame!=(uint32_t)native_frame)return false;
 void *rig=0,*actor=live_actor(&rig);
 if(!actor||actor!=sample->actor||rig!=sample->rig||P(P(ctx,0),0)!=rig||
    sample->source!=P(actor,8)||sample->world!=mm_world||sample->serial!=U(mm_world,0)||
    sample->time!=F(clock_state,0)||
    P(mm_hybrid_pose,0)!=rig||P(mm_hybrid_pose,8)!=P(actor,8)||!B(mm_hybrid_pose,0x14)||
    I(actor,0x1410)!=7||(unsigned)(I(actor,0x3d8)-3)>1u||mm_aim()||mm_shooting())return false;
 void **xf=P(rig,0x110);
 uintptr_t bytes=(uintptr_t)P(rig,0x118)-(uintptr_t)xf;
 const unsigned char *rest=P(mm_hybrid_pose,0x98);
 uintptr_t len=(uintptr_t)P(mm_hybrid_pose,0xa0)-(uintptr_t)rest;
 int elbow=hand-2;
 if(!rest||len%64||len<64u*(hand+1)||len>512u*64||!xf||bytes%8||
    bytes<8u*(hand+1)||bytes>512u*8||!xf[elbow]||!xf[hand])return false;
 const unsigned char *lower=(const unsigned char*)xf[elbow]+0x40;
 MRot bind,neutral,live;
 if(!basis(&bind,rest+64*elbow)||!basis(&neutral,rest+64*hand)||!basis(&live,lower))return false;
 MV3 axis=sub(column(rest+64*hand,3),column(rest+64*elbow,3));
 MV3 reach=sub(*point,column(lower,3));
 if(!normalize(&axis)||!normalize(&reach))return false;
 MV3 from=apply_rot(&live,relative(&bind,axis));
 if(dot(from,reach)<.85f)return false;
 /* Let the hand fall slightly outward from the forearm instead of
    cocking back as the elbow dips. A shortest-arc correction maps the
    complete basis, preserving roll and the hand attachment together. */
 MV3 to=reach;
 if(!sample->mapped)to.z=.30f*reach.z-.075f;
 if(!normalize(&to))return false;
 MV3 k=cross(from,to);
 float cosine=dot(from,to);
 if(!(cosine>.70f))return false;
 for(int j=0;j<3;j++){
  MV3 v=apply_rot(&live,relative(&bind,neutral.col[j]));
  MV3 spin=cross(k,v);
  v=add(add(v,spin),mul(cross(k,spin),1.f/(1.f+cosine)));
  MV3 t=sample->twist;
  MV3 w=cross(t,v);
  out->col[j]=add(v,mul(add(w,cross(t,w)),2.f/(1.f+dot(t,t))));
 }
 return true;
}
H MS void mm_rope_wrist(void *ctx,int hand,const MRot *rot,const MV3 *point){
 MRot fixed;
 if((hand==23||hand==37)&&rope_hand(ctx,hand,point,&fixed))rot=&fixed;
 if((hand==94||hand==97)&&rope_rotation(ctx,hand,&fixed))rot=&fixed;
 mm_set_bone(ctx,hand,rot,point);
}
#include "fox_tail.inc"
