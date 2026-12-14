/* Draw-space corrections shared by the wire stride and strap grip.
 * Leave the source bones, player motion, rope and prop anchors alone. */
extern H MS bool wire_native_size(void*,float*);
static struct {
 void *root,*actor,*world,*wire;
 unsigned serial,frame;
 float t,first,height,dz;
 bool sighted;
 V origin,pivot,offset;
 bool body_ready;
 float body[16];
 Socket palm;
 float stance;
 float cs,sn,lead,phase,elapsed;
 V delta;
 bool walking,heels,measured;
 unsigned style;
 float distance,arch;
 float plant[2];
 bool pinned[2];
 float entry,span[2],weight[2],rise[2];
} stride;

/* Keep the existing bend plane. At full extension the plane is ill
 * conditioned, so fade into a shared translation across the two links.
 * Preserve wrist/ankle orientation and move every digit with its hand. */
static __attribute__((noinline)) bool shift_endpoint(Limb *limb,V a,V b,V c,V delta){
 V ab=sub(b,a),bc=sub(c,b),ac=sub(c,a),end=add(c,delta),d=sub(end,a);
 float p=dot(ab,ab),q=dot(bc,bc),r=dot(d,d);
 if(!(p>144&&p<14400&&q>144&&q<14400&&r>100&&r<65000))return false;
 float u=sqrt_(p),w=sqrt_(q),length=sqrt_(r);
 V k=add(b,scale(delta,u/(u+w)));
 V bend=unaxis(ab,unit(ac)),axis=scale(d,1.f/length);
 float reserve=dot(bend,bend);
 V pole=unit(unaxis(bend,axis));
 float along=.5f*(length+(p-q)/length),h2=p-along*along;
 if(h2>0&&dot(pole,pole)>.9f){
  V target=add(a,add(scale(axis,along),scale(pole,sqrt_(h2))));
  float blend=ease(reserve/81.f)*ease(h2/81.f);
  V diff=sub(target,k);
  /* Bound the extra knee excursion when a nearly straight leg folds. */
  float len=sqrt_(dot(diff,diff));
  if(len>8)blend*=8/len;
  k=add(k,scale(diff,blend));
 }
 V x=sub(k,a),y=sub(end,k);
 if(!(dot(x,x)>64&&dot(y,y)>64))return false;
 limb->upper=arc(a,a,ab,x,1);
 limb->lower=arc(b,k,bc,y,1);
 stretch(&limb->upper,ab,sub(x,apply_axes(&limb->upper,ab)));
 stretch(&limb->lower,bc,sub(y,apply_axes(&limb->lower,bc)));
 limb->end=(Socket){c,end,{1,0,0},{0,1,0},{0,0,1},1};
 return true;
}
static __attribute__((noinline)) bool straps(Stance *pose,void **xf,void *a){
 if(!same_sail()||sail.actor!=a||(!sail.on&&!folding())||
    !xf[32]||!xf[35]||!xf[37]||I(xf[37],0xe4)!=4259)return false;
 V span=sub(position(xf[23]),position(xf[37]));span.z=0;
 float length=sqrt_(dot(span,span));
 if(!(length>32&&length<190))return false;
 float phase=sail.opening;
 if(!sail.on)phase*=1-(F(clock_state,0)-sail.fold)/FOLD_TIME;
 float spread=clamp(.075f*length,0,9)*ease(phase*1.65f);
 if(spread<.001f)return false;
 V reach=scale(span,spread/length);
 for(int i=0;i<2;i++){
  int j=i?32:18;
  if(!shift_endpoint(&pose->arm[i],position(xf[j]),position(xf[j+3]),
         position(xf[j+5]),scale(reach,i?-1:1)))return false;
 }
 return true;
}
/* Foot 97's bind X/Z axes are reversed relative to 94. Aim the
 * load-bearing center of each sole at its own point on the live curve.
 * The two feet may be at different heights on an incline. */
#include "rope_styles.h"
extern H unsigned cv_motion_choice(void);
extern H MS void wire_eval(void *,float,V*,V*);
extern H MS void wire_nearest(void*,const V*,V*,V*,float*,float*,const V*);
extern H V guide_position,shot_point;
extern H unsigned char shot_aimed;
extern H float guide_heading;
static V yaw(V d,float sn){
 return v(stride.cs*d.x-sn*d.y,sn*d.x+stride.cs*d.y,d.z);
}
static V undo(V p){return add(stride.pivot,yaw(sub(p,stride.pivot),-stride.sn));}
static V flat_forward(void **xf,int a,int b){
 V y=sub(position(xf[a]),position(xf[b]));
 return unit(v(y.y,-y.x,0));
}
static void look(void **xf,V direction){
 if(!xf[32])return;
 V front=flat_forward(xf,32,18);
 if(dot(front,front)>.98f&&dot(direction,direction)>.98f){
  stride.cs=dot(front,direction);
  stride.sn=perp(front,direction).z;
 }
}
#include "classic_rope.inc"
/* Sample real traveled distance. Average the direction over the boot
 * footprint so a rope segment boundary cannot snap the ankle. */
static __attribute__((noinline)) V along_wire(void *crv,float distance,float total,float radius,V *hit){
 V a,b,t;
 distance=clamp(distance,0,total);
 wire_eval(crv,distance,hit,&t);
 wire_eval(crv,clamp(distance-radius,0,total),&a,0);
 wire_eval(crv,clamp(distance+radius,0,total),&b,0);
 V forward=unit(sub(b,a));
 return dot(forward,forward)>.9f?forward:unit(t);
}
static __attribute__((noinline)) float wire_length(void *crv){
 size_t n=count((LFNativeVec*)((char*)crv+64),12);
 if(n<2||I(crv,12)||count((LFNativeVec*)((char*)crv+16),4)!=n||
    count((LFNativeVec*)((char*)crv+40),4)!=n)return 0;
 const float *table=P(crv,40);
 float end=table[n-1];
 if(table[0]!=0||!(end>40&&end<1000000))return 0;
 for(size_t i=1;i<n;i++)if(!(table[i]>table[i-1]))return 0;
 return end;
}
extern H bool mm_wire_sample(void*,void*,void*);
/* Preserve the donor's timing, even if he takes two different length
 * steps. Measure each ankle relative to its own piece of the rope.
 * The lower boot stays pinned while the higher boot passes it. */
typedef struct { float span[2],air[2],rise[2],pitch[2],transfer; } LiveStep;
static __attribute__((noinline)) bool live_step(LiveStep *step,void *crv,V mid,V dir,V front,
                                               float size,float total,float distance){
 V foot[2],up=v(0,0,1);
 if(!mm_wire_sample(stride.root,P(stride.actor,8),foot))return false;
 float height[2],point[2],face=dot(dir,front);
 for(int i=0;i<2;i++){
  if(!(dist2(foot[i],mid)<170*170))return false;
  V near=foot[i]; float s=0;
  wire_nearest(crv,foot+i,&near,0,0,total?&s:0,&up);
  height[i]=foot[i].z-near.z;
  if(!(__builtin_fabsf(height[i])<94))return false;
  point[i]=total?s-distance:dot(sub(near,mid),dir);
  if(!(__builtin_fabsf(point[i])<126))return false;
 }
 float gap=point[0]-point[1],lift=height[0]-height[1];
 if(dist2(foot[0],foot[1])<.01f)return false;
 for(int i=0;i<2;i++){
  float h=i?-lift:lift;
  float swing=ease((h-1.4f)/9.f);
  /* Widen the step around the ankle midpoint, without translating
   * the whole pose. Reduce extension as the incline increases. */
  float gain=.11f-.055f*__builtin_fabsf(dir.z);
  float offset=point[i]+face*6.f*size+(i?-gap:gap)*gain;
  /* Hold the actual touchdown on the curve. Release a slipping
   * contact rather than pulling the leg beyond its reach. */
  if(total){
   float target=distance+offset;
   if(!stride.pinned[i])stride.plant[i]=target;
   /* Fade the pin through toe-off. Beyond the tolerance, take up
    * only the excess drift so crossing the limit cannot pop a foot. */
   float slip=clamp(stride.plant[i]-target,-6*size,6*size);
   stride.plant[i]=target+slip;
   offset+=slip*(1-ease(swing/.42f));
   stride.pinned[i]=swing<.42f;
  }
  step->span[i]=clamp(offset/size,-47.f,47.f);
  step->air[i]=swing;
  step->rise[i]=clamp(5.f+.59f*h,5.f,16.f);
  step->pitch[i]=clamp(step->span[i]*face*.005f,-.17f,.14f);
 }
 step->transfer=step->air[1]-step->air[0];
 if(stride.stance<.05f&&__builtin_fabsf(gap)>12)stride.lead=gap<0?-1:1;
 return true;
}
static __attribute__((noinline)) bool plant_pair(Stance *pose,void **xf,void *wire,float *m,float *lift,float w){
 void *crv=skate_curve(wire);
 if(!crv||!P(crv,64)||(uintptr_t)P(crv,72)-(uintptr_t)P(crv,64)<24)return false;
 float size=m[10];
 V up=v(0,0,1),base=col(m,3),mid={0},dir={0},hip=add(base,scale(stride.pivot,size));
 V front=flat_forward(xf,91,89);
 if(dot(front,front)<.9f)return false;
 /* Project horizontally. A nearest-in-3D query from pelvis height
  * otherwise pushes both feet uphill. Stagger by arc distance, not X. */
 /* Pelvis sway is not player travel. Use the attachment projection for
  * both feet while the live root remains inside its normal envelope. */
 V ref=stride.origin;
 V error=sub(ref,hip);error.z=0;
 if(!(dot(error,error)<size*size*138*138))return false;
 bool natural=!stride.heels;
 /* Support transfer distance in model units. Preserve the original
  * shot stance and heels timing regardless of the movement setting. */
 bool longer=natural&&!stride.sighted;
 bool second=longer&&stride.style==ROPE_EXPERIMENTAL_2;
 float stepLength=longer?84.f:72.f;
 float total=natural?wire_length(crv):0,distance=0;
 wire_nearest(crv,&ref,&mid,&dir,0,total?&distance:0,&up);dir=unit(dir);
 if(total&&distance>=0&&distance<=total){
  V projected;
  V smooth=along_wire(crv,distance,total,22*size,&projected);
  if(dist2(projected,mid)<size*size*4&&dot(smooth,dir)>.60f)dir=smooth;
  else total=0;
 }else total=0;
 if(!(dot(dir,dir)>.9f&&__builtin_fabsf(dir.z)<.92f&&dist2(mid,hip)<size*size*230*230))return false;
 /* Native scale correction can shift the entire model sideways when
  * it changes its choice of support boot. Center on the player anchor
  * instead and compensate in the boot solve. Do not alter collision. */
 V center=sub(mid,hip);center.z=0;
 if(!(dot(center,center)<size*size*145*145))return false;
 base=add(base,center);
 if(!stride.lead&&!stride.walking){
  float gap=dot(sub(position(xf[94]),position(xf[97])),dir);
  stride.lead=(__builtin_fabsf(gap)>6?gap:dot(dir,front))<0?-1:1;
  stride.phase=stride.lead<0?1:0;
 }
 /* Measure signed travel so that reversing on the same line unwinds
  * the step. One unit of phase transfers support to the opposite leg.
  * Multiple draw calls in a tick have zero travel. */
 float advance=dot(stride.delta,dir)/size;
 if(total&&stride.measured&&stride.elapsed>0){
  float ds=(distance-stride.distance)/size;
  if(__builtin_fabsf(ds-advance)<12.f)advance=ds;
 }
 if(!stride.measured||stride.elapsed>0)stride.distance=distance;
 stride.measured=total>0;
 if(__builtin_fabsf(advance)>.025f&&stride.elapsed>0){
  /* Capture facing at departure. Recomputing it on every curve
   * segment makes the support boot drift as the slope changes. */
  if(second&&(!stride.walking||stride.stance>=.99f))
   stride.arch=7.f*dot(dir,front);
  if(!stride.walking){
   /* Begin on the last loaded boot, even when the donor clip is
    * half way through a stride at the instant we catch the rope. */
   if(stride.weight[0]!=stride.weight[1])
    stride.phase=(stride.weight[1]>stride.weight[0])^(advance<0)?1:0;
   stride.entry=0;
  }
  stride.entry=clamp(stride.entry+__builtin_fabsf(advance),0,24);
  stride.walking=true;
  stride.phase+=advance/stepLength;
  while(stride.phase>=2)stride.phase-=2;
  while(stride.phase<0)stride.phase+=2;
 }
 if(stride.walking){
  if(stride.elapsed>0){
   float rest=ease((14.f-__builtin_fabsf(advance)/stride.elapsed)/12.f);
   stride.stance+=(rest-stride.stance)*clamp(stride.elapsed*12,0,1);
   if(stride.stance>.99f){
    stride.stance=1;stride.entry=24;
    stride.phase=stride.lead>0?0:1;
   }else if(stride.stance<.01f)stride.stance=0;
  }
  w=stride.stance;
 }
 /* Use donor clearance for the initial catch, before measured travel. */
 V source[2],walk[2];float roll[2]={0};
 float clearance[2],contact[2],rise[2];
 for(int i=0;i<2;i++){
  float *f=(float*)((char*)xf[i?97:94]+64);
  V off=scale(sub(scale(col(f,0),9),scale(col(f,2),13.25f)),i?-1:1);
  source[i]=add(col(f,3),off);
  V world=add(base,scale(source[i],size));
  V near=world;
  wire_nearest(crv,&world,&near,0,0,0,&up);
  clearance[i]=(world.z-near.z)/size;
  float span=dot(sub(near,mid),dir)/size;
  float step=28-10*__builtin_fabsf(dir.z);
  walk[i]=add(mid,scale(dir,clamp(span,-step,step)*size));
 }
 float low=clearance[0]<clearance[1]?clearance[0]:clearance[1];
 for(int i=0;i<2;i++){
  float swing=clearance[i]-low;
  /* The firing clip can lift both source soles clear of the wire.
   * Compare them to one another. Always retain one full contact. */
  contact[i]=ease((15-swing)/12.f);
  rise[i]=clamp(swing*.68f,0,16.f);
 }
 float transfer=0;
 LiveStep native;
 bool follow=!second&&natural&&stride.walking&&!stride.sighted&&w<.99f&&
             live_step(&native,crv,mid,dir,front,size,total,distance);
 if(!follow)stride.pinned[0]=stride.pinned[1]=false;
 if(stride.walking){
  if(follow){
   transfer=native.transfer;
   for(int i=0;i<2;i++){
    walk[i]=add(mid,scale(dir,size*native.span[i]));
    contact[i]=1-native.air[i];
    rise[i]=native.rise[i];
    roll[i]=native.pitch[i];
   }
  }else{
   int support=stride.phase>=1;
   float t=stride.phase-support;
   /* Both boots bear weight briefly before the trailing boot rolls
    * away. Rewinding the phase also reverses the foot roll. */
   float pass=second?clamp((t-.015f)/.97f,0,1):
              natural?clamp((t-.045f)/.91f,0,1):t;
   float arc=4*pass*(1-pass),swing=arc*arc;
   float progress=ease(pass);
   float x=stepLength*(.5f-t);
   if(second){
    /* Boot contacts are measured under the arch, ahead of the ankle.
     * Center the ankle travel and bring the trailing boot through sooner.
     * The extra term has zero velocity at both contacts. */
    x+=stride.arch;
    progress+=.21f*arc*arc*(1-2*pass);
    /* Lift before crossing. Keep an unloaded toe clear on the way
     * through and ease it back down without a sharp touchdown. */
    swing*=2.f-swing;
    transfer=support?-swing:swing;
   }
   walk[support]=add(mid,scale(dir,size*x));
   walk[1-support]=add(mid,scale(dir,size*(x+stepLength*(2*progress-1))));
   contact[support]=1;
   contact[1-support]=1-swing;
   rise[1-support]=second?15.f:natural?8.25f:11.f;
   if(natural){
    float direction=dot(dir,front);
    roll[1-support]=(second?.40f:.54f)*(pass-.5f)*direction;
   }
   if(w<.05f)stride.lead=(support^(t>.5f))?-1:1;
  }
  /* Carry the two actual, projected boot positions through entry.
   * The blend is a function of distance, so a paused frame is stable. */
  if(stride.entry<24){
   float blend=ease(stride.entry/24.f);
   for(int i=0;i<2;i++){
    walk[i]=mix(add(mid,scale(dir,size*stride.span[i])),walk[i],blend);
    contact[i]=stride.weight[i]+blend*(contact[i]-stride.weight[i]);
    rise[i]=stride.rise[i]+blend*(rise[i]-stride.rise[i]);
   }
  }
 }
 V goal[2],tangent[2];
 Socket shoe[2];
 float z=*lift;
 /* Work in wire-relative space so a change of support or an upper-body
  * clip cannot pull the character down through the line or lift both boots.
  * Retain a small amount of the original balance motion. */
 float raw=(hip.z-mid.z)/size;
 /* Reserve room for the downhill leg before the boot lands. This
  * avoids a sudden hip drop at the end of each support transfer. */
 float incline=__builtin_fabsf(dir.z);
 float moving=stride.walking?(1-w)*ease(stride.entry/24.f):0;
 /* The ankle sits behind the toe and the sloping sole moves it
  * farther downhill. Shift toward the downhill heel proportionally,
  * avoiding both a deep squat and a snap when support changes. */
 V along=unit(v(dir.x,dir.y,0));
 /* With both soles down, the trailing ankle is farther from the
  * pelvis on the climb. Bias toward it before weight transfers.
  * This term is invariant to the rope's stored direction. */
 float climb=natural?clamp(2.f*dir.z*dot(along,front),0,1):0;
 float bias=clamp(dir.z*28.f,-15,15)+5.f*climb*dot(along,front);
 V heel=scale(along,-size*bias*moving);
 if(second||follow){
  /* Follow the loaded side. The same offset is removed from both
   * IK goals, so the planted sole never moves with the hips. */
  V left=perp(up,front);
  heel=add(heel,scale(left,2.8f*size*moving*transfer));
 }
 center=add(center,heel);
 base=add(base,heel);
 float bodyHeight=128.f-22.f*incline-moving*clamp(19.f*incline-3.f,0,13)
                   +.035f*clamp(raw+z-125,-12,12);
 bodyHeight-=climb*moving*1.35f;
 /* Reserve the trailing leg's reach throughout an uphill step.
  * Avoid solving the excess as a sudden hip dip at toe-off. */
 if(second)bodyHeight-=(climb*climb*5.f+2.f)*moving;
 else if(longer)bodyHeight-=climb*climb*moving*(follow?7.f:4.7f);
 if(follow)bodyHeight-=moving*(4.f-2.2f*__builtin_fabsf(native.transfer));
 z=bodyHeight-raw;
 if(!(z>=-98&&z<=92))return false;
 for(int i=0;i<2;i++){
  int j=i?89:91,k=i?97:94;
  float side=i?-1:1;
  V a=position(xf[j]),b=position(xf[j+1]),foot=position(xf[k]);
  float *f=(float*)((char*)xf[k]+64);
  V off=scale(sub(scale(col(f,0),9),scale(col(f,2),13.25f)),side);
  V q=mix(walk[i],add(mid,scale(dir,side*stride.lead*19.5f*size)),w),hit=q,t=dir;
  if(total){
   float s=distance+dot(sub(q,mid),dir);
   t=along_wire(crv,s,total,15.f*size,&hit);
  }else{wire_nearest(crv,&q,&hit,&t,0,0,&up);t=unit(t);}
  if(!(dot(t,t)>.9f&&__builtin_fabsf(t.z)<.93f))return false;
  /* Project facing into the rope plane through turns. Flipping
   * the tangent at 90 degrees used to instantly reverse both knees. */
  V n=unit(unaxis(up,t));
  V lateral=unit(perp(up,front));
  V facing=unit(unaxis(front,n));
  if(dot(t,front)<0)t=scale(t,-1);
  float track=ease((__builtin_fabsf(dot(t,front))-.10f)/.58f);
  t=unit(mix(facing,t,track));
  V y=perp(n,t);
  float load=w+(1-w)*contact[i];
  if(!stride.walking){
   stride.span[i]=dot(sub(hit,mid),dir)/size;
   stride.weight[i]=load;stride.rise[i]=rise[i];
  }
  V sole=scale(sub(hit,base),1/size);
  /* The free boot passes alongside the support foot with a short arc.
   * Do not reuse Sly's exaggerated heel kick or drag his boot sideways. */
  if(load<1){
   float liftFoot=rise[i];
   float width=second&&stride.walking?11.5f:natural&&stride.walking?13.f:16.f;
   sole=add(sole,scale(add(scale(lateral,side*width),scale(up,liftFoot)),1-load));
  }
  /* Rotate the boots back out of the torso turn. Orthonormalize
   * through the transition into and out of the walk cycle. */
  V toe=t,normal=n;
  if(natural&&stride.walking){
   /* The actual bind sole drops by 1.3 over 36. Boot pitch is
    * independent of the knee pole, including through a reversal. */
   float pitch=.036f+roll[i]*(1-load);
   toe=unit(add(t,scale(n,pitch)));normal=perp(toe,y);
  }
  V x0=unit(col(f,0)),z0=unit(col(f,2));
  float steady=stride.walking?1.f:.78f+.22f*load;
  V cz=unit(mix(z0,scale(normal,side),steady));
  V cx=unit(unaxis(mix(x0,scale(toe,side),steady),cz));
  if(dot(cx,cx)<.9f||dot(cz,cz)<.9f)return false;
  shoe[i]=(Socket){foot,foot,{1,0,0},{0,1,0},{0,0,1},1};
  frame(shoe+i,xf[k],yaw(cx,-stride.sn),yaw(perp(cz,cx),-stride.sn),yaw(cz,-stride.sn));
  goal[i]=sub(undo(sole),apply_axes(shoe+i,off));
  V d=sub(goal[i],a);
  float reach=(sqrt_(dist2(a,b))+sqrt_(dist2(b,foot)))*.991f-.02f;
  float vertical=reach*reach-d.x*d.x-d.y*d.y;
  if(!(vertical>0&&vertical<50000))return false;
  float limit=d.z+sqrt_(vertical);
  if(limit<z)z=limit;
  tangent[i]=yaw(add(t,scale(y,side*(.18f+.10f*(1-load)))),-stride.sn);
 }
 /* One shared hip drop on the downhill constraint. Neither link is scaled. */
 if(!(z>=-100&&z<=92))return false;
 for(int i=0;i<2;i++){
  int j=i?89:91;
  V a=position(xf[j]),b=position(xf[j+1]),c=shoe[i].src;
  V pole=tangent[i];
  goal[i].z-=z;
  Limb *leg=pose->leg+i;
  if(!fit_limit(leg,a,b,c,a,goal[i],pole,1,.991f))return false;
  shoe[i].dst=leg->end.dst;leg->end=shoe[i];
 }
 stride.offset=center;
 *lift=z;
 return true;
}
extern H unsigned char shock_pending;
extern H float shock_heading;
extern H void *shock_target;
extern H MS V *guide_center(V*,void*);
/* A free shot can use the native guard choice without an active reticle.
 * Never read a guard that has disappeared from the current level. */
static bool free_target(V *target){
 if(!shock_target)return false;
 OBVector *list=native_guards();
 size_t n=count((LFNativeVec*)list,8);
 for(size_t i=0;i<n;i++){
  void *g=P(list->begin,8*i);
  if(g&&P(g,0)==shock_target&&B(shock_target,0x92)&&!B(shock_target,0x91)){
   guide_center(target,shock_target);target->z+=30;return true;
  }
 }
 return false;
}
/* The skin and the rigid accessory use separate scene arrays. Correct
 * the left wrist in its authored frame, then move both with one socket. */
static __attribute__((noinline)) void line_arms(Stance *pose,void **xf,V line,float pitch){
 if(!xf[32]||!xf[35]||!xf[37]||I(xf[37],0xe4)!=4259)return;
 V up=v(0,0,1),left=perp(up,line);
 V dir=unit(add(line,scale(up,clamp(pitch,-1.22f,1.1f))));
 V high=perp(dir,left);
 for(int i=0;i<2;i++){
  int j=i?32:18;
  V a=position(xf[j]),b=position(xf[j+3]),c=position(xf[j+5]);
  float length=sqrt_(dist2(a,b))+sqrt_(dist2(b,c));
  V reach=i?add(scale(dir,.90f*length),add(scale(left,-5),scale(high,-9))):
            add(scale(left,-.73f*length),add(scale(line,-.20f*length),scale(up,-.38f*length)));
  V pole=i?add(scale(left,.42f),scale(high,-1)):add(scale(line,-1),scale(up,-.4f));
  Limb *arm=pose->arm+i;
  if(!fit(arm,a,b,c,a,add(a,reach),pole,1))continue;
  if(i){
   /* The red housing rises slightly along local Y on the supplied rig. */
   V y=unit(sub(dir,scale(high,.139f)));
   frame(&arm->end,xf[37],perp(y,left),y,left);
  }
 }
}
static void line_rigid(void *scene,Stance *pose,void **xf){
 if(!pose->arm[1].end.w)return;
 LFNativeGlobset *gs=P(scene,0x18);
 LFNativeVec *places=(void*)((char*)scene+0x48);
 size_t n=gs?count(&gs->globs,sizeof(LFNativeGlob)):0;
 if(!n||n>2048||count(places,64)!=n)return;
 for(size_t i=0;i<n;i++){
  LFNativeGlob *g=(LFNativeGlob*)gs->globs.begin+i;
  if(g->owner==37)
   posed_skin(pose,xf,xf[37],(float*)places->begin+i*16,v(0,0,0));
 }
}
static bool stride_identity(void *root){
 return stride.actor&&world_ptr&&stride.world==world_ptr&&stride.serial==U(world_ptr,0)&&
        stride.root==root&&root==P(native_pup,16)&&!in_safehouse;
}
static __attribute__((noinline)) bool wire_pose(Stance *pose,void **xf,void *root,void *actor){
 void *lo=P(actor,8),*wire=P(actor,0xc48);
 if(!lo||!P(lo,0x138)||(ride.rail&&ride.player==lo)){
  stride.actor=0;return false;
 }
 for(int i=89;i<=97;i++)if(!xf[i])return false;
 if(I(xf[89],0xe4)!=25||I(xf[91],0xe4)!=24||I(xf[94],0xe4)!=17||I(xf[97],0xe4)!=16)return false;
 float m[16];
 if(!wire_native_size(root,m)||!(m[10]>.25f&&m[10]<4))return false;
 V origin=position(P(lo,0x138));
 V hip=mix(position(xf[89]),position(xf[91]),.5f);
 /* Sample the actual scaled height AFTER the native support-foot
  * correction. Remove player travel before filtering, including slope. */
 float height=hip.z*m[10]+m[14]-origin.z,now=F(clock_state,0),dt=now-stride.t;
 if(!finite_(now)||!(height>-400&&height<400))return false;
 unsigned frame=(unsigned)native_frame;
 float rawSpeed=F(native_pup,0x164);
 bool shot=mm_shooting()||shock_pending||P(native_pup,0x188),aim=mm_aim();
 unsigned style=cv_motion_choice()&ROPE_MASK;
 /* Keep modern aiming and upper-body shot alignment for both originals. */
 if(classic_rope(style)&&(aim||shot))style=ROPE_EXPERIMENTAL;
 bool same=stride.style==style&&stride_identity(root)&&stride.actor==actor&&stride.wire==wire&&
     dt>=0&&dt<=.125f&&dist2(origin,stride.origin)<180*180;
 if(!same){
  stride.style=style;stride.heels=style==ROPE_HEELS;stride.measured=false;
  stride.pinned[0]=stride.pinned[1]=false;
  stride.first=stride.height=height;
 }else if(dt>0){
  /* Two damped stages, updated in simulation seconds. No integration
   * on additional draw passes, camera refreshes or paused frames. */
  float alpha=dt/(.052f+.5f*dt);if(alpha>1)alpha=1;
  float old=stride.first;
  stride.first+=alpha*(height-stride.first);
  stride.height+=alpha*((old+stride.first)*.5f-stride.height);
 }
 stride.body_ready=false;
 stride.elapsed=same?dt:0;
 stride.delta=same&&dt>0?sub(origin,stride.origin):v(0,0,0);
 stride.root=root;stride.actor=actor;stride.world=world_ptr;stride.wire=wire;
 stride.serial=U(world_ptr,0);stride.t=now;stride.frame=frame;stride.origin=origin;
 stride.dz=0;stride.cs=1;stride.sn=0;stride.offset=v(0,0,0);stride.pivot=hip;
 float lift=clamp(.80f*(stride.height-height)/m[10],-12,10);
 float speed=__builtin_fabsf(rawSpeed);
 stride.sighted=aim||shot;
 if(stride.sighted){
  lift=0;
  V target=shot&&shot_aimed?shot_point:guide_position;
  bool locked=aim||shot_aimed||free_target(&target);
  V d=sub(target,add(col(m,3),scale(hip,m[10])));d.z=0;
  float heading=locked?guide_heading:shock_heading;
  float pitch=0;
  if(locked&&dot(target,target)>.01f&&dot(d,d)>4&&dot(d,d)<1e8f){
   float dz=target.z-(m[14]+m[10]*(hip.z+55));
   pitch=dz/sqrt_(dot(d,d));d=unit(d);
  }else if(finite_(heading)&&__builtin_fabsf(heading)<7){
   float sn,cs;sincos_(heading,&sn,&cs);d=unit(v(cs,sn,0));
  }else d=flat_forward(xf,91,89);
  look(xf,d);
  if(dot(d,d)>.98f&&finite_(pitch))line_arms(pose,xf,yaw(d,-stride.sn),pitch);
 }
 /* 1.5 follows the original clip at every speed, including reverse.
  * Only correct the drawn legs. Fall back to 1 if the curve is missing. */
 if(style==ROPE_ONE_HALF){
  if(!same||speed>=64)stride.lead=0;
  if(plant_13(pose,xf,wire,m,&lift,ease((64-speed)/48.f),true)){
   stride.dz=m[10]*lift;
   return true;
  }
  style=ROPE_ONE;
 }
 if(style==ROPE_ONE){
  if(rawSpeed>=0&&rawSpeed<64&&plant_12(pose,xf,wire,m,lift,ease((64-rawSpeed)/48.f))){
   stride.dz=m[10]*lift;
   return true;
  }
  if(__builtin_fabsf(lift)<.001f)return false;
  for(int i=0;i<2;i++){
   int j=i?89:91;
   if(!shift_endpoint(&pose->leg[i],position(xf[j]),position(xf[j+1]),
       position(xf[i?97:94]),v(0,0,-lift)))return false;
  }
  stride.dz=m[10]*lift;
  return true;
 }
 if(style==ROPE_TWO){
  if(!same||rawSpeed>=64)stride.lead=0;
  if(rawSpeed>=0&&plant_13(pose,xf,wire,m,&lift,ease((64-rawSpeed)/48.f),false)){
   stride.dz=m[10]*lift;
   return true;
  }
  goto settle;
 }
 /* Do not reset the stance every time a fast step grazes the idle
  * threshold. Only update once per simulation step. */
 float standing=ease((78-speed)/59.f);
 stride.palm=pose->arm[1].end;
 if(!same){
  stride.lead=0;stride.stance=standing;stride.phase=0;stride.walking=false;
  stride.weight[0]=stride.weight[1]=1;
  stride.rise[0]=stride.rise[1]=0;
  stride.span[0]=stride.span[1]=0;
 }
 else if(dt>0&&!stride.walking)stride.stance+=(standing-stride.stance)*clamp(dt*14,0,1);
 if(!stride.walking&&stride.stance<.02f)stride.lead=0;
 if(speed>=0&&plant_pair(pose,xf,wire,m,&lift,stride.stance)){
  stride.dz=m[10]*lift;
  return true;
 }
settle:
 if(stride.sighted&&pose->arm[1].end.w)return true;
 if(__builtin_fabsf(lift)<.001f)return false;
 for(int i=0;i<2;i++){
  int j=i?89:91;
  V a=position(xf[j]),b=position(xf[j+1]),c=position(xf[i?97:94]);
  V pole=unaxis(sub(b,a),unit(sub(c,a)));
  if(!fit(pose->leg+i,a,b,c,a,add(c,v(0,0,-lift)),pole,1))return false;
  pose->leg[i].end=(Socket){c,pose->leg[i].end.dst,{1,0,0},{0,1,0},{0,0,1},1};
 }
 stride.dz=m[10]*lift;
 return true;
}

/* Hanging only. Preserve the hip sockets and both segment lengths.
 * A slack knee, relaxed toe and small out-of-phase ankle swing give
 * the boots weight. Use simulation time, independent of camera passes. */
static __attribute__((noinline)) void hang_legs(Stance *pose,void **xf,V front,V left){
 for(int j=89;j<=97;j++)if(!xf[j])return;
 if(I(xf[89],0xe4)!=25||I(xf[91],0xe4)!=24||I(xf[94],0xe4)!=17||I(xf[97],0xe4)!=16)return;
 float now=F(clock_state,0);
 if(!finite_(now))return;
 V up=v(0,0,1);
 Limb legs[2];
 for(int i=0;i<2;i++){
  int j=i?89:91,k=i?97:94;
  V hip=position(xf[j]),knee=position(xf[j+1]),boot=position(xf[k]);
  float length=sqrt_(dist2(hip,knee))+sqrt_(dist2(knee,boot));
  float wave,cs,side=i?-1:1;
  sincos_(now*2.52f+i*1.28f,&wave,&cs);
  V down=unit(add(scale(up,-1),add(scale(front,-.098f+.032f*side+.031f*wave),scale(left,-.036f*side))));
  V ankle=add(hip,scale(down,length*(.991f+.002f*side+.001f*cs)));
  if(!fit_limit(legs+i,hip,knee,boot,hip,ankle,add(front,scale(left,.15f*side)),1,.995f))return;
  float sn;
  sincos_(.53f+.035f*side+.038f*cs,&sn,&cs);
  V toe=sub(scale(front,cs),scale(up,sn));
  frame(&legs[i].end,xf[k],scale(toe,side),left,scale(perp(toe,left),side));
 }
 pose->leg[0]=legs[0];pose->leg[1]=legs[1];
}
extern H MS V *ledge_point(V*,void*);
static __attribute__((noinline)) bool lip_pose(Stance *pose,void **xf,void *root,void *a){
 float m[16];V edge;
 if(!xf[32]||!xf[35]||!xf[37]||I(xf[37],0xe4)!=4259||
    !wire_native_size(root,m)||!(m[10]>.25f&&m[10]<4))return false;
 ledge_point(&edge,(char*)a+0xd0);
 V mid=mix(position(xf[18]),position(xf[32]),.5f),up=v(0,0,1);
 V front=unit(v(-F(a,0x1fc),-F(a,0x200),0));
 V left=perp(up,front);
 V anchor=scale(sub(edge,col(m,3)),1/m[10]);
 if(!(dot(front,front)>.9f&&dist2(mid,anchor)<185*185))return false;
 /* Keep the shoulders outside the wall. Place both palms on its
  * moving lip with the fingers extending over the top. */
 stride.cs=1;stride.sn=0;stride.pivot=mid;
 look(xf,front);
 V local=add(scale(front,34),scale(up,58));
 for(int i=0;i<2;i++){
  int j=i?32:18;
  V shoulder=position(xf[j]),elbow=position(xf[j+3]),wrist=position(xf[j+5]);
  float sign=i?1:-1;
  V hand=add(add(local,scale(front,-11)),add(scale(left,sign*25),scale(up,5)));
  V pole=add(scale(front,-1),scale(left,sign*.52f));
  Limb *arm=pose->arm+i;
  if(!fit(arm,shoulder,elbow,wrist,shoulder,add(mid,yaw(hand,-stride.sn)),yaw(pole,-stride.sn),1))return false;
  frame(&arm->end,xf[j+5],yaw(scale(left,-1),-stride.sn),yaw(front,-stride.sn),up);
 }
 hang_legs(pose,xf,yaw(front,-stride.sn),yaw(left,-stride.sn));
 stride.offset=scale(sub(sub(anchor,mid),local),m[10]);
 stride.dz=0;stride.wire=0;stride.actor=a;stride.root=root;
 stride.world=world_ptr;stride.serial=U(world_ptr,0);stride.frame=(unsigned)native_frame;
 stride.t=F(clock_state,0);
 return true;
}
static bool active_stride(void){
 return stride_identity(P(native_pup,16))&&P(native_pup,0x60)&&native_actor(P(native_pup,0x60))==stride.actor&&
    (stride.wire?(is_rope(stride.actor)&&P(stride.actor,0xc48)==stride.wire):hanging(stride.actor));
}
static void present(float *m){
  V t=add(col(m,3),stride.offset);t.z+=stride.dz;
  if(stride.sn!=0||stride.cs!=1){
   V p=scale(stride.pivot,m[10]);
   t=add(t,sub(p,yaw(p,stride.sn)));
   put(m,0,yaw(col(m,0),stride.sn));put(m,1,yaw(col(m,1),stride.sn));
  }
  put(m,3,t);
}
extern H MS bool wire_carried(void*);
extern H MS float mm_attachment(void*);
static bool current_stride(void){
 return stride.frame==(unsigned)native_frame&&stride.t==F(clock_state,0)&&active_stride();
}
/* Carried treasure has its own scene entry and can be placed before
 * the puppet. Sample the same pose in that case. Its native chest
 * attachment is already applied, so it only needs the final draw delta. */
static __attribute__((noinline)) void carry_wire(void *object,float *m,void *root,unsigned style){
 void *a=travel_actor(P(native_pup,0x60));
 if(!a||!is_rope(a))return;
 float blend=mm_attachment(object);
 if(!(blend>0&&blend<=1))return;
 if(!current_stride()||stride.style!=style){
  if(count((LFNativeVec*)((char*)root+0x110),8)<98)return;
  void **xf=P(root,0x110);
  if(!xf[18]||!xf[21]||!xf[23]||I(xf[23],0xe4)!=4258)return;
  Stance pose;zero(&pose,sizeof(pose));
  if(!wire_pose(&pose,xf,root,a))return;
 }
 if(!current_stride()||stride.actor!=a||!stride.wire||stride.style!=style)return;
 /* Once the puppet has drawn, use that exact matrix. The engine may
  * already have restored its donor pose for a later scene entry. */
 if(!stride.body_ready){
  if(!wire_native_size(root,stride.body))return;
  present(stride.body);stride.body_ready=true;
 }
 const float *body=stride.body;
 for(int i=0;i<16;i++){
  float id=i%5==0;
  m[i]=blend==1?body[i]:id+(body[i]-id)*blend;
 }
}
MS bool wire_size(void *object,float *m){
 if(!wire_native_size(object,m))return false;
 void *root=P(native_pup,16);
 if(m&&root&&object!=root&&object&&wire_carried(object)){
  unsigned style=cv_motion_choice()&ROPE_MASK;
  if(style==ROPE_EXPERIMENTAL||style==ROPE_EXPERIMENTAL_2||style==ROPE_HEELS){
   void *a=native_actor(P(native_pup,0x60));
   if(a&&is_rope(a)){carry_wire(object,m,root,style);return true;}
  }
 }
 if(m&&current_stride()){
  present(m);
  if(object==root&&stride.wire){
   copy(stride.body,m,sizeof(stride.body));stride.body_ready=true;
  }
 }
 return true;
}
/* Release can occur just before the next draw. Carry the same visual
 * transformation into the start of the game effect for at most one tick.
 * The native reticle point, collision and ammo remain authoritative. */
MS bool wire_effect(void *object,float *m){
 if(!wire_native_size(object,m))return false;
 float age=F(clock_state,0)-stride.t;
 if(m&&object==stride.root&&stride.wire&&stride.sighted&&shot_aimed&&
    (unsigned)native_frame-stride.frame<=1&&age>=0&&age<.07f&&active_stride()){
  present(m);
  const Socket *h=&stride.palm;
  if(h->w){
   float hand[16];ident(hand);
   put(hand,0,h->x);put(hand,1,h->y);put(hand,2,h->z);
   put(hand,3,sub(h->dst,apply_axes(h,h->src)));
   mul(m,m,hand);
  }
 }
 return true;
}
