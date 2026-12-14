/* Jetpack movement for the two borrowed officer roots. This controller uses
 * the game's collision queries and the appended original Sly3 clips. It
 * never moves a cuffed guard, changes native jobs, or teleports an officer. */
static float flight_distance(OBVec3 a,OBVec3 b){OBVec3 d=sub(a,b);return root(d.x*d.x+d.y*d.y+d.z*d.z);}
/* Body intervals, rather than distances between feet, keep two officers
 * apart during every phase, including a moving peer below a landing. */
static bool flight_peer_clear(OBVec3 a,OBVec3 b,int i){
 const Officer*peer=team.officer+1-i;
 if(!finite3(a)||!finite3(b)||!finite3(peer->pos))return false;
 OBVec3 p=sub(a,peer->pos),d=sub(b,a);const float radius=400,height=470;
 float oldplanar=p.x*p.x+p.y*p.y;
 if(oldplanar<radius*radius&&ab(p.z)<height){
  float slope=(p.x*d.x+p.y*d.y)/(radius*radius)+p.z*d.z/(height*height);
  float travel=(d.x*d.x+d.y*d.y)/(radius*radius)+d.z*d.z/(height*height);
  return travel<.0000001f||slope>=0; /* Existing contact may separate. */
 }
 float lo=0,hi=1;
 if(ab(d.z)<.00001f){if(ab(p.z)>=height)return true;}
 else {
  float z0=(-height-p.z)/d.z,z1=(height-p.z)/d.z;
  if(z0>z1){float tmp=z0;z0=z1;z1=tmp;}
  lo=max(lo,z0);hi=min(hi,z1);if(lo>hi)return true;
 }
 float planar=d.x*d.x+d.y*d.y;
 float t=planar>.00001f?-(p.x*d.x+p.y*d.y)/planar:lo;
 t=max(lo,min(hi,t));float x=p.x+d.x*t,y=p.y+d.y*t;
 return x*x+y*y>=radius*radius;
}
static bool air_corridor(OBVec3 a,OBVec3 b){
 if(!finite3(a)||!finite3(b))return false;
 OBVec3 d=sub(b,a);float planar=root(d.x*d.x+d.y*d.y);
 /* Original flight poses reach 450 high and 184 laterally, including the
  * retained whole-rig hover bob. Probe the whole body, not only its feet. */
 OBVec3 side=planar>.01f?(OBVec3){-d.y/planar*200,d.x/planar*200,0}:(OBVec3){200,0,0};
 OBVec3 front={-side.y,side.x,0};
 OBVec3 diag1=scale(add(side,front),.70710678f),diag2=scale(sub(side,front),.70710678f);
 const OBVec3 edges[9]={{0,0,0},side,scale(side,-1),front,scale(front,-1),diag1,scale(diag1,-1),diag2,scale(diag2,-1)};
 const float heights[3]={18,235,470};
 for(int k=0;k<3;k++)for(int j=0;j<9;j++){
  OBVec3 offset=add(edges[j],(OBVec3){0,0,heights[k]});
  OBVec3 start=add(a,offset),end=add(b,offset);
  if(!native_clear(&start,&end))return false;
 }
 return true;
}
static OBVec3 formation(OBVec3 player,int i){
 void*r=P(police,0x10);float h=0;
 if(r){void**x=P(r,0x110);if(x&&(uintptr_t)P(r,0x118)>=(uintptr_t)x+sizeof(void*)&&(uintptr_t)P(r,0x120)>=(uintptr_t)P(r,0x118)&&x[0]){
  const float*m=(const float*)x[0]+16;if(ob_finite(m[0])&&ob_finite(m[1]))h=native_atan2(m[1],m[0]);
 }}
 OBVec3 f=direction(h),side={-f.y,f.x,0};return add(sub(player,scale(f,280)),scale(side,i?260:-260));
}
static bool flight_landing(OBVec3 player,int i,OBVec3 preferred,OBVec3*out){
 const OBVec3 offsets[8]={{0,0,0},{110,0,0},{-110,0,0},{0,110,0},{0,-110,0},{155,155,0},{-155,-155,0},{155,-155,0}};
 const Officer*peer=team.officer+1-i;
 for(int k=0;k<8;k++){
  OBVec3 q=add(preferred,offsets[k]);
  if(!on_floor(&q,180,-420)||ab(q.z-player.z)>280||!footprint(q,75))continue;
  if(distance(q,peer->pos)<430&&ab(q.z-peer->pos.z)<470)continue;
  OBVec3 hover=add(q,(OBVec3){0,0,220});
  if(!air_corridor(q,hover))continue;
  *out=q;return true;
 }
 return false;
}
static void flight_probe(OfficerFlight*f,OBVec3 player,int i){
 OBVec3 preferred=formation(player,i);
 OBVec3 offset=sub(preferred,player);
 for(unsigned n=0;n<f->alternative;n++)offset=(OBVec3){-offset.y,offset.x,0};
 preferred=add(player,offset);
 f->landable=flight_landing(player,i,preferred,&f->land);
 f->hover=f->landable?add(f->land,(OBVec3){0,0,220}):add(preferred,(OBVec3){0,0,190});
 f->probe=.35f;
}
static bool flight_step(Officer*o,int i,OBVec3 goal,float speed,float dt){
 float d=flight_distance(o->pos,goal);if(d<.1f)return true;
 float step=min(d,max(0,speed)*dt);
 OBVec3 next=add(o->pos,scale(sub(goal,o->pos),step/d));
 if(!flight_peer_clear(o->pos,next,i))return false;
 if(!air_corridor(o->pos,next))return false;
 if(distance(o->pos,next)>.05f)o->heading=heading(sub(next,o->pos));
 o->pos=next;return true;
}
static bool begin_flight(Officer*o,int i,OBVec3 player){
 if(o->slot>=0||o->cleanup_pending||ob_clip_length(OB_TAKEOFF)<=0||ob_clip_length(OB_FLY)<=0||ob_clip_length(OB_LAND)<=0)return false;
 OBVec3 hover=add(o->pos,(OBVec3){0,0,220});
 if(!air_corridor(o->pos,hover)||!flight_peer_clear(o->pos,hover,i))return false;
 clear_target(o);OfficerFlight*f=flight+i;zero(f,sizeof(*f));
 f->phase=1;f->start=o->pos;f->hover=hover;f->age=0;
 set_clip(o,OB_TAKEOFF);trace(T_FLY,"Officer starting original jetpack takeoff");
 (void)player;return true;
}
/* Keep a detour until its corners are reached. A direct step every frame
 * would pull us back under the same eave. Try one route per tick, and
 * recheck the actual swept body and partner on every step. */
static bool fly_clear(OBVec3 a,OBVec3 b,int i){
 return flight_peer_clear(a,b,i)&&air_corridor(a,b);
}
static bool fly_route(OfficerFlight*f,OBVec3 from,int i){
 OBVec3 goal=f->hover;
 OBVec3 dir=direction(heading(sub(goal,from))),side={-dir.y,dir.x,0};
 unsigned k=f->trial++;
 /* The first lanes run beside the obstacle or above it. When starting
  * under a lip, retreat first so there's room to pass over the roof. */
 unsigned kind=k%5;
 float span=480+360*(k/5);
 float sign=((kind+i)&1)?1.f:-1.f;
 OBVec3 a=from,b=goal;
 f->corner=0;
 if(kind<2){
  OBVec3 shift=scale(side,sign*span);
  a=add(from,shift);b=add(goal,shift);
 }else{
  if(kind==3)a=sub(a,scale(dir,460));
  if(kind==4)a=sub(a,scale(dir,860));
  float z=max(from.z,goal.z)+span;
  if(z>max(goal.z+1700,from.z+480))z=max(goal.z+1700,from.z+480);
  if(kind!=2){
   if(!fly_clear(from,a,i))return false;
   f->via[f->corner++]=a;from=a;
  }
  a.z=b.z=z;
 }
 if(!fly_clear(from,a,i)||!fly_clear(a,b,i)||!fly_clear(b,goal,i))return false;
 f->via[f->corner++]=a;f->via[f->corner++]=b;
 f->count=f->corner;f->corner=0;f->trial=0;f->anchor=goal;
 return true;
}
static void fly_follow(Officer*o,int i,float dt){
 OfficerFlight*f=flight+i;
 if(f->count&&flight_distance(f->anchor,f->hover)>620)f->count=0;
 if(f->count){
  OBVec3 next=f->via[f->corner];
  if(flight_step(o,i,next,920,dt)){
   if(flight_distance(next,o->pos)<1&&++f->corner==f->count)f->count=0;
   return;
  }
  f->count=0;
 }
 float d=flight_distance(o->pos,f->hover);
 if(d<.1f)return;
 OBVec3 ahead=add(o->pos,scale(sub(f->hover,o->pos),min(1,200/d)));
 if(fly_clear(o->pos,ahead,i)&&flight_step(o,i,f->hover,min(1100,max(220,d*2.6f)),dt)){
  f->trial=0;return;
 }
 if(fly_route(f,o->pos,i))return;
 if(f->trial>=20){
  /* A formation slot against a wall may be unreachable from any side. */
  f->trial=0;f->alternative=(f->alternative+1)%4;f->probe=0;
 }
}
static bool flight_tick(Officer*o,int i,float dt,OBVec3 player){
 OfficerFlight*f=flight+i;if(!f->phase)return false;
 if(o->slot>=0||o->cleanup_pending){zero(f,sizeof(*f));return false;}
 f->age+=dt;
 if(f->phase==1){
  float duration=max(ob_clip_length(OB_TAKEOFF),.25f),u=min(f->age/duration,1);
  u=u*u*(3-2*u);OBVec3 next=add(f->start,(OBVec3){0,0,220*u});
  if(air_corridor(o->pos,next)&&flight_peer_clear(o->pos,next,i))o->pos=next;
  else {f->land=f->start;f->start=o->pos;f->phase=3;f->age=0;set_clip(o,OB_LAND);return true;}
  set_clip(o,OB_TAKEOFF);
  if(f->age>=duration){f->phase=2;f->age=0;f->probe=0;set_clip(o,OB_FLY);}
  return true;
 }
 if(f->phase==3){
  /* Recheck the surface as well as the descent corridor. A disappearing
   * platform or newly obstructed landing returns to flight. */
  OBVec3 surface=f->land;
  if(!on_floor(&surface,45,-70)||ab(surface.z-f->land.z)>35||!footprint(surface,75)){
   f->phase=2;f->age=0;f->probe=0;set_clip(o,OB_FLY);return true;
  }
  f->land=surface;
  float duration=max(ob_clip_length(OB_LAND),.3f),u=min(f->age/duration,1);
  u=u*u*(3-2*u);OBVec3 next=add(f->start,scale(sub(f->land,f->start),u));
  if(!air_corridor(o->pos,next)||!flight_peer_clear(o->pos,next,i)){
   f->phase=2;f->age=0;f->probe=0;set_clip(o,OB_FLY);return true;
  }
  o->pos=next;set_clip(o,OB_LAND);
  if(f->age>=duration){zero(f,sizeof(*f));o->blocked=0;set_clip(o,OB_IDLE);trace(T_TOUCHDOWN,"Officer landed; ground defense resumed");}
  return true;
 }
 f->probe-=dt;if(f->probe<=0)flight_probe(f,player,i);
 set_clip(o,OB_FLY);
 fly_follow(o,i,dt);
 if(!f->count&&f->landable&&flight_distance(o->pos,f->hover)<32&&distance(player,f->land)<850
    &&air_corridor(o->pos,f->land)&&flight_peer_clear(o->pos,f->land,i)){
  f->phase=3;f->age=0;f->start=o->pos;set_clip(o,OB_LAND);
  trace(T_DESCEND,"Officer approaching a checked landing with the original landing animation");
 }
 return true;
}
