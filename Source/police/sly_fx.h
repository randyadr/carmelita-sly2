#ifndef CARMELITA_SLY_FX_H
#define CARMELITA_SLY_FX_H
#include <stdbool.h>
#include <stdint.h>
void sly_fx_bind(void *root,void *source);
void sly_fx_release(void *root);
void sly_fx_update(void);
void sly_fx_hide(void);
void sly_fx_append(void *vector);
bool sly_fx_owns(const void *object);
bool sly_fx_visible(const void *object);
/* Native ASEGA's world-event extension. Unowned events keep the original
 * dispatcher. Owned source OIDs never enter the target world's OID lookup. */
__attribute__((ms_abi)) void sly_fx_event(void *asega,void *event);
#endif
