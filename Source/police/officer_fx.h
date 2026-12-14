#ifndef CARMELITA_OFFICER_FX_H
#define CARMELITA_OFFICER_FX_H
#include "officers.h"
bool ob_fx_create(void);
void ob_fx_pose(int index,const float world[16],const float skin[98][16],int clip,float fade);
void ob_fx_hide(void);
void ob_fx_append(void *vector);
bool ob_fx_owns(const void *object);
bool ob_fx_visible(const void *object);
#endif
