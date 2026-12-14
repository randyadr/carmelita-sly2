/* Original Sly 3 Triangle combos on the validated Sly 2 JT rig.
 * The authored clips and ASEGA cursor own the progression. In particular,
 * this does not wait for Sly 2's transient state 5/substate 4 between strikes.
 * Charge: native 5/6 carrier. Standing finisher: native 5/8 carrier (one
 * complete original clip). Cross: independent native animation overlay over
 * the native normal jump, so landing cannot cut off its 50-frame animation.
 * Native damage, contacts, input timestamps and jump physics remain native.
 */
#include "original_sly.h"
#include "sly_fx.h"
#include "sly_audio.h"
extern H MS void mv_retract_anim(void **);
extern H MS void *mv_combo_near(void *,void *,int);
extern H MS bool mv_sly_collision_ready(void *);
extern H MS void mv_sly_collision_tick(void *,int,float);
extern H MS void mv_sly_collision_contact(OBContact *);

enum {COMBO_OFF,COMBO_CHARGE,COMBO_SPIN,COMBO_PUSH,COMBO_JUMP,COMBO_FOLLOW};
static struct {
    void *actor,*lo,*world,*clip,*source,*sma;
    unsigned serial,frame,pending;
    int phase,level,oid,root_oid;
    float observed,clip_time,pressed[4];
    bool overlay,follow;
} combo;

#define COMBO_WINDOW (20.f/60.f)
#define COMBO_BUFFER .35f

static float combo_duration(void *source) {
    void *d=source?mv_clip_data(source):0;
    float t=d?F(d,0):0.f;
    return finite(t)&&t>.01f&&t<10.f?t:0.f;
}
static bool combo_ground(void *p) {
    int s=I(p,0x1410);
    return s==0||s==1||s==10||s==12||(s==5&&I(p,0x1418)<6);
}
static bool combo_match(void *p) {
    return p&&combo.actor==p&&world_ptr&&combo.world==world_ptr
        &&combo.serial==U(world_ptr,0)&&P(p,8)==combo.lo;
}
static bool combo_main_owned(void *p) {
    return combo.clip&&P(p,0xac8)==combo.clip&&P(combo.clip,0x10)==combo.source;
}
static bool combo_carrier(void *p) {
    if(combo.overlay)return I(p,0x1410)==2||combo_ground(p);
    return I(p,0x1410)==5&&I(p,0x1418)==
        ((combo.phase==COMBO_SPIN||combo.phase==COMBO_PUSH)?8:6);
}
static bool combo_owned(void *p) {
    if(!combo.phase||!combo_match(p)||!combo_carrier(p)||!combo.clip)return false;
    if(combo.overlay)return P(combo.clip,0x10)==combo.source&&P(combo.clip,0x18)==combo.lo;
    return combo_main_owned(p);
}
/* Renderer-only attachment tracks use this exact current ASEGA cursor after
 * native animation update. The holder and owner checks prevent following a
 * retracted or foreign animation through a cached pointer. */
H bool mv_sly_effect_time(void *root,void *source,float *at) {
    if(!at||!root||root!=combo.lo||source!=combo.source||!world_ptr||scene_rebuild||!playable()
       ||combo.world!=world_ptr||combo.serial!=U(world_ptr,0))return false;
    void *lo=mv_combo_near(world_ptr,0,combo.root_oid);
    if(lo!=root)return false;
    void *actor=mv_sly(lo);
    if(actor!=combo.actor||!combo_owned(actor))return false;
    float t=F(combo.clip,0x20);
    if(!finite(t)||t<0.f||t>combo_duration(source)+.001f)return false;
    *at=t;return true;
}
static void combo_stop(void *p,bool restore) {
    bool same=!scene_rebuild&&combo_match(p);
    /* A character switch can invoke the hook with a different actor while
     * the old Sly is still alive. Resolve that old owner from the current
     * world's object list before touching either its actor or our overlay.
     * A lost/rebuilt world is never searched through cached pointers. */
    if(!same&&combo.phase&&world_ptr&&combo.world==world_ptr&&!scene_rebuild
        &&combo.serial==U(world_ptr,0)) {
        void *lo=mv_combo_near(world_ptr,0,combo.root_oid);
        if(lo&&lo==combo.lo) {
            void *old=mv_sly(lo);
            if(old&&old==combo.actor&&P(old,8)==lo) {p=old;same=true;}
        }
    }
    bool own=same&&combo_owned(p);
    bool main=same&&!combo.overlay&&combo_main_owned(p);
    /* WrapAsega has already fired the authored end events with speed zero.
     * Distinguish that native endpoint from an early interruption before we
     * retract/release a holder. Endpoint one-shots may finish naturally. */
    bool finished=same&&sly_audio_completed(combo.lo,combo.source);
    if(!finished&&same&&combo.clip&&(combo.overlay?own:main)&&P(combo.clip,0x10)==combo.source&&P(combo.clip,0x18)==combo.lo){
        float end=combo_duration(combo.source),at=F(combo.clip,0x20);
        finished=end>0.f&&finite(at)&&at>=end-.0001f&&at<=end+.0001f&&mv_retracted(combo.clip);
    }
    int phase=combo.phase;
    combo.phase=COMBO_OFF;combo.pending=0;combo.follow=false;
    if(same&&phase) {
        /* Only the overlay has its own native holder. The other phases use
         * the actor's holder; retracting a copied pointer would lose a ref. */
        if(combo.overlay&&combo.clip)mv_retract_anim(&combo.clip);
        else if(main)mv_retract_anim((void**)((char*)p+0xac8));
        /* End events disable the source sensor first; restore its original
         * shape before a subsequent native state can enable that sensor. */
        mv_sly_collision_tick(combo.lo,0,0.f);
        if(restore&&own&&!combo.overlay)mv_sly_state(p,0,-1);
    }
    if(finished)sly_audio_finish(combo.lo);else sly_audio_release(combo.lo);
    sly_fx_release(combo.lo);
    combo.clip=combo.source=combo.sma=0;combo.overlay=false;combo.oid=0;
}

/* Called by the original windup release branch. Preserve its Square-held
 * condition outside the exact original charge/follow-up that we own. */
MS bool mv_keep_charge(void *p,void *pc) {
    return (pc&&(U(pc,0x28)&0x80)) ||
        ((combo.phase==COMBO_CHARGE||combo.phase==COMBO_FOLLOW)
        &&combo.frame==(unsigned)native_frame&&combo_owned(p));
}
static bool combo_stealth_target(void *p) {
    void *lo=P(p,8),*t=P(p,0xb68),*g=t?native_guard(t):0;
    if(!g||!B(t,0x92)||!mv_surprised(g,lo,1ull<<6))return false;
    OBVec3 a,b;native_position(&a,lo);native_position(&b,t);
    float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
    return finite(x)&&finite(y)&&finite(z)&&x*x+y*y<160000.f&&z>-350.f&&z<350.f;
}
static int combo_oid(int phase,int level) {
    if(phase==COMBO_CHARGE)return 8252-2*level;
    if(phase==COMBO_SPIN)return 8244-2*level;
    if(phase==COMBO_PUSH)return 8238-2*level;
    if(phase==COMBO_JUMP)return 8232-2*level;
    return phase==COMBO_FOLLOW?8244:0;
}
static float combo_speed(int oid) {
    if(oid==8226)return .9f;
    if(oid==8238||oid==8242)return 2.f;
    if(oid==8240||oid==8244)return 1.5f;
    return 1.f;
}
static bool combo_assets(void *lo) {
    /* Preflight the complete selected moveset before taking Triangle. A
     * missing/incompatible donor leaves the native input path available. */
    for(int oid=8226;oid<=8250;oid+=2)
        if(!combo_duration(mv_original_sly_clip(lo,oid)))return false;
    return mv_sly_collision_ready(lo);
}
static bool combo_begin(void *p,int phase,int level) {
    int oid=combo_oid(phase,level);
    void *lo=P(p,8),*source=mv_original_sly_clip(lo,oid);
    if(!source||!combo_duration(source))return false;
    /* Retract the old clip before restoring the physical sensor: its native
     * end event must not turn off a sensor enabled by the next native state. */
    if(combo.overlay&&combo.clip)mv_retract_anim(&combo.clip);
    else if(combo.phase&&combo_main_owned(p))mv_retract_anim((void**)((char*)p+0xac8));
    if(combo.phase)mv_sly_collision_tick(lo,0,0.f);
    combo.phase=COMBO_OFF;combo.pending=0;combo.follow=false;combo.sma=0;
    combo.clip=0;combo.source=source;combo.level=level;combo.oid=oid;
    combo.overlay=phase==COMBO_JUMP;combo.clip_time=0.f;
    if(combo.overlay) {
        /* Sly 3's jump kind 0x12 is not the same kind in Sly 2. Use the
         * verified normal jump and keep the authored attack as an overlay.
         * Its source priority 2 lets it survive the native landing clip. */
        mv_sly_state(p,0,-1);mv_sly_mode(p,-1);
        mv_jump((char*)p+0xd0,1,0,0);
        sly_fx_bind(lo,source);
        mv_actor_anim(&combo.clip,&combo.sma,lo,source,0.f,combo_speed(oid),1,0,-1,4,false);
    } else {
        mv_sly_mode(p,-1);
        mv_sly_state(p,5,(phase==COMBO_SPIN||phase==COMBO_PUSH)?8:6);
        sly_fx_bind(lo,source);
        mv_actor_anim((void**)((char*)p+0xac8),(void**)((char*)p+0xad0),lo,source,
                      0.f,combo_speed(oid),1,0,-1,4,false);
        combo.clip=P(p,0xac8);
    }
    combo.phase=phase;
    if(!combo_owned(p)||mv_retracted(combo.clip)) {
        combo_stop(p,true);return false;
    }
    mv_sly_collision_tick(lo,oid,0.f);
    return true;
}
static void combo_queue(void *pc,float now) {
    unsigned fresh=mv_take_press(pc,0xf0,0.f);
    for(int i=0;i<4;i++) {
        unsigned bit=0x10u<<i;
        if(fresh&bit) {combo.pending|=bit;combo.pressed[i]=now;}
        if((combo.pending&bit)&&now-combo.pressed[i]>COMBO_BUFFER)combo.pending&=~bit;
    }
}
static unsigned combo_choice(void) {
    /* Matches the original definitions' same-tier tie priority. */
    if(combo.pending&0x80)return 0x80;
    if(combo.pending&0x20)return 0x20;
    if(combo.pending&0x40)return 0x40;
    return combo.pending&0x10;
}

MS void mv_sly_input(void *p) {
    void *lo=p?P(p,8):0,*pc=0;
    bool actor=lo&&world_ptr&&!scene_rebuild&&mv_sly(lo)==p&&!mv_is_carm(lo);
    bool live=actor&&native_player(world_ptr)==lo&&playable()&&((pc=pad(lo))!=0);
    if(!live) {
        combo_stop(p,true);mv_sly_input_native(p);pj_tick();return;
    }
    unsigned frame=(unsigned)native_frame;
    float now=F(clock_state,0);
    if(!finite(now)) {combo_stop(p,true);mv_sly_input_native(p);pj_tick();return;}
    if(!combo_match(p)||frame-combo.frame>1u||now<combo.observed)combo_stop(p,true);
    combo.actor=p;combo.lo=lo;combo.world=world_ptr;combo.serial=U(world_ptr,0);
    combo.root_oid=I(lo,0x40);
    combo.frame=frame;combo.observed=now;
    if(!combo.phase)mv_sly_collision_tick(lo,0,0.f);
    if(combo.phase) {
        if(!combo_owned(p))combo_stop(p,false);
        else if(U(pc,0x28)&8)combo_stop(p,true); /* R1 releases into native movement. */
        else {
            float at=F(combo.clip,0x20),end=combo_duration(combo.source);
            bool retracted=mv_retracted(combo.clip);
            if(!finite(at)||at<0.f||at+.0001f<combo.clip_time||at>end+.0001f)
                combo_stop(p,true);
            else {
                combo.clip_time=at;
                /* End messages can finish the native carrier before this
                 * input tick. Release a completed owned clip before taking
                 * a new face-button edge, so that edge reaches the normal
                 * admission/native path below instead of the old charge. */
                if(retracted)combo_stop(p,true);
                else if(combo.phase==COMBO_CHARGE) {
                    combo_queue(pc,now);
                    unsigned choice=combo_choice();
                    if(combo.follow)combo_begin(p,COMBO_FOLLOW,combo.level);
                    else if(at>=COMBO_WINDOW&&choice) {
                        combo.pending=0;
                        if(choice==0x80)combo_begin(p,COMBO_SPIN,combo.level);
                        else if(choice==0x20)combo_begin(p,COMBO_PUSH,combo.level);
                        else if(choice==0x40)combo_begin(p,COMBO_JUMP,combo.level);
                        else if(combo.level<3)combo_begin(p,COMBO_CHARGE,combo.level+1);
                    }
                } else if(combo.phase==COMBO_JUMP) {
                    /* Its source event0x2A2 opens the next action at frame30.
                     * A new grounded Triangle starts another charge. Other
                     * fresh face inputs release this overlay, then the real
                     * native input path handles that same unmodified edge. */
                    if(at<30.f/60.f)mv_take_press(pc,0xf0,0.f);
                    else {
                        unsigned fresh=mv_press_within(pc,0xf0,0.f);
                        if(fresh) {
                            if(fresh==0x10&&combo_ground(p)&&!combo_stealth_target(p)) {
                                mv_take_press(pc,0x10,0.f);combo_begin(p,COMBO_CHARGE,1);
                            } else combo_stop(p,false);
                        }
                    }
                }
                if(combo.phase)mv_sly_collision_tick(lo,combo.oid,combo.clip_time);
            }
        }
    }
    /* Re-evaluate the current native state after cleanup. A stale phase
     * from the preceding frame must not route a fresh Triangle to the
     * original uppercut on the first input after an authored endpoint. */
    if(!combo.phase&&combo_ground(p)&&!(U(pc,0x28)&8)
        &&(I(p,0x1420)==-1||I(p,0x1430))&&mv_press_within(pc,0x10,COMBO_BUFFER)
        &&!combo_stealth_target(p)&&combo_assets(lo)) {
        mv_take_press(pc,0x10,COMBO_BUFFER);
        combo_begin(p,COMBO_CHARGE,1);
    }
    /* Always delegate: damage, native transitions, foot/floor bookkeeping
     * and the shared Sly/Carmelita jetpack service must continue to run. */
    mv_sly_input_native(p);pj_tick();
    if(combo.phase&&!combo_owned(p))combo_stop(p,false);
}

/* Keep the native contact result, state change, damage and recent-contact
 * suppression. The source's follow clip only reacts to accepted bit0. The
 * transition itself is deferred until input, outside the collision callback.
 * No radial hit, guard search or invented velocity impulse is added here. */
MS void *mv_combo_contact(OBContact *hit) {
    void *original_other=hit?hit->other:0;
    if(hit&&combo.phase&&world_ptr&&combo.world==world_ptr
        &&combo.serial==U(world_ptr,0)&&hit->sender==combo.lo&&playable()
        &&native_player(world_ptr)==combo.lo) {
        void *p=mv_sly(combo.lo);
        if(p&&p==combo.actor&&!mv_is_carm(combo.lo)&&combo_owned(p)) {
            /* Physics follows UpdateAsegas: refresh the token with the live
             * native cursor, rather than the prior input frame's time. The
             * authored native events own sensor activation/deactivation. */
            float at=F(combo.clip,0x20);
            if(finite(at)&&at>=0.f&&!mv_retracted(combo.clip)) {
                mv_sly_collision_tick(combo.lo,combo.oid,at);
                mv_sly_collision_contact(hit);
            }
        }
    }
    void *accepted=mv_contact_native(hit);
    if(hit)hit->other=original_other;
    if(!accepted||!hit||!(hit->accepted&1)||combo.phase!=COMBO_CHARGE
        ||hit->sender!=combo.lo||combo.frame!=(unsigned)native_frame||!world_ptr
        ||combo.world!=world_ptr||combo.serial!=U(world_ptr,0)||!playable()
        ||native_player(world_ptr)!=combo.lo)return accepted;
    void *p=mv_sly(combo.lo);
    if(p&&p==combo.actor&&!mv_is_carm(combo.lo)&&combo_owned(p))combo.follow=true;
    return accepted;
}
