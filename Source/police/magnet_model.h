#ifndef CARMELITA_MAGNET_MODEL84_H
#define CARMELITA_MAGNET_MODEL84_H
#include <stdbool.h>
/* root is the current standing Bentley ALO, validated by the runtime bridge.
 * clip is source OID613/614/615/617/618. age is forward elapsed seconds;
 * source618's authored reverse playback is already baked into its frames.
 * Call preparation from PlaceScene's serial stage after target arm pose.
 * Geometry stays in three persistent render-only ALOs, never actor lists. */
bool mg_model_ready(void *root);
bool mg_model_tip(void *root,int clip,float age,float dt,float tip[3],float velocity[3]);
void mg_model_update(void *root,int clip,float age,const float lure[3],const float direction[3],bool visible);
void mg_model_hide(void);
void mg_model_append(void *vector);
bool mg_model_owns(const void *object);
bool mg_model_visible(const void *object);
#endif
