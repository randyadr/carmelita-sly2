#ifndef CARMELITA_SLY_AUDIO_1490_H
#define CARMELITA_SLY_AUDIO_1490_H
#include "officers.h"
/* Exact native kind0 events from the owned private combo clips. A handled
 * event must never be forwarded into Sly2's unrelated world sound-ID map. */
bool sly_audio_event(void *anim,void *event);
void sly_audio_bind(void *root,void *source);
/* A native authored endpoint may let its already-started one-shots finish.
 * Interruptions use release and mute immediately. Neither path starts audio. */
void sly_audio_finish(void *root);
/* Read a completion token recorded inside a validated live end callback;
 * never dereference a cached ASEGA after the native holder has released it. */
bool sly_audio_completed(void *root,void *source);
void sly_audio_release(void *root);
void sly_audio_tick(void);
MS void murray_audio_begin(void *root);
bool sly_audio_bank_read(uint32_t sector,uint64_t offset,void *out,uint64_t bytes,bool *handled);
#endif
