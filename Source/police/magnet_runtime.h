#ifndef CARMELITA_MAGNET_RUNTIME84_H
#define CARMELITA_MAGNET_RUNTIME84_H
#include "officers.h"

/* Read-only UI queries. Readiness imports assets and is game-thread only. */
H void *mg84_current_bentley(void);
H bool mg84_ready(void *actor);
H bool mg84_active(void);
H void mg84_tick_ui(void);
/* Call from the serial render-preparation pass, before model append. This
 * observes pause/switch/removal even when Bentley's update is suppressed. */
H void mg84_render_tick(void);

/* Four exact native callsites; each original function runs exactly once. */
H MS void mg84_abilities(void *actor);
H MS void mg84_transitions(void *actor);
H MS void mg84_message(void *actor,int kind,void *payload);
H MS void mg84_after_update(void *actor);

#endif
