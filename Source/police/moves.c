/* v1481 gameplay additions.  All offsets are the checked 1470 runtime ABI,
 * not the newer SafeHouse source layout.  The source is used for semantics.
 * Murray's carried object remains owned by native carry/physics code. */
#include "officers.h"
#include "player_jet.h"
#include "original_moves.h"
#include "sly_audio.h"

extern H int tri_paused;
extern H unsigned char tri_pad_enabled;
extern H MS void *mv_player_data(void *),*mv_murray(void *),*mv_sly(void *);
extern H MS void *mv_carry_owner(void *,unsigned),*mv_take_pocket(void *);
extern H unsigned char mv_pocket_map[];
extern H MS void mv_carry_update_native(void *),mv_carry_move(void *,int);
extern H MS unsigned mv_take_press(void *,unsigned,float),mv_press_within(void *,unsigned,float);
extern H MS float mv_event_time(void *,int);
extern H MS void *mv_clip_data(void *);
extern H MS void mv_asega_seek_time(void *,float);
extern H MS bool mv_retracted(const void *);
extern H MS bool mv_power_owned(int);
extern H MS void mv_actor_anim(void **,void **,void *,void *,float,float,int,void *,int,unsigned,bool);
extern H MS void mv_sly_input_native(void *),mv_sly_state(void *,int,int),mv_sly_mode(void *,int);
extern H MS void mv_jump(void *,int,int,void *),mv_set_velocity(void *,const OBVec3 *);
extern H MS OBVec3 *mv_velocity(OBVec3 *,void *);
extern H MS bool mv_is_carm(const void *),mv_derived(const void *,int),mv_surprised(void *,void *,uint64_t);
extern H MS void *mv_contact_native(OBContact *);

static bool finite(float x) { union{float f;unsigned u;}q={x};return (q.u&0x7f800000u)!=0x7f800000u; }
static bool playable(void) {
    return world_ptr && (tri_pad_enabled&2) && !tri_paused && !scene_rebuild && !in_safehouse
        && !native_replay() && !native_cutscene() && !native_debug_menu() && !native_gadgets() && !native_shop();
}
static void *pad(void *lo) { void *p=mv_player_data(lo);return p?P(p,0):0; }

/* Read-only traversal of the runtime's own std::unordered_map list.  Its
 * PocketOf operator[] would insert a default record; do not call it here. */
static void *existing_pocket(void *lo) {
    size_t count=*(size_t *)(mv_pocket_map+0x18);
    if(count>65536)return 0;
    void *node=P(mv_pocket_map,0x10);
    for(size_t n=0;node&&n<count;n++,node=P(node,0))
        if(P(node,8)==lo)return (char *)node+16;
    return 0;
}

/* No retained guard/actor pointer is dereferenced until a fresh native lookup
 * has independently established its identity in the current world/frame. */
static struct {
    void *actor,*world,*lo,*guard,*clip,*source;
    unsigned serial,frame;
    float last,observed,clip_time;
    bool shaken,playing,paid;
} shake;

enum { SHAKE_FRAMES=45 };
#define SHAKE_SPEED 1.25f
#define SHAKE_LOOT_TIME (16.f/60.f) /* source ASEGA time, not wall-clock time */
#define SHAKE_CLIP_DURATION ((float)SHAKE_FRAMES/60.f)
#define SHAKE_ENTRY_TIME (6.f/60.f) /* original 0x1CD arrival marker */
#define SHAKE_STOP_TIME (35.f/60.f) /* original native kind6 retraction event */
#define SHAKE_DURATION (SHAKE_STOP_TIME/SHAKE_SPEED)

static void shake_restore(void *m) {
    if(shake.playing&&shake.actor==m&&shake.world==world_ptr&&world_ptr
        &&shake.serial==U(world_ptr,0)&&P(m,8)==shake.lo
        &&I(m,0x13d4)==5&&I(m,0x1420)==-1&&I(m,0x1424)==0&&P(m,0xac8)==shake.clip
        &&P(shake.clip,0x10)==shake.source) {
        mv_carry_move(m,-1);mv_carry_move(m,0);
    }
    shake.playing=false;shake.paid=false;
}

/* Original Sly3 shake 541, loaded and owned by the native Sly2 world.
 * Its mapped curves drive the actual body, both arms, hands and IK channels.
 * Continuous native playback preserves the authored accelerations; there is
 * no pickup-clip reversal, per-frame cursor seeking or synthetic oscillation. */
static bool shake_begin(void *m,float now) {
    void *source=mv_original_murray_shake(P(m,8));
    void *data=source?mv_clip_data(source):0;
    if(!data||F(data,0)!=SHAKE_CLIP_DURATION)return false;
    /* Native standing carry retains the held object's established parent and
     * grip controllers. A normal seeking entry blends into the authored pose.
     * No carry-use attachment or guard transform is replaced. */
    mv_carry_move(m,0);
    mv_actor_anim((void **)((char*)m+0xac8),(void **)((char*)m+0xad0),P(m,8),source,
                  0.f,SHAKE_SPEED,1,0,-1,4,false);
    void *anim=P(m,0xac8);
    if(!anim||P(anim,0x10)!=source||mv_retracted(anim)) {
        mv_carry_move(m,-1);mv_carry_move(m,0);return false;
    }
    /* Sly3 applies its 0x1CD marker as a seek deadline. Sly2 has the same
     * native controller API but does not read that marker in ApplyAseg. */
    mv_asega_seek_time(anim,now+SHAKE_ENTRY_TIME/SHAKE_SPEED);
    shake.clip=anim;shake.source=source;shake.playing=true;shake.paid=false;
    shake.last=shake.observed=now;shake.clip_time=0.f;shake.shaken=true;
    murray_audio_begin(P(m,8));
    return true;
}

static void shake_loot(void *owner,void *guard) {
    void *p=existing_pocket(owner);
    /* The same finite inventory used by Sly. No new record or refill. */
    if(p&&P(guard,0x480)&&I(p,0x80)>0&&I(p,0x80)<=8&&I(p,0x84)>=0&&I(p,0x84)<I(p,0x80))
        mv_take_pocket(owner);
}

MS void mv_murray_update(void *m) {
    void *lo=m?P(m,8):0,*owner=0,*guard=0,*pc=0;
    bool basic=lo&&world_ptr&&!scene_rebuild&&native_player(world_ptr)==lo&&mv_murray(lo)==m
        &&I(m,0x13d4)==5&&I(m,0x1420)==-1&&P(m,0x1428);
    /* Native SetMurrayState(4 -> 5) first calls SetMurrayCarry(-1).
     * Phase 2 belongs to the pickup transition, not the held state. */
    if(basic) {
        owner=mv_carry_owner(P(m,0x1428),0x180);
        guard=owner?native_guard(owner):0;
        basic=guard&&P(guard,0)==owner&&B(owner,0x92)&&((pc=pad(lo))!=0);
    }
    bool live=basic&&playable();
    if(!live) {
        if(lo&&world_ptr&&!scene_rebuild&&mv_murray(lo)==m)shake_restore(m);
        shake.actor=0;shake.playing=false;shake.shaken=false;shake.paid=false;
        mv_carry_update_native(m);return;
    }
    float now=F(clock_state,0);unsigned frame=(unsigned)native_frame,serial=U(world_ptr,0);
    bool same=shake.actor==m&&shake.lo==lo&&shake.guard==owner&&shake.world==world_ptr
        &&shake.serial==serial&&frame-shake.frame<=1u&&finite(now)&&now>=shake.observed;
    if(!same) {shake_restore(m);shake.shaken=false;}
    shake.actor=m;shake.lo=lo;shake.guard=owner;shake.world=world_ptr;
    /* Keep continuity separate from the action/cooldown origin. A rewind
     * inside this action must cancel it even if time is still after start. */
    shake.serial=serial;shake.frame=frame;shake.observed=now;
    /* Native Square throw and owned Atlas Cross are always immediate, even
     * during the shake. No input level or native timestamp is fabricated. */
    bool priority=(U(pc,0x28)&0x80)||mv_press_within(pc,0x80,0.f)
        ||(mv_press_within(pc,0x40,.1f)&&mv_power_owned(18));
    if(priority) {shake_restore(m);mv_carry_update_native(m);return;}
    unsigned pressed=mv_take_press(pc,0x20,0.f); /* Consume even during recovery. */
    if(shake.playing) {
        if(P(m,0xac8)!=shake.clip||I(m,0x1424)!=0||P(shake.clip,0x10)!=shake.source) {
            shake.playing=false;shake.paid=false;
        } else {
            float at=F(shake.clip,0x20); /* verified native ASEGA::t */
            bool ended=mv_retracted(shake.clip);
            /* Payout follows the original animation marker. Clock stalls,
             * paused animations and a source-time rewind cannot produce loot
             * independently of the motion the native controller has played. */
            if(!finite(at)||at<0.f||at+.00001f<shake.clip_time
                ||at>SHAKE_CLIP_DURATION+.0001f)shake_restore(m);
            else if(ended&&at<SHAKE_STOP_TIME-.0001f)shake_restore(m);
            else {
                shake.clip_time=at;
                if(!shake.paid&&at>=SHAKE_LOOT_TIME) {
                    shake.paid=true;shake_loot(owner,guard);
                }
                /* Let the preserved native event own the exact finish.
                 * Its parsed frame time can differ by one float ULP from a
                 * separately divided constant; polling that constant could
                 * cut off a frame before the original event is dispatched. */
                if(!ended)return;
                shake_restore(m);
            }
        }
    }
    if(pressed&&finite(now)&&(!shake.shaken||now-shake.last>=SHAKE_DURATION)) {
        if(shake_begin(m,now))return;
    }
    mv_carry_update_native(m);
}

#include "moves_sly.inc"
