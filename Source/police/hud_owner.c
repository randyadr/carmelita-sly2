/* Presentation only. Leave the native player, moveset, game scripts, intro,
 * SafeHouse guest and title actors alone. */
#include "officers.h"
extern H unsigned char intro_saved_default, hud_automatic, hud_guest, hud_menu_selection;
extern H int mm_outfit;
extern H MS bool hud_health_original(void),hud_cross_original(void),carm_active(void);
extern H MS bool mv_is_carm(const void *player);
extern H MS bool pj_is_class(const void *,int);
extern H void *intro_title_object;

/* UpdatePcChar supports default replacement and an explicit F9 selection.
 * A title or guest puppet can still be bound to Sly while the scene changes.
 * Verify the same visible actor that StepPuppet and the renderer use. */
MS bool binoc_owner(void){
 if(!world_ptr || intro_title_object || in_safehouse || hud_guest)return false;
 if(!intro_saved_default && (!hud_menu_selection || hud_automatic))return false;
 if((unsigned)mm_outfit>2 || I(native_pup,0)!=mm_outfit ||
    !P(native_pup,0x10) ||
    U(native_pup,0x6c)!=U(world_ptr,0))return false;
 void *owner=P(native_pup,0x60);
 return owner && owner==native_player(world_ptr) && pj_is_class(owner,0x35);
}
/* During calls the gameplay model can be culled by FAloDrawn. Binocucom
 * depends on the controlled character, even with the world model hidden.
 * HUD drawing separately requires that model to be visible. */
MS bool hud_owner(void){return binoc_owner() && B(native_pup,0x68);}
extern H MS void original_binoc_scene(void*,const void*,const void*,int);
MS void binoc_scene(void *scene,const void *alos,const void *owners,int target){
 if(binoc_owner())original_binoc_scene(scene,alos,owners,target);
}
MS bool hud_health(void){return hud_owner() && hud_health_original();}
MS bool hud_symbols(void){return hud_owner() && carm_active();}
MS bool hud_ammo(void *p){return hud_owner() && p==P(native_pup,0x60) && mv_is_carm(p);}
MS bool hud_cross(void){return hud_owner() && hud_cross_original();}
