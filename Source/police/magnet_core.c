/* Original reference: SafeHouse commit1479a8659d8f154d42699c063a200db7a6366135,
 * Sly3-Release/game/fishing3.cpp/.h, xfmath.cpp. This file deliberately contains
 * no addresses, native object dereferences, inventory storage or loot callback.
 * Compile with -fno-math-errno so explicit __builtin_sqrtf is freestanding. */
#include "magnet_core.h"

#define NEED (MG83_LIVE|MG83_IS_BENTLEY|MG83_OWNER_VALID)
#define MAX_GAP 0.25f
#define CAST_TIME 0.35f

static void clear(void *p, unsigned n) {
    volatile unsigned char *b=p;
    while(n--) *b++=0;
}
static int finite(float x) {
    union {float f; uint32_t u;} b={x};
    return (b.u&0x7f800000u)!=0x7f800000u;
}
static int vector_ok(Mg83Vec v) {
    return finite(v.x)&&finite(v.y)&&finite(v.z)&&
           v.x>-1e7f&&v.x<1e7f&&v.y>-1e7f&&v.y<1e7f&&v.z>-1e7f&&v.z<1e7f;
}
static Mg83Vec add(Mg83Vec a,Mg83Vec b) {return (Mg83Vec){a.x+b.x,a.y+b.y,a.z+b.z};}
static Mg83Vec sub(Mg83Vec a,Mg83Vec b) {return (Mg83Vec){a.x-b.x,a.y-b.y,a.z-b.z};}
static Mg83Vec scale(Mg83Vec a,float s) {return (Mg83Vec){a.x*s,a.y*s,a.z*s};}
static float dot(Mg83Vec a,Mg83Vec b) {return a.x*b.x+a.y*b.y+a.z*b.z;}
static float length(Mg83Vec a) {return __builtin_sqrtf(dot(a,a));}
static Mg83Vec normal(Mg83Vec v,Mg83Vec fallback) {
    float l=length(v);
    return l<1e-4f?fallback:scale(v,1.0f/l);
}
static int eligible(const Mg83Input *in) {
    const uint32_t flags=MG83_TARGET_VALID|MG83_POCKET_EXISTS|MG83_POCKET_READY|MG83_POCKET_SAFE;
    return (in->flags&flags)==flags && !(in->flags&MG83_PLANTED_OBJECT) &&
        in->target && in->entry && in->target_kind==3 && in->pocket_mode>0 &&
        in->pocket_count>0 && in->pocket_count<=8 && in->pocket_index>=0 &&
        in->pocket_index<in->pocket_count && vector_ok(in->pocket_origin) &&
        vector_ok(in->hook_position) && vector_ok(in->hook_velocity);
}
static int same_owner(const Mg83State *s,const Mg83Input *in) {
    return s->world && s->actor && s->world==in->world && s->actor==in->actor;
}
static int latched_target(const Mg83State *s,const Mg83Input *in) {
    return eligible(in)&&s->target==in->target&&s->entry==in->entry&&
           s->pocket_index==in->pocket_index;
}
static void publish(const Mg83State *s,const Mg83Input *in,Mg83Output *out) {
    out->phase=s->phase;out->lure=s->lure;out->rod_visible=s->rod_visible;
    out->target_lock=s->lure==MG83_LURE_FLY||s->lure==MG83_LURE_HOOK;
    out->lure_position=s->lure_position;out->lure_velocity=s->lure_velocity;
    out->lure_direction=s->lure_direction;out->line_length=s->line_length;
    if(!(out->commands&MG83_DROP_OWNERSHIP)) {
        out->owner_world=s->world;out->owner_actor=s->actor;
        out->animation_serial=s->animation_serial;
    }
    out->movement=MG83_MOVE_NATIVE;out->face_target=0;
    if(s->phase==MG83_HELD||s->phase==MG83_HOOKED) {
        out->movement=MG83_MOVE_HOLD_WALK;
        if(eligible(in)) out->face_target=in->target;
    } else if(s->phase==MG83_PULL) out->movement=MG83_MOVE_PULL_CURVE_REVERSED;
}
static void hang(Mg83State *s,const Mg83Input *in) {
    s->lure=MG83_LURE_HANG;s->lure_time=in->now;
    s->line_length=length(sub(s->lure_position,in->tip_position));
    s->target=0;s->entry=0;s->pocket_index=-1;
}
static void phase(Mg83State *s,const Mg83Input *in,Mg83Output *out,int next) {
    if(s->phase==next) return;
    s->phase=next;s->phase_time=in->now;
    if(++s->serial_counter==0) ++s->serial_counter;
    s->animation_serial=s->serial_counter;
    out->commands|=MG83_SET_ANIMATION;
    out->primary_asset=0;out->upper_asset=0;
    out->primary_mode=1;out->upper_mode=1;out->hold_blend=0;
    switch(next) {
    case MG83_DEPLOY:
        out->primary_asset=MG83_DEPLOY_ASSET;
        s->lure_position=add(in->tip_position,(Mg83Vec){0,0,-10});
        s->lure_velocity=(Mg83Vec){0,0,0};s->lure_direction=(Mg83Vec){0,0,-1};
        hang(s,in);break;
    case MG83_HELD:
        s->rod_visible=1;out->hold_blend=1;
        out->primary_mode=9;out->upper_mode=9;out->upper_asset=MG83_HELD_ASSET;break;
    case MG83_HOOKED:
        out->hold_blend=1;out->primary_mode=9;out->upper_mode=9;
        out->upper_asset=MG83_HOOKED_ASSET;break;
    case MG83_AIR:case MG83_HOOKED_AIR:
        out->primary_asset=MG83_AIR_ASSET;out->primary_mode=9;break;
    case MG83_PULL:
        s->take_issued=0;out->primary_asset=MG83_PULL_ASSET;break;
    case MG83_AWAY:
        out->primary_asset=MG83_AWAY_ASSET;hang(s,in);break;
    default:break;
    }
}
static void drop(Mg83State *s,const Mg83Input *in,Mg83Output *out,int reason) {
    /* Never leave a transient animation or payout command behind if a later
     * guard cancels this same update. DROP has sole authority in that case. */
    out->commands&=~(MG83_SET_ANIMATION|MG83_TAKE_ENTRY);
    out->take_target=out->take_entry=0;out->take_index=-1;
    if(s->phase!=MG83_OFF) {
        out->commands|=MG83_DROP_OWNERSHIP;
        out->owner_world=s->world;out->owner_actor=s->actor;
        out->animation_serial=s->animation_serial;
        out->native_cleanup_allowed=same_owner(s,in)&&(in->flags&MG83_OWNER_VALID)!=0;
    }
    out->reason=reason;
    s->phase=MG83_OFF;s->lure=MG83_LURE_HIDDEN;s->rod_visible=0;
    s->world=s->actor=s->target=s->entry=0;s->pocket_index=-1;
    s->animation_serial=0;s->take_issued=0;
    s->lure_position=(Mg83Vec){0,0,0};s->lure_velocity=(Mg83Vec){0,0,0};
    s->lure_direction=(Mg83Vec){0,0,-1};s->line_length=0.0f;
    s->blocked_until_release=(in->flags&MG83_BUTTON_HELD)!=0;
    s->clock_valid=0;
}
static int context(Mg83State *s,const Mg83Input *in,Mg83Output *out,int is_event) {
    int active=s->phase!=MG83_OFF;
    if((in->flags&NEED)!=NEED||!in->world||!in->actor||(in->flags&MG83_INTERRUPTED)) {
        drop(s,in,out,MG83_REASON_CONTEXT);return 0;
    }
    if(!(in->flags&MG83_ASSETS_READY)) {
        drop(s,in,out,MG83_REASON_ASSETS);return 0;
    }
    if(active&&!same_owner(s,in)) {
        drop(s,in,out,MG83_REASON_OWNER);return 0;
    }
    if(!finite(in->now)||!finite(in->dt)||in->dt<0||in->dt>MAX_GAP||
       (s->clock_valid&&(in->now<s->last_now||in->now-s->last_now>MAX_GAP||
        in->frame<s->last_frame||in->frame-s->last_frame>8))) {
        drop(s,in,out,MG83_REASON_CLOCK);return 0;
    }
    if(!vector_ok(in->tip_position)||!vector_ok(in->tip_velocity)) {
        drop(s,in,out,MG83_REASON_NUMERIC);return 0;
    }
    if(active&&in->animation_serial!=s->animation_serial) {
        drop(s,in,out,MG83_REASON_ANIMATION);return 0;
    }
    if(is_event&&!active) return 0;
    return 1;
}

/* GSmooth for the exact source SMP{2000,500,.1}. Equivalent positive root
 * of its quadratic; no unbounded integration or arbitrary spring constant. */
static float smooth_line(float current,float dt,float *rate) {
    float d=current-125.0f,g=0.0f,v=0.0f;
    int negative=d<0.0f,done=0;
    if(negative) d=-d;
    if(d>=125.0f) {
        float t=(d-125.0f)/2000.0f;
        if(dt<=t) {g=d-2000.0f*dt;v=-2000.0f;done=1;}
        else {dt-=t;d=125.0f;}
    }
    if(!done) {
        float left=(-500.0f+__builtin_sqrtf(250000.0f+30000.0f*d))/15000.0f-dt;
        if(left>0.0f) {
            float f=1500.0f*left;
            v=-(500.0f+f/.1f);g=f*left/.2f+500.0f*left;
        } else {g=0.0f;v=-500.0f;}
    }
    *rate=negative?-v:v;
    return negative?125.0f-g:125.0f+g;
}
static void physics(Mg83State *s,const Mg83Input *in) {
    float dt=in->dt;
    if(s->lure==MG83_LURE_HANG) {
        float rate=0.0f;
        if(s->line_length!=125.0f) s->line_length=smooth_line(s->line_length,dt,&rate);
        Mg83Vec velocity=add(s->lure_velocity,scale(add((Mg83Vec){0,0,-2275},scale(s->lure_velocity,-2.5f)),dt));
        Mg83Vec position=add(s->lure_position,scale(add(s->lure_velocity,velocity),dt*.5f));
        Mg83Vec delta=sub(position,in->tip_position);
        float l=length(delta);
        s->lure_direction=l<1e-4f?(Mg83Vec){0,0,0}:scale(delta,1.0f/l);
        if(s->line_length<l) {
            Mg83Vec n=s->lure_direction;
            velocity=add(sub(velocity,scale(n,dot(velocity,n))),scale(n,dot(in->tip_velocity,n)+rate));
            position=add(in->tip_position,scale(n,s->line_length));
        }
        s->lure_position=position;s->lure_velocity=velocity;
    } else if(s->lure==MG83_LURE_FLY) {
        float duration=CAST_TIME-(in->now-s->lure_time)+dt;
        if(duration<1e-6f) duration=1e-6f;
        float t=dt<duration?dt:duration;
        float u=t/duration,w=1.0f-u,uw=u*w*w,u2w=u*u*w;
        Mg83Vec p=s->lure_position,v=s->lure_velocity;
        s->lure_position=add(add(scale(p,w*w*w+uw*3.0f),scale(v,uw*duration)),
                            add(scale(in->hook_velocity,-u2w*duration),scale(in->hook_position,u*u*u+u2w*3.0f)));
        s->lure_velocity=add(add(scale(sub(in->hook_position,p),u*(6.0f-u*6.0f)/duration),
                                scale(v,1.0f-u*(4.0f-u*3.0f))),scale(in->hook_velocity,u*(u*3.0f-2.0f)));
        s->lure_direction=normal(s->lure_velocity,s->lure_direction);
    } else if(s->lure==MG83_LURE_HOOK) {
        s->lure_position=in->hook_position;
        s->lure_direction=normal(in->hook_velocity,s->lure_direction);
        s->lure_velocity=(Mg83Vec){0,0,0};
    }
}

void mg83_init(Mg83State *s) {
    clear(s,sizeof(*s));s->phase=MG83_OFF;s->lure=MG83_LURE_HIDDEN;s->pocket_index=-1;
    s->lure_direction=(Mg83Vec){0,0,-1};
}
void mg83_step(Mg83State *s,const Mg83Input *in,Mg83Output *out) {
    clear(out,sizeof(*out));out->take_index=-1;
    if(!(in->flags&MG83_BUTTON_HELD)) s->blocked_until_release=0;
    if(!context(s,in,out,0)) {publish(s,in,out);return;}
    if(s->clock_valid&&in->frame==s->last_frame) {publish(s,in,out);return;}
    s->last_frame=in->frame;s->last_now=in->now;s->clock_valid=1;
    if(s->phase==MG83_OFF) {
        const uint32_t required=MG83_BUTTON_HELD|MG83_START_PRESSED|MG83_CAN_START;
        if(!s->blocked_until_release&&(in->flags&required)==required) {
            s->world=in->world;s->actor=in->actor;
            phase(s,in,out,MG83_DEPLOY);
        }
        publish(s,in,out);return;
    }
    /* Resolve arrival before processing release. A release sampled on
     * the first landed frame used to retract a visibly completed cast. */
    if(s->phase==MG83_HELD&&s->lure==MG83_LURE_FLY&&
       !(in->flags&MG83_AIRBORNE)&&in->now-s->lure_time>=CAST_TIME-.00001f&&latched_target(s,in)){
        s->lure=MG83_LURE_HOOK;s->lure_time=in->now;
        phase(s,in,out,MG83_HOOKED);
    }
    if(!(in->flags&MG83_BUTTON_HELD)&&s->phase!=MG83_AWAY&&s->phase!=MG83_PULL) {
        /* The standing-pole hybrid also reels on release after its lure has
         * actually reached this pocket. A released empty/in-flight cast still
         * retracts. Once the authored pull starts, release cannot skip its
         * original take event; context/damage/target cancellation still can. */
        if(s->phase==MG83_HOOKED&&s->lure==MG83_LURE_HOOK&&latched_target(s,in))
            phase(s,in,out,MG83_PULL);
        else phase(s,in,out,MG83_AWAY);
        out->reason=MG83_REASON_RELEASE;
    }
    if((s->lure==MG83_LURE_FLY||s->lure==MG83_LURE_HOOK)&&!latched_target(s,in)) {
        phase(s,in,out,MG83_AWAY);out->reason=MG83_REASON_TARGET;
    }
    for(int iteration=0;iteration<16;++iteration) {
        int old_phase=s->phase,old_lure=s->lure;
        int air=(in->flags&MG83_AIRBORNE)!=0;
        if(s->lure==MG83_LURE_HANG&&s->phase==MG83_HELD&&eligible(in)&&
           length(sub(in->pocket_origin,in->tip_position))<250.0f) {
            s->target=in->target;s->entry=in->entry;s->pocket_index=in->pocket_index;
            s->lure=MG83_LURE_FLY;s->lure_time=in->now;
        } else if(s->lure==MG83_LURE_FLY&&in->now-s->lure_time>CAST_TIME) {
            s->lure=MG83_LURE_HOOK;s->lure_time=in->now;
        } else if(s->lure==MG83_LURE_HOOK&&s->phase==MG83_HOOKED&&
                  (length(sub(in->pocket_origin,in->tip_position))>400.0f || in->now-s->lure_time>=.65f)) {
            phase(s,in,out,MG83_PULL);
        }
        /* A lure transition may have started a different clip. Completion of
         * the old held/hooked clip cannot finish this newly owned pull clip. */
        int ready=(in->flags&MG83_ANIMATION_FINISHED)&&in->animation_serial==s->animation_serial;
        switch(s->phase) {
        case MG83_DEPLOY:if(ready) phase(s,in,out,MG83_HELD);break;
        case MG83_HELD:case MG83_AIR:
            phase(s,in,out,air?MG83_AIR:s->lure==MG83_LURE_HOOK?MG83_HOOKED:MG83_HELD);break;
        case MG83_HOOKED:case MG83_HOOKED_AIR:
            phase(s,in,out,air?MG83_HOOKED_AIR:MG83_HOOKED);break;
        case MG83_PULL:
            if(ready) {
                if(s->take_issued) phase(s,in,out,
                    (in->flags&MG83_BUTTON_HELD)?MG83_HELD:MG83_AWAY);
                else drop(s,in,out,MG83_REASON_MISSING_PULL_EVENT);
            }
            break;
        case MG83_AWAY:if(ready) drop(s,in,out,MG83_REASON_FINISHED);break;
        default:break;
        }
        if(s->phase==MG83_OFF||(s->phase==old_phase&&s->lure==old_lure)) break;
    }
    if(s->phase!=MG83_OFF) {
        physics(s,in);
        if(!vector_ok(s->lure_position)||!vector_ok(s->lure_velocity)||!vector_ok(s->lure_direction)||
           !finite(s->line_length)||s->line_length<0.0f||s->line_length>1e7f)
            drop(s,in,out,MG83_REASON_NUMERIC);
    }
    publish(s,in,out);
}
void mg83_event(Mg83State *s,const Mg83Input *in,const Mg83Event *event,Mg83Output *out) {
    clear(out,sizeof(*out));out->take_index=-1;
    if(!context(s,in,out,1)) {publish(s,in,out);return;}
    if(!(in->flags&MG83_BUTTON_HELD)&&s->phase!=MG83_PULL) {
        phase(s,in,out,MG83_AWAY);out->reason=MG83_REASON_RELEASE;publish(s,in,out);return;
    }
    if((s->lure==MG83_LURE_FLY||s->lure==MG83_LURE_HOOK)&&!latched_target(s,in)) {
        phase(s,in,out,MG83_AWAY);out->reason=MG83_REASON_TARGET;publish(s,in,out);return;
    }
    if(s->phase==MG83_PULL&&s->lure==MG83_LURE_HOOK&&!s->take_issued&&
       event&&event->event_id==MG83_PULL_EVENT&&event->source_asset==MG83_PULL_ASSET&&
       event->animation_serial==s->animation_serial&&event->animation_serial!=0) {
        if(latched_target(s,in)) {
            out->take_target=s->target;out->take_entry=s->entry;out->take_index=s->pocket_index;
            s->take_issued=1;hang(s,in); /* Commit before the bridge can reenter. */
            out->commands|=MG83_TAKE_ENTRY;
        } else {phase(s,in,out,MG83_AWAY);out->reason=MG83_REASON_TARGET;}
    }
    publish(s,in,out);
}
