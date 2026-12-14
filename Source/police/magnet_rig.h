#ifndef CARMELITA_MAGNET_RIG_H
#define CARMELITA_MAGNET_RIG_H
#include <stdbool.h>
#define MG84_MS __attribute__((ms_abi,visibility("hidden")))
/* Fresh live native Sly2 Bentley root, not ACTOR/JT or the source donor. */
MG84_MS int mg84_rig_ready(void *root);
MG84_MS void *mg84_clip(void *root,int source_oid);
/* All imported clips store quarter-frame keys on a fourfold time base.
 * Native ASEG::svt=4 automatically preserves authored wall duration when
 * ApplyAsegCur receives speed1. Divide ASEGA::t by this for model/source age. */
MG84_MS float mg84_clip_rate(int source_oid);
/* SysV ABI: renderer helper, original rod-root frame in current world. */
__attribute__((visibility("hidden")))
bool mg_rig_mount(void *root,float out[16]);
#endif
