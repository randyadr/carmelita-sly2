/* v1486 standing Bentley pole bridge. The pure fishing controller owns no
 * native pointer. This layer validates fresh instances before every effect.
 * Native gait/jump stays in actor+0xac8; only the mapped upper-body channels
 * use our separately retained ASEGA. The absent source616 deliberately uses
 * held613 arms while the native standing Bentley jump drives his legs. */
#include "magnet_runtime.h"
#include "magnet_core.h"
#include "magnet_ui.h"

extern H int tri_paused;
extern H unsigned char tri_pad_enabled;
extern H MS void *mg_native_bentley(void *),*mg_native_player_data(void *);
extern H MS bool mg_native_is_carm(const void *),mg_native_bentley_can(void *,int);
extern H MS unsigned mg_native_ability_mask(void *,int);
extern H MS unsigned mg_native_take_press(void *,unsigned,float),mg_native_press_within(void *,unsigned,float);
extern H MS void mg_native_abilities(void *),mg_native_transitions(void *),mg_native_message(void *,int,void *);
extern H MS void mg_native_update_damage(void *);
extern H MS void mg_native_bentley_state(void *,int),mg_native_set_slot(void *,int,int);
extern H MS void mg_native_apply(void *,void *,float,float,int,void **),mg_native_retract(void **);
extern H MS bool mg_native_retracted(const void *);
extern H MS void mg_native_set_velocity(void *,const OBVec3 *),mg_native_face(void *,const OBVec3 *);
extern H MS void mg_native_update_xfs(void *);
extern H MS OBVec3 *mg_native_xf_velocity(OBVec3 *,void *,void *,const OBVec3 *);
extern H MS void *mg_native_take_pocket(void *),*mg_native_reward_point(void *);
extern H MS bool mg_native_glob_shown(const void *,int,bool),mg_native_is_class(const void *,int);
extern H MS void mg_native_show_globs(void *,int,bool),mg_native_prize_interact(void *,void *,void *,int);
extern H MS void mg_native_collect_pickup(void *,int);
extern H unsigned char mg_native_ability_map[],mg_native_pocket_map[],mg_native_reward_map[],mg_native_pickup_map[];
extern H MS int mg84_rig_ready(void *);
extern H MS void *mg84_clip(void *,int);
extern H MS float mg84_clip_rate(int);

/* The model module has no independent gameplay state. Actual source OIDs and
 * native playback seconds select its original articulated rod pose. */
extern H bool mg_model_ready(void *);
extern H bool mg_model_tip(void *,int,float,float,float[3],float[3]);
extern H void mg_model_update(void *,int,float,const float[3],const float[3],bool);
extern H void mg_model_hide(void);

typedef struct {
    uint64_t data[2];
    bool (MS *manager)(void *,const void *,int);
    void (MS *invoke)(const void *,const int *,void *const *);
} MGFunction;
_Static_assert(sizeof(MGFunction)==32,"native GNU std::function<void(int,void*)>");
extern H MS void mg_native_add_listener(void *,const void *,MGFunction *);
extern H MS void mg_native_remove_listener(void *,const void *);
extern H MS bool mg_native_has_listeners(const void *);

typedef struct {
    void *lo;
    uint64_t generation;
    bool registered,alive;
} MGWatch;

typedef struct {
    void *actor,*root,*pad,*guard,*target,*pocket,*inventory,*reward,*reward_xf;
    uint64_t target_id,entry_id;
    int index;
    Mg83Input in;
} MGSnapshot;

static struct {
    Mg83State core;
    bool initialized,applying,locked,interrupted,crossbow_hidden,crossbow_was_shown;
    void *world,*actor,*root,*overlay,*source;
    uint32_t world_serial,input_frame;
    uint64_t generation,world_id,actor_id,animation_id,entry_id;
    MGWatch owner,target,pocket;
    void *entry_inventory,*entry_reward,*entry_xf;
    int entry_index;
    uint32_t entry_words[4];
    unsigned pressed;
    int actual_clip;
    float age;
} rt;

static bool finite(float x){union{float f;uint32_t u;}q={x};return(q.u&0x7f800000u)!=0x7f800000u;}
static bool vector_ok(OBVec3 p){return finite(p.x)&&finite(p.y)&&finite(p.z)&&p.x>-1e7f&&p.x<1e7f&&p.y>-1e7f&&p.y<1e7f&&p.z>-1e7f&&p.z<1e7f;}
static uint64_t next_generation(void){if(++rt.generation==0)++rt.generation;return rt.generation;}
static void init(void){if(!rt.initialized){mg83_init(&rt.core);rt.initialized=true;}}
static bool same_world(void){return world_ptr&&world_ptr==rt.world&&U(world_ptr,0)==rt.world_serial;}
static bool playable(void){return world_ptr&&(tri_pad_enabled&2)&&!tri_paused&&!scene_rebuild&&!in_safehouse&&!native_replay()&&!native_cutscene()&&!native_debug_menu()&&!native_gadgets()&&!native_shop();}
static void *pad_of(void *root){void *data=mg_native_player_data(root);return data?P(data,0):0;}

void *mg84_current_bentley(void){
    if(!world_ptr||scene_rebuild)return 0;
    void *root=native_player(world_ptr);
    if(!root||!B(root,0x92)||B(root,0x91)||mg_native_is_carm(root))return 0;
    void *actor=mg_native_bentley(root);
    return actor&&P(actor,8)==root?actor:0;
}
bool mg84_active(void){init();return rt.core.phase!=MG83_OFF;}

/* Unlike a bare cached pointer, the watch is synchronously invalidated by
 * the native removal notification before an object can be reused. The native
 * listener map copies callbacks before notifying, so removing ours in its own
 * callback is legal. A captured generation rejects a delayed old callback. */
static bool MS listener_manager(void *out,const void *in,int op){
    if(op==1)P(out,0)=(void*)in;
    else if(op==2){((uint64_t*)out)[0]=((const uint64_t*)in)[0];((uint64_t*)out)[1]=((const uint64_t*)in)[1];}
    else if(op==0)P(out,0)=0;
    return false;
}
static void cancel_action(bool cleanup);
static void MS listener_invoke(const void *capture,const int *message,void *const *payload){
    if(!capture||!message||*message!=1||!payload)return;
    unsigned role=(unsigned)((const uint64_t*)capture)[0];
    MGWatch *w=role==0?&rt.owner:role==1?&rt.target:role==2?&rt.pocket:0;
    if(!w||!w->registered||w->generation!=((const uint64_t*)capture)[1]||*payload!=w->lo)return;
    /* The callback itself proves this LO is still allocated. For an owner
     * removal its physics has left the world, but its retained animation can
     * still be retracted before native deletion. */
    bool cleanup=same_world()&&rt.owner.alive&&rt.owner.registered;
    cancel_action(cleanup);
    w->alive=false;
}
static void forget_watch(MGWatch *w){
    if(w->registered&&same_world())mg_native_remove_listener(w->lo,w);
    w->lo=0;w->registered=w->alive=false;w->generation=next_generation();
}
static void set_watch(MGWatch *w,void *lo,unsigned role){
    if(w->registered&&w->alive&&w->lo==lo)return;
    forget_watch(w);
    if(!lo)return;
    w->lo=lo;w->generation=next_generation();w->alive=true;
    MGFunction f={{role,w->generation},listener_manager,listener_invoke};
    mg_native_add_listener(lo,w,&f);
    w->registered=true;
}
static bool retained_owner_valid(void){
    /* The observer establishes that this instance has not departed, even if
     * the player switched characters. Re-query the native actor binding. */
    return same_world()&&rt.owner.registered&&rt.owner.alive&&rt.owner.lo==rt.root
        &&mg_native_bentley(rt.root)==rt.actor&&P(rt.actor,8)==rt.root;
}
static void release_overlay(bool cleanup){
    void *clip=rt.overlay;
    rt.animation_id=0;rt.source=0;rt.actual_clip=0;rt.age=0;
    if(cleanup&&clip){rt.applying=true;mg_native_retract(&rt.overlay);rt.applying=false;}
    else rt.overlay=0;
    if(cleanup&&rt.locked&&rt.actor)U(rt.actor,0xb80)&=~2u;
    rt.locked=false;
    if(cleanup&&rt.crossbow_hidden&&rt.root&&!mg_native_glob_shown(rt.root,7535,true))
        mg_native_show_globs(rt.root,7535,rt.crossbow_was_shown);
    rt.crossbow_hidden=false;
    forget_watch(&rt.target);forget_watch(&rt.pocket);
    rt.entry_id=0;rt.entry_inventory=rt.entry_reward=rt.entry_xf=0;
    mg_model_hide();
}
static void cancel_action(bool cleanup){
    init();
    Mg83Input in={0};Mg83Output out;
    in.world=rt.world_id;in.actor=rt.actor_id;
    if(cleanup)in.flags|=MG83_OWNER_VALID;
    if(cleanup&&rt.root){void *pad=pad_of(rt.root);if(pad&&(U(pad,0x28)&mg_native_ability_mask(rt.actor,107)))in.flags|=MG83_BUTTON_HELD;}
    mg83_step(&rt.core,&in,&out);
    release_overlay(cleanup);
    rt.pressed=0;rt.interrupted=false;
}

static void adopt_owner(void *actor){
    void *root=actor?P(actor,8):0;
    bool unchanged=actor&&retained_owner_valid()&&rt.actor==actor&&rt.root==root;
    if(unchanged)return;
    bool cleanup=retained_owner_valid();
    if(rt.core.phase!=MG83_OFF||rt.overlay)cancel_action(cleanup);
    forget_watch(&rt.owner);
    if(!same_world())rt.world_id=next_generation();
    rt.world=world_ptr;rt.world_serial=world_ptr?U(world_ptr,0):0;
    rt.actor=actor;rt.root=root;rt.actor_id=actor?next_generation():0;
    rt.pressed=0;rt.interrupted=false;rt.input_frame=(uint32_t)native_frame;
    if(root)set_watch(&rt.owner,root,0);
}

/* Read existing map nodes only. No PocketOf/operator[] means no created
 * inventory and no refill. No cached node or reward pointer is dereferenced. */
static void *existing_value(unsigned char *map,const void *key){
    size_t count=*(size_t*)(map+0x18);if(count>65536)return 0;
    void *node=P(map,0x10);
    for(size_t n=0;node&&n<count;n++,node=P(node,0))if(P(node,8)==key)return(char*)node+16;
    return 0;
}
static bool loot_ready(void *reward){
    void *pickup=existing_value(mg_native_pickup_map,reward);
    if(!pickup)return false;
    if(!mg_native_is_class(reward,0x5e))return true;
    /* Frozen native PICKUP::aloot consists of 32-byte entries. Validate the
     * selected real kind before consuming its pocket; do not create a pickup
     * record or manufacture a generic treasure value. */
    uintptr_t begin=(uintptr_t)P(pickup,0),end=(uintptr_t)P(pickup,8);
    int index=I(pickup,0x18);
    return begin&&end>=begin&&(end-begin)%32==0&&(end-begin)/32<=4096
        &&index>=0&&(uintptr_t)index<(end-begin)/32;
}
static void *fresh_guard(void *target){
    OBVector *v=native_guards();if(!v)return 0;
    uintptr_t a=(uintptr_t)v->begin,b=(uintptr_t)v->end;
    if(b<a||(b-a)%sizeof(void*)||(b-a)/sizeof(void*)>4096)return 0;
    for(void **it=v->begin;it!=(void**)v->end;++it){
        void *g=*it;if(!g)continue;
        void *lo=P(g,0);if(lo!=target)continue;
        /* CarmJobOrdinary is a playable-character model roster, not the
         * native pickpocket eligibility test. A live guard instance can have
         * a different OID from its imported character template. Requiring
         * that roster silently rejected a genuine ranked pocket target.
         * Keep the current-world binding, GUARD class and life/state checks;
         * snapshot_target below still requires the existing finite pocket,
         * active mode and native reward attachment before admitting a cast. */
        return lo&&B(lo,0x92)&&!B(lo,0x91)&&!B(lo,0xb8)&&I(g,0x204)>0
            &&!(U(g,0x150)&0x80)&&native_guard(lo)==g&&!native_busy(g)
            &&mg_native_is_class(lo,0x38)?g:0;
    }
    return 0;
}
static bool same_entry(void *inventory,void *reward,void *xf,int index){
    if(!rt.entry_id||rt.entry_inventory!=inventory||rt.entry_reward!=reward||rt.entry_xf!=xf||rt.entry_index!=index)return false;
    for(unsigned n=0;n<4;n++)if(rt.entry_words[n]!=U(inventory,index*16+n*4))return false;
    return true;
}
static void snapshot_target(MGSnapshot *s){
    s->in.target_kind=I(s->actor,0xb48);
    if(s->in.target_kind!=3)return;
    void *target=P(s->actor,0xb68),*guard=fresh_guard(target);
    if(!guard)return;
    void *pocket=P(guard,0x480),*inventory=existing_value(mg_native_pocket_map,target);
    if(!pocket||!inventory||!B(pocket,0x92)||B(pocket,0x91))return;
    int count=I(inventory,0x80),index=I(inventory,0x84),mode=I(inventory,0x90);
    /* Native POCKET::fReady (+0x88) means NextPocketPrize should retry.
     * A successfully attached coin/prize leaves it zero (NReadyReward=3).
     * Readiness here is the live reward and its owned attachment below,
     * together with a pickable mode and an unconsumed finite entry. */
    if(count<1||count>8||index<0||index>=count||mode<=0)return;
    void *reward=existing_value(mg_native_reward_map,pocket);
    void *xf=reward?P(reward,0):0;
    if(!xf||!P(reward,16)||mg_native_reward_point(pocket)!=xf)return;
    /* Confirm the render transform belongs to this exact pocket object. */
    if(P(xf,0xc8)!=pocket)return;
    mg_native_update_xfs(pocket);
    OBVec3 origin,hook={F(xf,0x70),F(xf,0x74),F(xf,0x78)},vel;
    native_position(&origin,pocket);mg_native_xf_velocity(&vel,xf,0,&hook);
    if(!vector_ok(origin)||!vector_ok(hook)||!vector_ok(vel))return;
    set_watch(&rt.target,target,1);set_watch(&rt.pocket,pocket,2);
    if(!rt.target.alive||!rt.pocket.alive)return;
    if(!same_entry(inventory,reward,xf,index)){
        rt.entry_id=next_generation();rt.entry_inventory=inventory;rt.entry_reward=reward;rt.entry_xf=xf;rt.entry_index=index;
        for(unsigned n=0;n<4;n++)rt.entry_words[n]=U(inventory,index*16+n*4);
    }
    s->guard=guard;s->target=target;s->pocket=pocket;s->inventory=inventory;s->reward=reward;s->reward_xf=xf;s->index=index;
    s->in.target=s->target_id=rt.target.generation;s->in.entry=s->entry_id=rt.entry_id;
    s->in.pocket_count=count;s->in.pocket_index=index;s->in.pocket_mode=mode;
    s->in.pocket_origin=(Mg83Vec){origin.x,origin.y,origin.z};
    s->in.hook_position=(Mg83Vec){hook.x,hook.y,hook.z};s->in.hook_velocity=(Mg83Vec){vel.x,vel.y,vel.z};
    s->in.flags|=MG83_TARGET_VALID|MG83_POCKET_EXISTS|MG83_POCKET_READY|MG83_POCKET_SAFE;
}

bool mg84_ready(void *actor){
    if(!actor||actor!=mg84_current_bentley()||!playable())return false;
    void *root=P(actor,8);
    return mg84_rig_ready(root)&&mg_model_ready(root);
}
static bool overlay_valid(void){return rt.overlay&&rt.source&&P(rt.overlay,0x10)==rt.source;}
static float source_age(void){
    float rate=mg84_clip_rate(rt.actual_clip);
    return finite(rate)&&rate>0?F(rt.overlay,0x20)/rate:-1.f;
}
static void build_snapshot(MGSnapshot *s,bool prepare_assets){
    s->actor=mg84_current_bentley();
    if(!s->actor)return;
    s->root=P(s->actor,8);s->pad=pad_of(s->root);
    if(s->actor!=rt.actor||s->root!=rt.root||!retained_owner_valid())return;
    s->in.world=rt.world_id;s->in.actor=rt.actor_id;s->in.frame=(uint32_t)native_frame;
    s->in.now=F(clock_state,0);s->in.dt=F(clock_state,4);
    s->in.flags=MG83_IS_BENTLEY|MG83_OWNER_VALID;
    if(playable())s->in.flags|=MG83_LIVE;
    unsigned mask=mg_native_ability_mask(s->actor,107);
    if(s->pad&&(U(s->pad,0x28)&mask))s->in.flags|=MG83_BUTTON_HELD;
    if(rt.input_frame==(uint32_t)native_frame&&rt.pressed)s->in.flags|=MG83_START_PRESSED;
    int state=I(s->actor,0x13ec);
    bool allowed=state==0||state==1||state==2||state==7;
    if(allowed&&mg_native_bentley_can(s->actor,1)&&mask)s->in.flags|=MG83_CAN_START;
    else s->in.flags|=MG83_INTERRUPTED;
    if(rt.interrupted||!mask)s->in.flags|=MG83_INTERRUPTED;
    if(state==2)s->in.flags|=MG83_AIRBORNE;
    /* No asset importer is called during menus or from an old owner. */
    bool ready=prepare_assets&&mask&&playable()&&mg84_ready(s->actor);
    if(ready)s->in.flags|=MG83_ASSETS_READY;
    if(rt.core.phase!=MG83_OFF){
        if(overlay_valid()){
            s->in.animation_serial=rt.animation_id;
            rt.age=source_age();
            if(mg_native_retracted(rt.overlay))s->in.flags|=MG83_ANIMATION_FINISHED;
        }
    }
    int actual=rt.actual_clip?rt.actual_clip:MG83_DEPLOY_ASSET;
    float age=rt.actual_clip?rt.age:0;
    float tip[3],velocity[3];
    if(!ready||!finite(age)||age<0||!mg_model_tip(s->root,actual,age,s->in.dt,tip,velocity)){
        s->in.flags&=~MG83_ASSETS_READY;return;
    }
    s->in.tip_position=(Mg83Vec){tip[0],tip[1],tip[2]};s->in.tip_velocity=(Mg83Vec){velocity[0],velocity[1],velocity[2]};
    snapshot_target(s);
}

static bool locked_phase(void){return rt.core.phase==MG83_DEPLOY||rt.core.phase==MG83_PULL||rt.core.phase==MG83_AWAY;}
static void lock_movement(void *actor){
    int state=I(actor,0x13ec);
    if(state!=0&&state!=1&&state!=7)return; /* Cross/jump has priority. */
    if(state)mg_native_bentley_state(actor,0);
    /* Native STEP::vecVel, verified at SetBentleyHold(0), plus current
     * physical translation velocity. No position, floor or jump is changed. */
    F(actor,0x14)=F(actor,0x18)=F(actor,0x1c)=0;
    const OBVec3 zero={0,0,0};mg_native_set_velocity(P(actor,8),&zero);
}

/* The donor lure is only a rendered prop in Sly2: its spring never enters
 * the native STEP collision solver. Resolve the real local map beneath its
 * swept footprint after every controller update, before publishing a pose.
 * The622 donor vertices fit X[-48,3], radialYZ24. This orientation-dependent
 * support keeps the whole magnet clear without floating a vertical lure by
 * a full bounding-sphere radius. Queries begin above the tip so an already
 * submerged endpoint can recover on slopes, stairs and elevated platforms. */
static bool constrain_lure(const MGSnapshot *s,Mg83Output *out){
    if(out->lure==MG83_LURE_HIDDEN)return true;
    Mg83Vec d=out->lure_direction;
    float norm=d.x*d.x+d.y*d.y+d.z*d.z;
    float dz=norm>1e-8f?d.z/__builtin_sqrtf(norm):-1.f;
    if(dz>1.f)dz=1.f;if(dz< -1.f)dz=-1.f;
    float clearance=(dz>0?48.f*dz:-3.f*dz)+24.f*__builtin_sqrtf(1.f-dz*dz)+4.f;
    float top=s->in.tip_position.z+48.f;
    if(out->lure_position.z+clearance>top)top=out->lure_position.z+clearance;
    /* Probe the leading rim as well as the center, including diagonals.
     * A near-horizontal lure extends 48 units behind its pivot. */
    float k=norm>1e-8f?-46.f/__builtin_sqrtf(norm):0;
    float ox=k*d.x,oy=k*d.y;
    const float offsets[][2]={{0,0},{23,0},{-23,0},{0,23},{0,-23},
        {16,16},{-16,16},{16,-16},{-16,-16},{ox*.5f,oy*.5f},{ox,oy}};
    unsigned probes=ox*ox+oy*oy>529.f?11:9;
    bool found=false;float floor=-1e7f;
    for(unsigned n=0;n<probes;n++){
        OBVec3 q={out->lure_position.x+offsets[n][0],out->lure_position.y+offsets[n][1],top};
        if(native_drop(&q,0.f,-512.f,false)&&vector_ok(q)&&q.z<=top+.01f){
            if(!found||q.z>floor)floor=q.z;found=true;
        }
    }
    if(!found||out->lure_position.z>=floor+clearance)return true;
    /* A pocket below solid terrain must not be paid out from behind it. The
     * ordinary hanging/casting lure is projected; a hooked invalid pocket
     * retracts through the normal owner cleanup. */
    if(out->lure==MG83_LURE_HOOK&&out->lure_position.z<floor)return false;
    out->lure_position.z=floor+clearance;
    if(out->lure_velocity.z<0)out->lure_velocity.z=0;
    out->lure_velocity.x*=.80f;out->lure_velocity.y*=.80f;
    rt.core.lure_position=out->lure_position;rt.core.lure_velocity=out->lure_velocity;
    return true;
}

static void apply_output(MGSnapshot *s,Mg83Output *out){
    if(out->commands&MG83_DROP_OWNERSHIP){release_overlay(out->native_cleanup_allowed&&retained_owner_valid());return;}
    if(out->phase==MG83_OFF){mg_model_hide();return;}
    if(!s->actor||!retained_owner_valid()||s->actor!=rt.actor||out->owner_world!=rt.world_id||out->owner_actor!=rt.actor_id){cancel_action(retained_owner_valid());return;}
    if(!constrain_lure(s,out)){cancel_action(true);return;}
    if(out->commands&MG83_SET_ANIMATION){
        int oid=out->upper_asset?out->upper_asset:out->primary_asset;
        if(oid==MG83_AIR_ASSET)oid=MG83_HELD_ASSET;
        void *source=mg84_clip(s->root,oid);
        if(!source){cancel_action(true);return;}
        rt.animation_id=out->animation_serial;rt.source=source;rt.actual_clip=oid;rt.age=0;
        int mode=(out->upper_asset?out->upper_mode:out->primary_mode);
        rt.applying=true;mg_native_apply(source,s->root,0.f,1.f,mode,&rt.overlay);rt.applying=false;
        if(!overlay_valid()||mg_native_retracted(rt.overlay)){cancel_action(true);return;}
        if(!rt.crossbow_hidden){
            /* The actual target donor's four7535 groups are authored visible.
             * Use per-ALO visibility overrides, never shared mesh mutation. */
            rt.crossbow_was_shown=mg_native_glob_shown(s->root,7535,true);
            mg_native_show_globs(s->root,7535,false);rt.crossbow_hidden=true;
        }
        if(locked_phase())lock_movement(s->actor);
    }
    if(out->target_lock){
        if(!rt.locked){if(U(s->actor,0xb80)&2u){cancel_action(true);return;}U(s->actor,0xb80)|=2u;rt.locked=true;}
    }else if(rt.locked){U(s->actor,0xb80)&=~2u;rt.locked=false;}
    if(out->commands&MG83_TAKE_ENTRY){
        /* Core committed this attempt before the callback. Rebuild immediately,
         * then invoke the game's finite pocket take exactly once. A successful
         * transfer requires both the readied reward returned by the launcher
         * and a freshly observed consumed entry, not merely a played pose. */
        MGSnapshot fresh={0};build_snapshot(&fresh,true);
        if(fresh.actor==s->actor&&(fresh.in.flags&(MG83_LIVE|MG83_ASSETS_READY|MG83_INTERRUPTED))==(MG83_LIVE|MG83_ASSETS_READY)
            &&fresh.target_id==out->take_target&&fresh.entry_id==out->take_entry&&fresh.index==out->take_index
            &&fresh.target&&fresh.inventory){
            void *expected=P(fresh.reward,16);
            bool prize=mg_native_is_class(expected,0x5e)||mg_native_is_class(expected,0x5c);
            if(prize&&!loot_ready(expected)){cancel_action(true);return;}
            uint64_t world=rt.world_id,owner=rt.actor_id,target=fresh.target_id;
            void *reward=mg_native_take_pocket(fresh.target);
            /* Task and object callbacks may have changed the world/owner.
             * Never inspect old map values or a returned object after that. */
            if(!retained_owner_valid()||mg84_current_bentley()!=s->actor
                ||world!=rt.world_id||owner!=rt.actor_id||!rt.target.alive
                ||target!=rt.target.generation){cancel_action(retained_owner_valid());return;}
            void *after=existing_value(mg_native_pocket_map,fresh.target);
            bool consumed=after&&I(after,0x80)==fresh.in.pocket_count
                &&I(after,0x84)>fresh.index&&I(after,0x84)<=I(after,0x80);
            if(!consumed||!reward||reward!=expected){
                game_log("Carmelita magnet 1484: native pocket transfer not confirmed (entry %d, consumed %u, reward %u); attempt stopped.\n",fresh.index,(unsigned)consumed,(unsigned)(reward!=0));
                cancel_action(true);return; /* No retry can duplicate a consumed entry. */
            }
            /* Coins retain native flight/collection. Standing Bentley's
             * default prize641 is a ten-frame static pose with no take event;
             * it cannot complete Sly3's wheelchair prize interaction. Collect
             * the exact launched loot through its own native pickup handler,
             * at617's take event, while preserving our existing pull pose. */
            if(prize){
                void *launched=existing_value(mg_native_pickup_map,reward);
                if(!launched||I(launched,0x1c)==2){cancel_action(true);return;}
                mg_native_collect_pickup(reward,1);
                if(!retained_owner_valid()||mg84_current_bentley()!=s->actor
                    ||world!=rt.world_id||owner!=rt.actor_id||!playable()
                    ||rt.core.phase!=MG83_PULL||!rt.core.take_issued){cancel_action(retained_owner_valid());return;}
                void *pickup=existing_value(mg_native_pickup_map,reward);
                if(!pickup||I(pickup,0x1c)!=2){
                    game_log("Carmelita magnet 1484: native treasure collection not confirmed; attempt stopped.\n");
                    cancel_action(true);return;
                }
            }else if(!mg_native_is_class(reward,0x5b)&&!mg_native_is_class(reward,0x5d)){
                cancel_action(true);mg_native_prize_interact(s->actor,0,reward,-1);return;
            }
        }else{cancel_action(retained_owner_valid());return;}
    }
    float lure[3]={out->lure_position.x,out->lure_position.y,out->lure_position.z};
    float direction[3]={out->lure_direction.x,out->lure_direction.y,out->lure_direction.z};
    if(retained_owner_valid())mg_model_update(s->root,rt.actual_clip,rt.age,lure,direction,out->rod_visible!=0);
}

void mg84_tick_ui(void){
    init();if(!playable())return;
    void *actor=mg84_current_bentley();if(!actor)return;
    unsigned request=mg84_ui_peek_request();if(!request)return;
    if(request<=3&&!mg84_ready(actor)){
        mg84_ui_clear_request();game_log("Carmelita magnet 1484: equip cancelled; original pole assets or standing Bentley rig unavailable.\n");return;
    }
    request=mg84_ui_take_request();if(!request)return;
    adopt_owner(actor);cancel_action(retained_owner_valid());
    if(request<=3){mg_native_set_slot(actor,(int)request-1,107);game_log("Carmelita magnet 1484: equipped handheld pole in native slot %u. Hold to hook; release or walk back to reel.\n",request);}
    else{
        for(int slot=0;slot<3;slot++){
            void *value=existing_value(mg_native_ability_map,actor);
            if(value&&P(value,0)==world_ptr&&I(value,8+slot*12)==107)mg_native_set_slot(actor,slot,-1);
        }
    }
}

MS void mg84_abilities(void *actor){
    init();void *current=mg84_current_bentley();
    if(actor==current&&current){
        adopt_owner(actor);mg84_tick_ui();
        void *pad=pad_of(P(actor,8));unsigned mask=mg_native_ability_mask(actor,107);
        rt.input_frame=(uint32_t)native_frame;rt.pressed=0;rt.interrupted=false;
        if(pad&&mask){
            /* Always consume this owned ID's edge, including unavailable
             * assets, so the native107 refusal path cannot play its beep. */
            rt.pressed=mg_native_take_press(pad,mask,.15f);
            unsigned other=(0x10u|0x20u|0x80u|0x400u|(7u&~mask));
            rt.interrupted=mg_native_press_within(pad,other,.15f)!=0;
        }
        if(rt.core.phase!=MG83_OFF&&(!playable()||rt.interrupted||!mask))cancel_action(retained_owner_valid());
    }
    mg_native_abilities(actor);
}

MS void mg84_transitions(void *actor){
    init();void *current=mg84_current_bentley();
    if(actor!=current||!current){mg_native_transitions(actor);return;}
    adopt_owner(actor);
    void *pad=pad_of(P(actor,8));float joy=0;
    bool jump=pad&&mg_native_press_within(pad,0x40u,.1f)!=0;
    bool suppress=playable()&&rt.core.phase!=MG83_OFF&&locked_phase()&&pad&&!jump;
    if(suppress){joy=F(pad,0x14);F(pad,0x14)=0;}
    mg_native_transitions(actor); /* Native Cross/jump and damage always run. */
    if(suppress&&current==mg84_current_bentley()&&pad_of(P(current,8))==pad)F(pad,0x14)=joy;
    MGSnapshot s={0};build_snapshot(&s,true);Mg83Output out;
    mg83_step(&rt.core,&s.in,&out);apply_output(&s,&out);
    rt.pressed=0;rt.interrupted=false;
}

MS void mg84_after_update(void *actor){
    /* This original call is after native gait/heading and support. Reapply
     * only the owned facing adapter here, so walking backwards still moves
     * in the stick's world direction while Bentley keeps holding the pole
     * toward the pocket. Native gait, feet and primary animation stay intact. */
    mg_native_update_damage(actor);
    if(rt.core.phase==MG83_OFF||actor!=rt.actor)return;
    if(!playable()||!retained_owner_valid()||mg84_current_bentley()!=actor){cancel_action(retained_owner_valid());return;}
    int state=I(actor,0x13ec);
    if(state!=0&&state!=1&&state!=2&&state!=7){cancel_action(true);return;}
    if(locked_phase()){lock_movement(actor);return;}
    if(state==2||(rt.core.phase!=MG83_HELD&&rt.core.phase!=MG83_HOOKED))return;
    MGSnapshot s={0};s.actor=actor;s.root=rt.root;snapshot_target(&s);
    if(!s.target||(rt.core.target&&s.target_id!=rt.core.target))return;
    OBVec3 from;native_position(&from,s.root);
    OBVec3 direction={s.in.pocket_origin.x-from.x,s.in.pocket_origin.y-from.y,0};
    if(!vector_ok(direction)||direction.x*direction.x+direction.y*direction.y<.0001f)return;
    float local[3]={F(actor,0x14),F(actor,0x18),F(actor,0x1c)},world[3]={0};
    for(unsigned r=0;r<3;r++)for(unsigned c=0;c<3;c++)world[r]+=F(actor,0x28+c*12+r*4)*local[c];
    if(!vector_ok((OBVec3){world[0],world[1],world[2]})){cancel_action(true);return;}
    mg_native_face(s.root,&direction);
    for(unsigned c=0;c<3;c++){
        float value=0;for(unsigned r=0;r<3;r++)value+=F(actor,0x28+c*12+r*4)*world[r];
        F(actor,0x14+c*4)=value;
    }
}

MS void mg84_message(void *actor,int kind,void *payload){
    /* Base message processing still happens exactly once. The subsequent
     * original OnBentleyMessage compares only its own native holders. */
    mg_native_message(actor,kind,payload);
    if(rt.applying||kind!=9||!payload||actor!=rt.actor||rt.core.phase!=MG83_PULL
        ||!retained_owner_valid()||P(payload,0)!=rt.overlay||I(payload,0xc)!=MG83_PULL_EVENT
        ||rt.actual_clip!=MG83_PULL_ASSET||!overlay_valid())return;
    MGSnapshot s={0};build_snapshot(&s,true);Mg83Output out;
    const Mg83Event event={rt.animation_id,MG83_PULL_ASSET,MG83_PULL_EVENT};
    mg83_event(&rt.core,&s.in,&event,&out);apply_output(&s,&out);
}

void mg84_render_tick(void){
    init();void *current=mg84_current_bentley();
    if(current!=rt.actor||!same_world()||!rt.owner.alive)adopt_owner(current);
    if(rt.core.phase!=MG83_OFF&&(!playable()||current!=rt.actor||!retained_owner_valid()))cancel_action(retained_owner_valid());
    mg84_tick_ui();
    /* Animated transforms render at their native source cursor. Physics and
     * payouts advance solely in the game update/event paths above. */
    if(rt.core.phase!=MG83_OFF&&retained_owner_valid()&&overlay_valid()){
        float age=source_age();
        if(!finite(age)||age<0){cancel_action(true);return;}
        rt.age=age;
        float lure[3]={rt.core.lure_position.x,rt.core.lure_position.y,rt.core.lure_position.z};
        float direction[3]={rt.core.lure_direction.x,rt.core.lure_direction.y,rt.core.lure_direction.z};
        mg_model_update(rt.root,rt.actual_clip,age,lure,direction,rt.core.rod_visible!=0);
    }else mg_model_hide();
}
