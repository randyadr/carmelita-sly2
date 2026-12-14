/* World-space angular springs. One integration per simulation sample,
 * including when a silhouette and a color pass share the animation.
 * The palette owns no state, and none of these writes go back to XF. */
#include "pony_track.h"
typedef struct {MRot last,pose;MV3 omega;} Spring;
typedef struct {Spring s[5];void *rig;unsigned epoch;float time;MV3 pivot,velocity;} Follow;
static Follow fur,hair;
static MV3 limit3(MV3 v,float bound){
 float q=dot(v,v);
 return q>bound*bound?mul(v,bound/root(q)):v;
}
static bool align_basis(MRot *r){
 MV3 x=r->col[0],z=cross(x,r->col[1]);
 if(!normalize(&x)||!normalize(&z))return false;
 r->col[0]=x;r->col[1]=cross(z,x);r->col[2]=z;return true;
}
static void roll(MRot *r,MV3 angle){
 /* Second-order exponential map, followed by orthogonalization. */
 for(int i=0;i<3;i++){
  MV3 v=cross(angle,r->col[i]);
  r->col[i]=add(r->col[i],add(v,mul(cross(angle,v),.5f)));
 }
}
static void spring_step(Spring *s,MRot target,float dt,float frequency,float damping,float maxLag){
 float trace=0;
 for(int i=0;i<3;i++)trace+=dot(s->pose.col[i],target.col[i]);
 if(!(trace>-.4f)){
  s->pose=s->last=target;s->omega=(MV3){0};return;
 }
 int steps=(int)(dt*120.f+.999f);
 if(steps<1)steps=1;
 float h=dt/steps;
 for(int n=1;n<=steps;n++){
  MV3 err={0};
  for(int k=0;k<3;k++){
   MV3 p=s->last.col[k];
   MV3 q=add(p,mul(sub(target.col[k],p),(float)n/steps));
   err=add(err,cross(s->pose.col[k],q));
  }
  s->omega=add(mul(s->omega,1-2*damping*frequency*h),mul(err,.5f*frequency*frequency*h));
  s->omega=limit3(s->omega,16.f);
  roll(&s->pose,mul(s->omega,h));
  if(!align_basis(&s->pose)){s->pose=target;s->omega=(MV3){0};break;}
 }
 /* Limit the angular deflection on an abrupt camera-relative reversal. */
 float q=0;
 for(int k=0;k<3;k++){MV3 d=sub(s->pose.col[k],target.col[k]);q+=dot(d,d);}
 if(q>2*maxLag*maxLag){
  float w=maxLag*root(2.f/q);
  for(int k=0;k<3;k++)s->pose.col[k]=add(target.col[k],mul(sub(s->pose.col[k],target.col[k]),w));
  if(!align_basis(&s->pose))s->pose=target;
  s->omega=mul(s->omega,w);
 }
 s->last=target;
}
static __attribute__((noinline)) void follow(Follow *f,TailJoint *j,int count,int pony){
 float dt=tailClock.time-f->time;
 MV3 dp=sub(j->before,f->pivot);
 bool reset=f->rig!=tailClock.rig||f->epoch!=tailClock.epoch||!(dt>=0&&dt<=.2f)||dot(dp,dp)>22500.f;
 if(reset)f->velocity=(MV3){0};
 else if(dt>.00001f){
  MV3 v=limit3(mul(dp,1.f/dt),700.f);
  float gain=dt/(.08f+dt);gain*=2-gain;
  f->velocity=add(f->velocity,mul(sub(v,f->velocity),gain));
 }
 for(int i=0;i<count;i++){
  Spring *s=f->s+i;
  MRot target=j[i].now;
  if(reset){s->last=s->pose=target;s->omega=(MV3){0};}
  else if(dt>.00001f){
   /* Drag in world space, based on pivot travel rather than facing.
    * Root and tip have different response times. */
   int k=i+1<count?i:i-1;
   MV3 dir=sub(j[k+1].before,j[k].before);
   if(normalize(&dir)){
    dir=apply_rot(&j[k].now,relative(&j[k].old,dir));
    float gain=pony?.00072f+.00027f*i:.00015f+.000095f*i;
    MV3 drag=limit3(mul(cross(f->velocity,dir),gain),pony?.38f:.21f);
    roll(&target,drag);
    if(!align_basis(&target))target=j[i].now;
   }
   float hz=pony?(i?15.f:24.f):35.f-i*5.f;
   spring_step(s,target,dt,hz,pony?.68f:.77f,pony?.56f:.27f+.095f*i);
  }
 }
 for(int i=0;i<count;i++){
  j[i].now=f->s[i].pose;
  if(i){
   TailJoint *b=j+i-1;
   MV3 delta=relative(&b->old,sub(j[i].before,b->before));
   j[i].after=add(b->after,apply_rot(&b->now,delta));
  }else j[i].after=j[i].before;
 }
 f->epoch=tailClock.epoch;f->rig=tailClock.rig;f->time=tailClock.time;f->pivot=j->before;
}
static __attribute__((noinline)) bool pony_prepare(void **xf,TailJoint *j){
 if(!xf[46]||!xf[69]||!xf[72]||I(xf[69],0xe4)!=13035||I(xf[72],0xe4)!=13036)return false;
 MRot head;
 if(!xf_basis(&head,xf[46]))return false;
 MV3 a=tail_sample(pony8828,tailClock.walk);
 /* The Sly 3 resting frame and the Sly 2 tie point differ. Center the
  * walking curve in the head frame and preserve the native hairstyle. */
 float w=tailClock.speed/130.f;w=w>1?1:w;w=w*w*(3-2*w);
 MV3 swing=apply_rot(&head,(MV3){(a.y+.11f)*.69f*w,(a.x-.235f)*.50f*w,.025f*w});
 for(int i=0;i<2;i++){
  void *x=xf[i?72:69];
  if(!xf_basis(&j[i].old,x))return false;
  j[i].before=joint(x);if(!vec_ok(j[i].before))return false;
  j[i].now=j[i].old;roll(&j[i].now,mul(swing,i?1.18f:.82f));
  if(!align_basis(&j[i].now))return false;
 }
 MV3 step=sub(j[1].before,j[0].before);
 if(!(dot(step,step)>1&&dot(step,step)<10000))return false;
 follow(&hair,j,2,1);return true;
}
