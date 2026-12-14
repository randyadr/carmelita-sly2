#ifndef CARMELITA_SLY3_VOICE_1484_H
#define CARMELITA_SLY3_VOICE_1484_H
#include "officers.h"
typedef struct {void *begin,*end,*capacity;} CVVector;
_Static_assert(sizeof(CVVector)==24,"native decoded sample vector ABI");
MS void cv_decode(const CVVector *data,size_t begin,size_t end,CVVector *pcm,
                  bool *loop,uint32_t *loop_begin,uint32_t *loop_length);
void cv_menu(void *vector);
void cv_animation_menu(void *vector);
void cv_tick(void);
bool cv_bank_read(uint32_t sector,uint64_t offset,void *out,uint64_t bytes,bool *handled);
MS bool cv_file(int action,bool preview,int supplied);
MS bool cv_native(int action,int preview);
#endif
