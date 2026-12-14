/* Draw-only canopy transition. Never extend jump states, ability input,
 * collision or lift. Use the native draw list and cloth material on exit. */
extern H MS void glide_hybrid(void*,void*,float,bool,float);
extern H MS bool sail_draw(void*),sail_object(void*),sail_delta(void*,float*),sail_native(void);
static struct {
 void *root,*actor,*world,*lo;
 unsigned serial;
 float start,last,fold,opening;
 bool on,seen;
 V offset;
} sail;
#define FOLD_TIME .115f
#define OPEN_TIME .18f
static bool same_sail(void){
 return sail.actor&&world_ptr&&sail.world==world_ptr&&sail.serial==U(world_ptr,0)&&
  sail.serial==U(native_pup,0x6c)&&sail.root==P(native_pup,16)&&sail.lo==P(native_pup,0x60)&&
  (unsigned)I(native_pup,0)<3&&!in_safehouse;
}
static bool folding(void){
 float t=F(clock_state,0)-sail.fold;
 return !sail.on&&sail.seen&&t>=0&&t<FOLD_TIME&&same_sail();
}
MS void glide_update(void *root,void *actor,float dt,bool active,float shot){
 glide_hybrid(root,actor,dt,active,shot);
 float now=F(clock_state,0);
 if(!actor||!root||root!=P(native_pup,16)||!world_ptr||P(actor,8)!=P(native_pup,0x60)||
    (unsigned)I(native_pup,0)>=3||in_safehouse||I(actor,0x1410)!=2){
  sail.actor=0;return;
 }
 bool same=same_sail()&&actor==sail.actor&&now>=sail.last&&now-sail.last<.2f;
 if((unsigned)(I(actor,0xf4)-19)<2){
  if(!same||!sail.on){
   float phase=same&&folding()?sail.opening*(1-(now-sail.fold)/FOLD_TIME):0;
   sail.start=now-phase*OPEN_TIME;sail.seen=false;
  }
  sail.root=root;sail.actor=actor;sail.world=world_ptr;sail.lo=P(actor,8);
  sail.serial=U(world_ptr,0);sail.on=true;sail.last=now;
  sail.opening=clamp((now-sail.start)/OPEN_TIME,0.f,1.f);
 }else if(same&&sail.seen&&I(actor,0xf4)==4){
  if(sail.on){sail.fold=now;sail.on=false;}
  if(!folding())sail.actor=0;
 }else sail.actor=0;
}
MS bool canopy_visible(void *obj){
 return sail_draw(obj)||(folding()&&sail_object(obj));
}
MS bool canopy_material(void){
 return sail_native()||folding();
}
MS bool canopy_delta(void *obj,float *m){
 bool normal=sail_delta(obj,m);
 if(!m||!same_sail())return normal;
 float phase=sail.opening;
 if(normal&&sail.on){
  sail.offset=col(m,3);sail.seen=true;
  if(phase>=1)return true;
 }else if(!normal&&folding()&&sail_object(obj)){
  phase*=1-(F(clock_state,0)-sail.fold)/FOLD_TIME;
 }else return normal;
 LFNativeVec *rig=(void*)((char*)sail.root+0x110);
 if(count(rig,8)<38)return normal;
 void **xf=rig->begin;
 if(!xf[23]||!xf[37]||I(xf[23],0xe4)!=4258||I(xf[37],0xe4)!=4259)return normal;
 V a=position(xf[23]),b=position(xf[37]),pivot=mix(a,b,.5f);
 V axis=unit(sub(a,b));
 if(!(dot(axis,axis)>.9f&&dist2(a,b)<90000.f))return normal;
 /* Rise before spreading. The hand line opens first so the straps
  * stay together with the cloth. Reverse the curve on an early release. */
 float span=.06f+.94f*ease(phase*1.65f);
 float height=.04f+.96f*ease(phase*1.26f);
 float depth=.04f+.96f*ease(phase);
 V up=unit(unaxis(v(0,0,1),axis));
 if(dot(up,up)<.9f)up=unit(unaxis(v(0,1,0),axis));
 zero(m,64);m[15]=1;
 V delta=sub(sail.offset,pivot);
 for(int k=0;k<4;k++){
  V p=k==3?delta:v(k==0,k==1,k==2);
  V y=add(scale(p,depth),add(scale(axis,(span-depth)*dot(p,axis)),scale(up,(height-depth)*dot(p,up))));
  put(m,k,k==3?add(pivot,y):y);
 }
 return true;
}
