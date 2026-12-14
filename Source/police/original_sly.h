#ifndef CARMELITA_ORIGINAL_SLY_H
#define CARMELITA_ORIGINAL_SLY_H
/* Resolve the live JT root freshly before calling. source_oid is the original
 * Sly3 animation object ID (8226 through8250 in steps of2). */
__attribute__((ms_abi,visibility("hidden")))
void *mv_original_sly_clip(void *root,int source_oid);
/* Check pointer membership and the full decoded payload of an authored kind0
 * event before its sound ID can reach the private Sly3 bank adapter. */
__attribute__((visibility("hidden")))
int mv_original_sly_audio_event(void *source,void *event);
__attribute__((visibility("hidden")))
int mv_original_sly_endpoint_event(void *source,void *event);
#endif
