#pragma once
#include "officers.h"
extern H MS bool mv_sly_collision_ready(void *root);
extern H MS void mv_sly_collision_tick(void *root,int source_oid,float source_time);
extern H MS void mv_sly_collision_contact(OBContact *hit);
