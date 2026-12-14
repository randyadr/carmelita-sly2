/* Skate traversal. Engine collision, jump takeoff, the native Circle
 * target search and the curve constraint stay authoritative. */
extern H MS void skate_native_transitions(void*),skate_native_interact(void*);
extern H MS void skate_state(void*,int,int),skate_velocity(void*,const V*);
extern H MS int skate_power(void*);
extern H MS void *skate_curve(void*);
extern H MS void skate_eval(void*,float,V*,V*);
extern H MS bool mm_aim(void),mm_shooting(void),skate_hidden(void),skate_busy(void);
extern H unsigned char skate_smoke[];
/* The original renderer still decides which groups belong to the pistol.
 * The carry state borrows its holster flag without writing any game flag. */
extern H void *travel_actor(void*);
static bool hanging(void *a){
 return a&&I(a,0x1410)==2&&I(a,0xf4)==17&&P(a,0x1e8);
}
MS bool skate_holster(void){
 if(hanging(travel_actor(P(native_pup,0x60))))return true;
 if(!slide_mode()&&ride.right&&prop.visible&&ride.player&&world_ptr&&world_ptr==ride.world&&
    U(world_ptr,0)==ride.serial&&P(native_pup,0x60)==ride.player&&P(native_pup,0x10)==ride.root&&
    !mm_aim()&&!mm_shooting())return true;
 return skate_hidden();
}
MS bool skate_pose_holster(void){return skate_holster();}
static bool free_hand(void){
 return !mm_aim()&&!mm_shooting()&&!skate_busy()&&!B(skate_smoke,0);
}
enum {SK_AIR=2,SK_LINK=7,SK_CIRCLE=32,SK_SQUARE=128};
static bool same_rider(void*a){
 return a&&world_ptr&&ride.world==world_ptr&&ride.serial==U(world_ptr,0)&&
  ride.player&&P(a,8)==ride.player&&ride.root==pj_visible_root(a);
}
static bool skate_walk(int s){return s==0||s==1||s==12;}
static bool is_rope(void*a){
 return I(a,0x1410)==SK_LINK&&I(a,0x3d8)==3&&P(a,0xc48);
}
static void *skate_pad(void *lo){
 void*d=tri_player_data(lo);return d?P(d,0):0;
}
static void leave_line(void){
 ride.rail=ride.air=ride.edge=ride.flipped=ride.sq=false;
 ride.roll=ride.pitch=ride.tuck=ride.catchTime=ride.edgeOffset=0;
 ride.pushUntil=0;ride.landWait=ride.takeSpeed=0;ride.sidePull=ride.bonus=ride.dropTime=ride.flipTime=0;
}
static bool rope_axis(void*a,V*axis){
 if(!is_rope(a))return false;
 float q=F(a,0xc54);
 if(!finite_(q))return false;
 void *curve=skate_curve(P(a,0xc48));
 if(!curve)return false;
 V d=v(0,0,0);
 skate_eval(curve,q,0,&d);
 d=unit(d);
 if(!(dot(d,d)>.9f&&__builtin_fabsf(d.z)<.73f))return false;
 *axis=d;return true;
}
/* Accelerate along the actual rail tangent, including changes of slope.
 * Endpoints, contact forces and object motion still belong to the level. */
MS void skate_rail_motion(void*a){
 skate_native_interact(a);
 if(slide_mode()||!ride.rail||tri_paused||!same_rider(a)||!is_rope(a)||native_gadgets())return;
 V d,vel;if(!rope_axis(a,&d))return;
 guide_velocity(&vel,ride.player);
 if(dot(d,ride.line)<0)d=scale(d,-1);
 ride.line=d;
 float speed=dot(vel,d);
 if(!finite_(speed))return;
 void*pad=skate_pad(ride.player);
 if(!pad||!(U(pad,0x28)&tri_ability_mask(a,BOARD)))return;
 float target=(U(pad,0x28)&SK_SQUARE)?990.f:ride.cruise;
 /* Keep the walking controller from stalling a mounted rider. Leave
  * the normal component and the engine's curve constraint untouched. */
 float dt=F(clock_state,4);
 if(speed<target*.82f&&speed> -1200&&dt>0&&dt<.15f&&dot(vel,vel)<9.e6f){
  /* Rebuild the speed lost to the walk controller on a catch. */
  float elapsed=F(clock_state,0)-ride.catchTime;
  float rate=(speed<0|| (elapsed>=0&&elapsed<.15f))?7200:3600;
  float delta=clamp(target*.82f-speed,0,clamp(dt,0,.04f)*rate);
  V next=add(vel,scale(d,delta));
  skate_velocity(ride.player,&next);speed+=delta;
 }
 float impulse=clamp((target-speed)*6,0,2200);
 if(impulse>0){V acc=scale(d,impulse);board_native_accel(ride.player,&acc);}
}
static bool road(V at){
 float z=at.z;
 return native_drop(&at,17,-31,false)&&finite_(at.z)&&__builtin_fabsf(at.z-z)<15;
}
/* Find the open side at both trucks and bisect the boundary. Refuse
 * corners, a head-on drop, steep banks or a gap below the rider. */
static void edge_check(void*a){
 ride.edge=false;ride.sidePull=ride.edgeOffset=0;
 if(!ride.contact||ride.phase<.95f||ride.normal.z<.93f||!P(ride.player,0x138))return;
 void *pad=skate_pad(ride.player);
 if(!pad||!(U(pad,0x28)&SK_CIRCLE)||!(U(pad,0x28)&tri_ability_mask(a,BOARD)))return;
 const float*m=(float*)((char*)P(ride.player,0x138)+64);
 V p=col(m,3),f=unit(v(m[0],m[1],0)),side=v(-f.y,f.x,0),vel;
 if(!(dot(p,p)<1.e16f&&dot(f,f)>.9f))return;
 p.z-=ride.height;
 guide_velocity(&vel,ride.player);
 if(!(dot(vel,f)>180&&dot(vel,vel)<4.e6f))return;
 float dist[2];int open=0;
 for(int k=0;k<2;k++){
  V q=add(p,scale(f,k?32:-32));
  if(!road(q))return;
  bool l=road(add(q,scale(side,42))),r=road(add(q,scale(side,-42)));
  if(l==r)return;
  int sign=l?-1:1;if(open&&sign!=open)return;
  open=sign;
  float lo=0,hi=42;
  for(int i=0;i<4;i++){
   float mid=.5f*(lo+hi);
   if(road(add(q,scale(side,mid*sign))))lo=mid;else hi=mid;
  }
  dist[k]=(lo+hi)*.5f;
 }
 float slope=(dist[1]-dist[0])/64.f,at=.5f*(dist[0]+dist[1]);
 if(__builtin_fabsf(slope)>.32f||at>36)return;
 float toward=dot(vel,side)*open;
 float target=clamp((at-12)*7+slope*dot(f,vel),-210,165);
 ride.sidePull=open*clamp((target-toward)*10,-2600,1450);
 ride.edgeOffset=open*clamp(at-14,-9,15);
 ride.edge=true;ride.edgeSign=open;ride.stroke=0;ride.pending=false;
}
static void line_land(float now,bool trick){
 ride.landWait=ride.takeSpeed=0;ride.air=false;ride.pitch=ride.tuck=ride.roll=0;
 ride.catchTime=now;ride.bonus=trick?1.f:0;
 ride.flipTime=0;ride.flipped=false;
}
/* The jump owner can switch to either gait in the same update as
 * touchdown. Verify actual support again before re-entering slide.
 * Do not modify the actor position or synthesize a floor over a gap. */
static bool roll_in(void *a,void *lo){
 if(!P(lo,0x138))return false;
 const float*m=(const float*)((char*)P(lo,0x138)+64);
 V p=col(m,3),f=unit(v(m[0],m[1],0)),vel;
 if(!(dot(p,p)<1.e16f&&dot(f,f)>.9f))return false;
 guide_velocity(&vel,lo);
 if(!(dot(vel,vel)<1.6e7f&&vel.z<200))return false;
 float h=ride.contact?ride.height:75.f;
 V sole=p;sole.z-=h;
 V q=sole;
 if(!native_drop(&q,20,-22,false)||!finite_(q.z)||__builtin_fabsf(q.z-sole.z)>19)return false;
 if(!road(add(q,scale(f,31)))&&!road(sub(q,scale(f,31))))return false;
 float forward=dot(f,vel);
 if(forward< -70)return false;
 float along=clamp(forward,0,1190);
 /* A landing animation can zero horizontal velocity for one frame.
  * Give a moving ollie a modest roll-out, never a full speed relaunch. */
 if(along<215)along=clamp(ride.takeSpeed*.55f,215,410);
 V roll=scale(f,along);
 if(forward>150){
  V side=v(-f.y,f.x,0);
  roll=add(roll,scale(side,clamp(dot(side,vel),-110,110)));
 }
 skate_state(a,SLIDE,13);
 if(I(a,0x1410)!=SLIDE)return false;
 /* SetSlyState changes heading and launches at speed 1000. Match that
  * heading when the stick turned, and never replay a falling Z speed. */
 if(P(lo,0x138)){
  const float *n=(const float*)((char*)P(lo,0x138)+64);
  V heading=unit(v(n[0],n[1],0));
  if(dot(heading,heading)>.9f&&dot(heading,roll)<.9f*along)roll=scale(heading,along);
 }
 roll.z=0;
 skate_velocity(lo,&roll);
 ride.contact=true;ride.height=p.z-q.z;ride.normal=v(0,0,1);
 return true;
}
/* Wrap the transition pass, once per player input update. Only rejoin
 * slide after a mounted jump lands in the ordinary on-foot state. */
MS void skate_transitions(void *a){
 /* The native transition reads the same assigned button. Do not consume
  * Square, force a remount, or change the actor state when switching. */
 if(slide_mode()){clear_skate();skate_native_transitions(a);return;}
 int prior=a?I(a,0x1410):-1;
 bool walk=a&&(skate_walk(prior))&&P(native_pup,0x60)==P(a,8)&&P(native_pup,0x10);
 if(!a||!world_ptr||(!ride.player&&prior!=SK_LINK&&!walk)){
  skate_native_transitions(a);return;
 }
 bool mine=same_rider(a);
 if((!mine&&!is_rope(a)&&!walk)||a!=pj_actor()){
  skate_native_transitions(a);return;
 }
 if(tri_paused||native_gadgets()||native_shop()||native_debug_menu()){
  skate_native_transitions(a);return;
 }
 void *lo=P(a,8),*pad=skate_pad(lo);
 unsigned keys=pad?U(pad,0x28):0;
 float now=F(clock_state,0);
 bool enabled=finite_(now)&&!in_safehouse&&!native_replay()&&!native_cutscene()&&!I(a,0x15fc);
 unsigned mask=enabled?tri_ability_mask(a,BOARD):0;
 bool use=(keys&mask)&&skate_power(a)>0;
 bool take=mine&&use&&(prior==SLIDE||ride.rail)&&ride.phase>.16f;
 V before=v(0,0,0);
 if(take||(mine&&ride.air))guide_velocity(&before,lo);
 if(mine&&ride.air&&dot(before,before)<9.e6f&&before.x*before.x+before.y*before.y>10000)
  ride.approach=v(before.x,before.y,0);
 bool square=(keys&SK_SQUARE)!=0;
 /* The feet pass may be skipped on the first frames after a landing.
  * Read early so the on-foot controller cannot steal a fresh stroke.
  * push_input uses elapsed game time, so the second sample adds no time. */
 if(use&&mine&&prior==SLIDE&&!ride.air&&!ride.rail&&!ride.edge)push_input(lo);
 if(use&&mine&&square&&(ride.air||ride.rail||ride.edge))tri_forget_press(pad,SK_SQUARE);
 skate_native_transitions(a);
 if(!world_ptr||P(a,8)!=lo||I(a,0x15fc)||a!=pj_actor()){
  if(mine)hide();
  return;
 }
 int next=I(a,0x1410);
 if(skate_walk(next)&&!(mine&&use&&(ride.air||ride.rail))){
  if(mine)leave_line();
  if(mask&&P(native_pup,0x60)==lo&&P(native_pup,0x10)&&free_hand()){
   if(start_board(a))ride.carry=ride.right;
  }else if(mine&&ride.carry)hide();
  return;
 }
 if(mine)ride.carry=false;
 if(!use){
  if(mine)leave_line();
  return;
 }
 int state=I(a,0x1410);
 V tangent;
 if(is_rope(a)&&rope_axis(a,&tangent)&&P(lo,0x138)){
  if(!mine){
   if(!start_board(a))return;
   ride.phase=1;
  }
  if(!ride.rail){
   ride.carry=false;
   V vel;guide_velocity(&vel,lo);
   /* A falling velocity projected onto an uphill rope can point
    * backwards. Select the direction using horizontal travel before
    * native attachment, which may already have stopped the player. */
   V planar=ride.air?ride.approach:v(vel.x,vel.y,0);
   float speed=dot(planar,tangent);
   if(!finite_(speed))return;
   V dir=col((float*)((char*)P(lo,0x138)+64),0);
   if((__builtin_fabsf(speed)>90?speed:dot(v(dir.x,dir.y,0),tangent))<0)tangent=scale(tangent,-1);
   ride.cruise=clamp(__builtin_fabsf(speed),615,910);
   ride.line=tangent;
   bool trick=ride.air&&ride.flipped&&now-ride.flipTime>=.36f;
   line_land(now,trick);if(trick)ride.cruise+=85;
   ride.pushUntil=0;ride.edge=false;ride.rail=true;ride.phase=1;ride.stroke=0;
  }
  ride.sq=square;return;
 }
 if(!mine)return;
 if(state==SK_AIR&&(take||ride.air)){
  if(!ride.air){
   V jump;guide_velocity(&jump,lo);
   if(!(dot(before,before)<6.e6f&&dot(jump,jump)<9.e6f))return;
   bool boost=ride.rail||ride.edge;
   leave_line();ride.air=true;ride.dropTime=now;ride.phase=1;ride.stroke=0;
   ride.sq=square;
   /* Keep the engine's vertical launch. Protect invulnerable falls,
    * rolls off a drop and a stationary launch from a synthetic boost. */
   float s=sqrt_(before.x*before.x+before.y*before.y);
   ride.takeSpeed=s;ride.approach=v(before.x,before.y,0);
   if(jump.z>100&&s>145){
    float ratio=clamp(s+(boost?95:0),0,1190)/s;
    V launch=v(before.x*ratio,before.y*ratio,jump.z);
    skate_velocity(lo,&launch);
   }
  }
  float age=now-ride.dropTime;
  if(age<0||age>3.5f){leave_line();return;}
  if(square&&!ride.sq&&!ride.flipped&&age<.46f){
   ride.flipTime=now;ride.flipped=true;
  }else if(square&&!ride.sq&&age>=.46f){
   ride.pushUntil=now+.32f;
  }
  ride.sq=square;
  return;
 }
 if((ride.air||ride.rail)&&(skate_walk(state)||state==SLIDE)){
  if(square&&!ride.sq)ride.pushUntil=now+.32f;
  ride.sq=square;
  if(state!=SLIDE&&!roll_in(a,lo)){
   if(!ride.landWait)ride.landWait=now+.14f;
   if(now>=ride.landWait)leave_line();
   return;
  }
  bool trick=ride.air&&ride.flipped&&now-ride.flipTime>=.36f;
  line_land(now,trick);ride.rail=false;ride.phase=1;
  /* Consume a late tap once, even if Square is up at touchdown.
   * A held push starts a fresh cycle without a release/repress. */
  ride.sample=now;ride.pending=false;ride.down=square;
  ride.stroke=(square||(ride.pushUntil>0&&now<=ride.pushUntil))?.0001f:0;
  ride.pushUntil=0;
 }else if(state!=SLIDE)leave_line();
}
