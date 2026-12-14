#ifndef CARMELITA_MAGNET_CORE83_H
#define CARMELITA_MAGNET_CORE83_H

/* Pure controller for the original Sly 3 Pick Pocket Pole. No engine layout,
 * native pointer or gadget-number assumptions are made here. See HANDOFF.md. */
#include <stdint.h>

enum {
    MG83_HELD_ASSET=613, MG83_HOOKED_ASSET=614, MG83_DEPLOY_ASSET=615,
    MG83_AIR_ASSET=616, MG83_PULL_ASSET=617, MG83_AWAY_ASSET=618,
    MG83_ROD_ASSET=619, MG83_TIP_ASSET=620, MG83_LINE_ASSET=621,
    MG83_LURE_ASSET=622, MG83_PULL_EVENT=0x185
};
enum Mg83Phase {
    MG83_OFF=-1, MG83_DEPLOY=0, MG83_HELD=1, MG83_AIR=2,
    MG83_PULL=3, MG83_HOOKED=4, MG83_HOOKED_AIR=5, MG83_AWAY=6
};
enum Mg83Lure { MG83_LURE_HIDDEN=-1, MG83_LURE_HANG=0,
                MG83_LURE_FLY=1, MG83_LURE_HOOK=2 };
enum Mg83InputFlags {
    MG83_LIVE=1u<<0, MG83_IS_BENTLEY=1u<<1, MG83_ASSETS_READY=1u<<2,
    MG83_BUTTON_HELD=1u<<3, MG83_START_PRESSED=1u<<4, MG83_CAN_START=1u<<5,
    MG83_AIRBORNE=1u<<6, MG83_TARGET_VALID=1u<<7, MG83_POCKET_EXISTS=1u<<8,
    MG83_POCKET_READY=1u<<9, MG83_POCKET_SAFE=1u<<10,
    MG83_ANIMATION_FINISHED=1u<<11, MG83_PLANTED_OBJECT=1u<<12,
    /* OWNER_VALID says this exact world/actor can safely be cleaned up even
     * during a menu or pause. LIVE instead means gameplay may advance. */
    MG83_OWNER_VALID=1u<<13,
    /* Damage, death, cutscene takeover, another ability, or forced movement. */
    MG83_INTERRUPTED=1u<<14
};
enum Mg83Commands {
    MG83_SET_ANIMATION=1u<<0, MG83_DROP_OWNERSHIP=1u<<1,
    MG83_TAKE_ENTRY=1u<<2
};
enum Mg83Reason {
    MG83_REASON_NONE=0, MG83_REASON_CONTEXT, MG83_REASON_ASSETS,
    MG83_REASON_OWNER, MG83_REASON_CLOCK, MG83_REASON_ANIMATION,
    MG83_REASON_TARGET, MG83_REASON_RELEASE, MG83_REASON_FINISHED,
    MG83_REASON_MISSING_PULL_EVENT, MG83_REASON_NUMERIC
};
enum Mg83Movement { MG83_MOVE_NATIVE=0, MG83_MOVE_HOLD_WALK=1,
                    MG83_MOVE_PULL_CURVE_REVERSED=2 };

typedef struct { float x,y,z; } Mg83Vec;

typedef struct {
    /* Nonzero opaque instance/generation identities, not bare reusable OIDs.
     * The bridge freshly validates them before every snapshot and every effect. */
    uint64_t world, actor, target, entry, frame;
    uint64_t animation_serial;
    uint32_t flags;
    int target_kind, pocket_mode, pocket_count, pocket_index;
    float now, dt;
    Mg83Vec tip_position, tip_velocity;
    Mg83Vec pocket_origin, hook_position, hook_velocity;
} Mg83Input;

typedef struct {
    uint64_t animation_serial;
    int source_asset, event_id;
} Mg83Event;

typedef struct {
    uint32_t commands;
    int reason, phase, lure, rod_visible, target_lock, movement;
    /* Every SET_ANIMATION phase command also requires zeroing the owned
     * actor velocity, as SetFishState3 does. Primary ID 0 plus hold_blend=1
     * requests the source's held-object walk blend. The Sly2 bridge must
     * implement this locomotion; this controller supplies no native helper. */
    int primary_asset, upper_asset, primary_mode, upper_mode, hold_blend;
    uint64_t animation_serial;
    uint64_t owner_world, owner_actor, face_target;
    /* DROP may request native cleanup only if fresh owner identities match.
     * If false, forget old handles without dereferencing a departed world. */
    int native_cleanup_allowed;
    /* A TAKE command is an already committed single attempt. The bridge must
     * revalidate this exact entry/index, invoke native PloTakePocket once, and
     * never retry on a null returned reward (the index may already advance). */
    uint64_t take_target, take_entry;
    int take_index;
    Mg83Vec lure_position, lure_velocity, lure_direction;
    float line_length;
} Mg83Output;

typedef struct {
    uint64_t world, actor, target, entry, last_frame;
    uint64_t animation_serial, serial_counter;
    float last_now, phase_time, lure_time, line_length;
    Mg83Vec lure_position, lure_velocity, lure_direction;
    int phase, lure, pocket_index, rod_visible, take_issued;
    /* Cancellation while the gadget is held remains blocked through resume.
     * A release followed by a new press is required to start again. */
    int clock_valid, blocked_until_release;
} Mg83State;

void mg83_init(Mg83State *state);
void mg83_step(Mg83State *state, const Mg83Input *input, Mg83Output *output);
void mg83_event(Mg83State *state, const Mg83Input *input,
                const Mg83Event *event, Mg83Output *output);

#endif
