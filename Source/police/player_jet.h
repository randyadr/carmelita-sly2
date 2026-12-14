#ifndef CARMELITA_PLAYER_JET_1478_H
#define CARMELITA_PLAYER_JET_1478_H
#include "officers.h"
extern H float pj_tune[4];
MS bool pj_can(void *,int);
MS void pj_start(void *);
MS void pj_drain(void *,float);
MS void pj_menu(void *);
void pj_tick(void);
void pj_settings_tick(void);
void pj_render_tick(const void *);
void pj_append(void *);
bool pj_owns(const void *);
bool pj_visible(const void *);
bool pj_model_ready(void);
bool pj_player(void *);
void *pj_actor(void);
void *pj_visible_root(void *);
void pj_model_update(void *,bool);
void pj_model_append(void *);
void pj_model_hide(void);
#endif
