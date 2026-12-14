/* Active Carmelita radio party only. Keep the game's A8/C2 jobs,
 * control switching, combat, navigation regions and recovery handling. */
extern H MS void *mv_murray(void*);
extern H MS bool gang_member(void*),gang_recover(void*);
extern H MS void gang_plan(void*),gang_assign(void*,void*,const OBVec3*);
extern H MS bool gang_nav(void*,const OBVec3*,const OBVec3*,void*);
extern H unsigned char gang_state[];
static bool party_murray(void *actor,void *leader){
 if(!actor||!leader||!world_ptr||!B(gang_state,0x68)||
    U(gang_state,0)!=U(world_ptr,0)||U(gang_state,0x64)!=3)return false;
 void *lo=P(actor,8);
 return lo&&lo!=leader&&gang_member(lo)&&gang_member(leader)&&
        B(lo,0x92)&&B(leader,0x92)&&mv_murray(lo)==actor;
}
extern H MS void gang_motion(void*,bool,bool),gang_face(void*,float);
extern H MS void *gang_find(void*,int);
static struct {
 void *job,*actor,*leader,*child;
 unsigned serial;
 float tick,since,remaining,angle;
 OBVec3 anchor;
 bool retry,steer;
} trail;
MS void gang_start(void *actor,void *leader,const OBVec3 *offset){
 const OBVec3 rear={-275,0,0};
 bool m=party_murray(actor,leader);
 if(m||actor==trail.actor)trail.job=0;
 gang_assign(actor,leader,m?&rear:offset);
}
/* The leader can be moving too. Measure Murray's approach to the previous
 * target so matching a running leader does not look like a blocked path. */
static void progress(OBVec3 target,float gap,float now){
 trail.anchor=target;trail.remaining=gap;trail.since=now;
}
/* A ground turn is allowed only where there is room for the next stride.
 * Leave stairs, ledges, obstructed routes and jumps to the normal follower. */
static bool walk_clear(OBVec3 self,OBVec3 target,float gap){
 if(ab(self.z-target.z)>130||!line(self,target,95))return false;
 OBVec3 delta=scale(sub(target,self),1/gap);
 delta.z=0;
 for(int i=1;i<=2;i++){
  OBVec3 q=add(self,scale(delta,95*i));
  if(!on_floor(&q,60,-80)||ab(q.z-self.z)>55||!footprint(q,55))return false;
 }
 trail.angle=heading(delta);
 return ob_finite(trail.angle);
}
/* Called only after the engine has mixed Murray's ground walk/run. Preserve
 * the local gait velocity, animation and collision response. Check the live
 * job stack again in case the AI switched to attack in this same frame. */
MS void gang_gait(void *actor,bool aim,bool moving){
 gang_motion(actor,aim,moving);
 float age=F(clock_state,0)-trail.tick;
 if(!trail.job||actor!=trail.actor||!trail.steer||!(age>=0&&age<.14f)||
    !world_ptr||trail.serial!=U(world_ptr,0)||scene_rebuild||in_safehouse||
    native_player(world_ptr)!=trail.leader)return;
 void *job=gang_find(actor,0xc2);
 if(job!=trail.job||I(job,0x78)||P(job,0x48)!=trail.child||
    P(job,0x58)!=trail.leader||!party_murray(actor,trail.leader))return;
 OBVec3 v=*(OBVec3*)((char*)actor+0x14);
 if(finite3(v)&&v.x*v.x+v.y*v.y>100)
  gang_face(P(actor,8),trail.angle-heading(v));
}
/* Hand the ordinary companion recovery job a checked landing. Never write
 * a transform directly. Reject a dock edge, roof, wall, or another member. */
static bool regroup(void *job,OBVec3 self,OBVec3 target){
 void *lead=native_actor(trail.leader);
 if(!lead||I(lead,0xf4)!=-1||I(trail.actor,0xf4)!=-1)return false;
 float back=heading(sub(self,target));
 for(int i=0;i<8;i++){
  int turn=(i+1)/2;
  OBVec3 q=add(target,scale(direction(back+(i%2?turn:-turn)*.78539816f),275));
  if(!on_floor(&q,85,-120)||ab(q.z-target.z)>80||
     !line(target,q,95)||!footprint(q,85))continue;
  int k=0;
  for(;k<4;k++){
   void *member=P(gang_state,8+8*k);
   if(member&&member!=trail.leader&&member!=P(trail.actor,8)&&
      B(member,0x92)&&distance(q,pos(member))<170)break;
  }
  if(k==4){
   *(OBVec3*)((char*)job+0x94)=q;
   return true;
  }
 }
 return false;
}
MS bool gang_refresh(void *job){
 if(gang_recover(job)){
  if(job==trail.job)trail.job=0;
  return true;
 }
 void *actor=P(job,0x38),*leader=P(job,0x58),*child=P(job,0x48);
 float now=F(clock_state,0);
 if(I(job,0x78)||!child||!party_murray(actor,leader)||scene_rebuild||
    in_safehouse||native_player(world_ptr)!=leader||!ob_finite(now)){
  if(job==trail.job)trail.job=0;
  return false;
 }
 unsigned serial=U(world_ptr,0);
 float dt=now-trail.tick;
 bool fresh=job!=trail.job||actor!=trail.actor||leader!=trail.leader||
            child!=trail.child||serial!=trail.serial||dt<0||dt>.45f;
 if(!fresh&&dt<.095f)return false;
 OBVec3 target=pos(leader),self=pos(P(actor,8));
 if(!finite3(target)||!finite3(self)){trail.job=0;return false;}
 float gap=distance(self,target);
 if(!ob_finite(gap)){trail.job=0;return false;}
 if(fresh){
  trail.job=job;trail.actor=actor;trail.leader=leader;
  trail.serial=serial;trail.child=child;trail.retry=false;
 }
 trail.tick=now;trail.steer=false;
 if(fresh||gap<=355||distance(self,trail.anchor)<trail.remaining-48)
  progress(target,gap,now);
 if(gap<=355)trail.retry=false;
 float stalled=now-trail.since;
 if(stalled>=.48f)trail.retry=true;
 if(trail.retry){
  if(stalled>=1.42f){
   if(regroup(job,self,target)){trail.job=0;return true;}
   progress(target,gap,now);
  }
  trail.steer=walk_clear(self,target,gap);
 }
 /* Hold the shorter slot until he gets back. Flipping offsets at a
  * single threshold used to send him back as soon as he caught up. */
 float slot=F(job,0x60);
 float desired=trail.retry?0:(gap>550||(slot==-185&&gap>380)?-185:-275);
 float predict=trail.retry?0:.065f;
 if(slot!=desired||F(job,0x80)!=predict||
    distance(target,*(OBVec3*)((char*)job+0x6c))>95){
  F(job,0x60)=desired;
  F(job,0x80)=predict;
  gang_plan(job);
 }
 return false;
}
/* The same-region planner normally falls back to a zero-length route
 * when the trailing slot is outside the mesh. Try reachable points
 * closer to the leader first, still using native pathfinding. */
MS bool gang_path(void *region,const OBVec3 *from,const OBVec3 *goal,void *curve,void *job){
 if(gang_nav(region,from,goal,curve))return true;
 void *actor=P(job,0x38);
 if(!actor||curve!=(char*)actor+0x2c0||!party_murray(actor,P(job,0x58)))return false;
 OBVec3 leader=*(OBVec3*)((char*)job+0x6c);
 if(!finite3(leader)||!finite3(*goal))return false;
 OBVec3 near=add(leader,scale(sub(*goal,leader),.5f));
 return gang_nav(region,from,&near,curve)||gang_nav(region,from,&leader,curve);
}
