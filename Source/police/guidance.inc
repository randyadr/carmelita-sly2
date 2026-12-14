/* UpdateAim and ThrowShot use separate traces. Acquire on the actual
 * shoulder ray, then revalidate at launch, independently of HUD timing. */
#include "officers.h"
extern H MS void *guide_trace(const OBVec3*,const OBVec3*,float*);
extern H MS OBVec3 *guide_center(OBVec3*,void*),*guide_velocity(OBVec3*,void*);
extern H MS void *guide_clue(const OBVec3*,const OBVec3*,float*);
static struct {
    void *guard,*player,*world,*root;
    uint32_t frame,serial;
    OBVec3 eye,axis,point;
    uint32_t generation;
} ray;
static OBVec3 delta3(OBVec3 a,OBVec3 b){return (OBVec3){a.x-b.x,a.y-b.y,a.z-b.z};}
static float product3(OBVec3 a,OBVec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static float sq3(OBVec3 v){return product3(v,v);}
static void *current_guard(void){
    if(!ray.guard||!world_ptr||world_ptr!=ray.world||
       U(world_ptr,0)!=ray.serial||U(native_pup,0x6c)!=ray.serial||
       P(native_pup,0x60)!=ray.player||P(native_pup,0x10)!=ray.root||
       (uint32_t)native_frame-ray.frame>5u)return 0;
    return ray.guard;
}
static size_t guard_count(OBVector *v){
    if(!v||!v->begin)return 0;
    uintptr_t bytes=(uintptr_t)v->end-(uintptr_t)v->begin;
    return bytes%8||bytes>4096*8?0:bytes/8;
}
static bool guard_point(void *g,OBVec3 *p){
    if(!g)return false;
    void *body=P(g,0);
    if(!body||!B(body,0x92)||B(body,0x91)||B(body,0xb8)||
       I(g,0x204)<=0||(U(g,0x150)&0x80)||native_guard(body)!=g)return false;
    guide_center(p,body);p->z+=30.f;
    return true;
}
static bool owns_hit(void *hit,void *g){
    void *owner=P(hit,0xd8);
    for(int i=0;owner&&i<12;i++,owner=P(owner,0x10))
        if(owner==P(g,0)||native_guard(owner)==g)return true;
    return false;
}
typedef struct {void *g;float score;OBVec3 center;} Pick;
MS void *guide_camera(const OBVec3 *a,OBVec3 *b,float *fraction){
    ray.generation++;void *prev=current_guard();ray.guard=0;ray.world=0;
    void *hit=guide_trace(a,b,fraction);
    if(!world_ptr||!a||!b||!fraction||!P(native_pup,0x60)||!P(native_pup,0x10)||
       U(world_ptr,0)!=U(native_pup,0x6c))return hit;
    OBVec3 forward=delta3(*b,*a);
    float limit=sq3(forward);
    if(!(limit>1.f&&limit<1.e9f))return hit;
    float len=__builtin_sqrtf(limit);
    ray.eye=*a;ray.axis=(OBVec3){forward.x/len,forward.y/len,forward.z/len};
    ray.frame=(uint32_t)native_frame;ray.world=world_ptr;ray.serial=U(world_ptr,0);
    ray.player=P(native_pup,0x60);ray.root=P(native_pup,0x10);
    /* Direct guards retain priority. Leave the native clue trace intact. */
    if(hit){
        void *owner=P(hit,0xd8);
        for(int i=0;owner&&i<12;i++,owner=P(owner,0x10))
            if(native_guard(owner))return hit;
    }
    OBVector *v=native_guards();size_t n=guard_count(v);
    Pick top[4];int used=0;
    for(size_t i=0;i<n;i++){
        void *g=((void**)v->begin)[i];OBVec3 c;
        if(!guard_point(g,&c))continue;
        OBVec3 d=delta3(c,*a);float depth=product3(d,ray.axis),r2=sq3(d);
        if(!(depth>1.f&&r2<limit&&r2<3500.f*3500.f))continue;
        float error=(r2-depth*depth)/r2;
        /* ~18 degrees to acquire, ~24 to retain. Rank by angle, with a
         * small near preference and a bias against rapid target changes. */
        if(!(error>=-.0001f&&error<(g==prev?.165f:.095f)))continue;
        float score=error*(g==prev?.50f:1.f)+r2*2.e-10f;
        int j=used;
        while(j&&top[j-1].score>score){if(j<4)top[j]=top[j-1];j--;}
        if(j<4){top[j]=(Pick){g,score,c};if(used<4)used++;}
    }
    if(!used)return hit;
    float clue=1.f;
    if(guide_clue(a,b,&clue)&&(!hit||clue<*fraction))return hit;
    for(int j=0;j<used;j++){
        float f=1.f;void *h=guide_trace(a,&top[j].center,&f);
        if(h&&!owns_hit(h,top[j].g))continue;
        ray.guard=top[j].g;ray.point=top[j].center;
        /* b is UpdateAim's local endpoint, not a camera transform. This
         * also updates the point copied when the shot animation starts. */
        *b=top[j].center;*fraction=f;return h;
    }
    return hit;
}
MS void *guide_identify(void *owner){
    void *g=native_guard(owner);
    if(g&&ray.world&&ray.world==world_ptr&&guard_point(g,&ray.point))ray.guard=g;
    return g;
}
MS void *guide_release(const OBVec3 *origin,OBVec3 *end,float *fraction){
    void *g=current_guard();
    if(g&&origin&&end&&aim_shoulder_eligible(ray.player)){
        OBVector *v=native_guards();size_t n=guard_count(v);
        for(size_t i=0;i<n;i++)if(((void**)v->begin)[i]==g){
            OBVec3 center,vel;
            if(!guard_point(g,&center))break;
            OBVec3 offset=delta3(center,ray.eye);
            float d=product3(offset,ray.axis),r2=sq3(delta3(center,*origin));
            if(!(d>0.f&&d*d>.81f*sq3(offset)&&r2>1.f&&r2<3000.f*3000.f))break;
            guide_velocity(&vel,P(g,0));
            float flight=__builtin_sqrtf(r2)/1300.f;
            if(flight>.28f)flight=.28f;
            float speed2=sq3(vel);
            if(!(speed2>=0.f&&speed2<1600.f*1600.f))vel=(OBVec3){0};
            else if(speed2*flight*flight>72.f*72.f)flight=72.f/__builtin_sqrtf(speed2);
            *end=(OBVec3){center.x+vel.x*flight,center.y+vel.y*flight,center.z+vel.z*flight};
            break;
        }
    }
    return guide_trace(origin,end,fraction);
}

/* UpdateAim clears the shoulder cross and the stock LO lock after tracing.
 * Publish the actual tracked point AFTER that reset at both update sites.
 * Leave the stock LO lock clear. That path bypasses the shoulder shot
 * trace and can hold an unvalidated object over the windup. */
extern H MS void guide_native_update(void*,void*);
extern H MS OBVec3 *guide_project(OBVec3*,void*,const OBVec3*);
extern H MS float guide_blend(void*);
extern H unsigned char guide_cm[],guide_aiming;
extern H float guide_heading;
extern H OBVec3 guide_position;
MS void guide_update(void *world,void *player){
    uint32_t before=ray.generation;
    guide_native_update(world,player);
    if(before==ray.generation){ray.guard=0;return;}
    if(!current_guard()||world!=ray.world||player!=ray.player)return;
    OBVec3 target=delta3(ray.point,ray.eye),ndc;
    if(!(product3(target,ray.axis)>1.f&&sq3(target)<3500.f*3500.f)){
        ray.guard=0;return;
    }
    guide_position=ray.point;
    if(target.x*target.x+target.y*target.y>1.f)
        guide_heading=native_atan2(target.y,target.x);
    aim_shoulder_target=1;
    guide_project(&ndc,guide_cm,&ray.point);
    if(ndc.z>0.f&&__builtin_fabsf(ndc.x)<1.f&&__builtin_fabsf(ndc.y)<1.f){
        cross_ndc[0]=ndc.x;cross_ndc[1]=ndc.y;
    }
}
static float correction(float err,float gain,float cap){
    if(!(err>-.6f&&err<.6f))return 0.f;
    float d=err*gain;
    return d>cap?cap:d< -cap?-cap:d;
}
/* CPFOLLOW uses the azimuth/elevation of the vector from focus to eye.
 * Its yaw moves with view yaw, but its elevation is reversed. Apply the
 * error before the original shoulder offset and camera collision solve. */
MS float guide_follow(void *player,float *angles,const void *joy){
    float blend=guide_blend(player);
    if(!(blend>0.f&&blend<=1.f)||!guide_aiming||!current_guard()||
       player!=ray.player||(uint32_t)native_frame-ray.frame>1u)return blend;
    float strength=1.f;
    if(joy){
        float input=F(joy,0x14);
        if(input>.18f)strength=(.55f-input)/.37f;
        if(!(strength>0.f)||__builtin_fabsf(F(joy,0x20))>.001f||
           __builtin_fabsf(F(joy,0x24))>.001f)return blend;
    }
    OBVec3 a=ray.axis,b=delta3(ray.point,ray.eye);
    float ah=__builtin_sqrtf(a.x*a.x+a.y*a.y),bh=__builtin_sqrtf(b.x*b.x+b.y*b.y);
    if(!(ah>.08f&&bh>1.f&&product3(a,b)>1.f))return blend;
    float yaw=native_atan2(a.x*b.y-a.y*b.x,a.x*b.x+a.y*b.y);
    float pitch=native_atan2(ah*b.z-a.z*bh,ah*bh+a.z*b.z);
    float dt=F(clock_state,4);
    if(!(dt>0.f&&dt<.1f))dt=1.f/60.f;
    float step=dt*60.f;if(step>2.f)step=2.f;
    float gain=.24f*step*strength*blend,cap=.039f*step*strength*blend;
    angles[0]+=correction(yaw,gain,cap);
    float tilt=angles[1]-correction(pitch,gain,cap);
    if(tilt> -1.42f&&tilt<1.42f)angles[1]=tilt;
    return blend;
}

/* Triangle's magic bolt remembers exactly one live NPC. Store an opaque
 * pair of identities and resolve it against the game's live guard list on
 * every tick. Never chase the crosshair after the shot leaves her hand. */
extern H MS void shock_native_owner(void*,void*);
extern H MS void *shot_owner(const void*);
extern H MS void skate_velocity(void*,const OBVec3*);
extern H void *shock_target;
extern H unsigned char shot_aimed;
extern H int tri_paused;
typedef struct {
 void *bolt,*guard,*body,*world,*player,*root;
 uint32_t serial;
 float start,last;
} ArcLock;
static ArcLock sparks[32];
static bool roster_point(ArcLock *s,OBVec3 *point){
 OBVector *v=native_guards();size_t n=guard_count(v);
 for(size_t i=0;i<n;i++){
  void *g=((void**)v->begin)[i];
  if(!g||(s->guard&&s->guard!=g)||(s->body&&s->body!=P(g,0)))continue;
  if(!guard_point(g,point))return false;
  s->guard=g;s->body=P(g,0);return true;
 }
 return false;
}
MS void shock_launch(void *bolt,void *player){
 shock_native_owner(bolt,player);
 if(!bolt)return;
 float now=F(clock_state,0);
 ArcLock *slot=0;
 for(int i=0;i<32;i++){
  ArcLock *s=sparks+i;
  if(s->bolt==bolt){s->bolt=0;slot=s;break;}
  if(!s->bolt||s->world!=world_ptr||now-s->start>2.5f||now<s->start)slot=s;
 }
 if(!slot||!world_ptr||!player||player!=P(native_pup,0x60)||!shot_aimed||
    !ob_triangle_active()||shot_owner(bolt)!=player)return;
 ArcLock init={bolt,0,0,world_ptr,player,P(native_pup,0x10),U(world_ptr,0),now,now};
 if(aim_shoulder_eligible(player))init.guard=current_guard();
 else init.body=shock_target?shock_target:aim_lock;
 OBVec3 p;
 if((init.guard||init.body)&&roster_point(&init,&p))*slot=init;
}
static bool follow_guard(ArcLock *s,void *player){
 float now=F(clock_state,0),dt=now-s->last;
 if(!world_ptr||world_ptr!=s->world||U(world_ptr,0)!=s->serial||s->serial!=U(native_pup,0x6c)||
    s->root!=P(native_pup,0x10)||player!=s->player||player!=P(native_pup,0x60)||
    !B(s->bolt,0x92)||B(s->bolt,0x91)||scene_rebuild||in_safehouse||
    !(dt>=0&&dt<.2f&&now-s->start<2.5f))return false;
 if(dt==0||tri_paused)return true;
 s->last=now;
 OBVec3 center,pos,vel;
 if(!roster_point(s,&center))return false;
 guide_center(&pos,s->bolt);guide_velocity(&vel,s->bolt);
 OBVec3 d=delta3(center,pos);
 float r2=sq3(d),speed2=sq3(vel);
 if(!(r2>4.f&&r2<4000.f*4000.f&&speed2>1.f&&speed2<1.e8f&&product3(d,vel)>0.f))return false;
 /* Ease the existing flight path toward the animated guard's center.
  * Leave all collision, blocking scenery, lifetime and hit handling to
  * UpdateProjectile. No teleport or second hit test. */
 float a=dt/(.036f+dt),k=__builtin_sqrtf(speed2/r2);
 OBVec3 q={vel.x*(1-a)+d.x*k*a,vel.y*(1-a)+d.y*k*a,vel.z*(1-a)+d.z*k*a};
 float scale=__builtin_sqrtf(speed2/sq3(q));
 q.x*=scale;q.y*=scale;q.z*=scale;
 skate_velocity(s->bolt,&q);
 return true;
}
MS void *shock_tick(void *bolt){
 void *player=shot_owner(bolt);
 if(player&&bolt)for(int i=0;i<32;i++)if(sparks[i].bolt==bolt){
  if(!follow_guard(sparks+i,player))sparks[i].bolt=0;
  break;
 }
 return player;
}
