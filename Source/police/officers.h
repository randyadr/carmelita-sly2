#ifndef CARMELITA_INTERPOL_147_H
#define CARMELITA_INTERPOL_147_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#define MS __attribute__((ms_abi))
#define H __attribute__((visibility("hidden")))
#define P(p,o) (*(void**)((unsigned char*)(p)+(o)))
#define I(p,o) (*(int32_t*)((unsigned char*)(p)+(o)))
#define U(p,o) (*(uint32_t*)((unsigned char*)(p)+(o)))
#define B(p,o) (*(uint8_t*)((unsigned char*)(p)+(o)))
#define F(p,o) (*(float*)((unsigned char*)(p)+(o)))
typedef struct {float x,y,z;} OBVec3;
typedef struct {void *begin,*end,*capacity;} OBVector;
typedef struct {void *sender,*other,*receiver;uint32_t filter;int32_t damage; /* native nState: damage is NEGATIVE */OBVec3 position,direction;uint32_t accepted;void *accepted_alo;float time;} OBContact;
_Static_assert(sizeof(OBContact)==80,"native CTMSG size");
_Static_assert(offsetof(OBContact,accepted_alo)==64,"native CTMSG accepted pointer");

extern H unsigned char police[],clock_state[],native_pup[],user_override[];
extern H void *world_ptr;
extern H int native_frame;
extern H unsigned char scene_rebuild,in_safehouse,backup_gang;
extern H MS int game_log(const char*,...);
extern H MS void *native_actor(void*),*native_guard(void*),*native_proxy(void*),*native_player(void*);
extern H MS OBVec3 *native_position(OBVec3*,const void*);
extern H MS bool native_drop(OBVec3*,float,float,bool),native_clear(const OBVec3*,const OBVec3*);
extern H MS bool native_busy(void*),native_ordinary(const void*),native_own_gadgets(const void*),native_replay(void),native_shop(void),native_gadgets(void),native_debug_menu(void);
extern H MS uint64_t native_cutscene(void);
extern H MS int native_power(void*),native_power_cost(int);
extern H MS int *native_hp(void*);
extern H MS void native_spend(void*,int),native_clear_arrest(void*),native_pose_arrest_original(void*,int);
extern H MS OBVector *native_guards(void);
extern H MS void *native_job(void*,int);
extern H MS void *native_contact(OBContact*);
extern H MS bool native_save_settings(void*);
extern H MS void native_status(const void*);
extern H MS unsigned native_module_path(void*,uint16_t*,unsigned),native_file_attributes(const uint16_t*);
extern H MS void *native_wfopen(const uint16_t*,const uint16_t*);
extern H MS size_t native_fread(void*,size_t,size_t,void*),native_fwrite(const void*,size_t,size_t,void*);
extern H MS int native_fclose(void*),native_move_file(const uint16_t*,const uint16_t*,unsigned),native_delete_file(const uint16_t*);
extern H MS float native_sin(float),native_cos(float),native_atan2(float,float);
extern H MS void native_pose_original(void*,float),native_append_original(void*),native_stop_original(void);
extern H MS void native_kept_world(int),native_cancel_radio(void);
extern H MS bool native_use_original(void*,int);
extern H MS int native_draw_original(const void*);
extern H MS bool native_scene_take_original(void);
extern H MS void *native_new(size_t,const void*);
extern H MS void native_delete(void*,size_t),native_emplace(void*,void**);

bool ob_asset_ready(void);
bool ob_render_create(void);
void *ob_officer_root(int);
extern H MS void *native_enemy_target(void*);
extern H MS int native_sight(void*,void*,int);
extern H MS void native_target_timer(void*,int);
MS void *ob_enemy_target(void*);
void ob_render_pose(int index,OBVec3 position,float heading,int clip,float age,float blend,float fade);
void ob_render_append(void *vector);
void ob_render_hide(void);
void ob_render_shot(int index,OBVec3 destination);
bool ob_render_owns(const void*);
bool ob_render_visible(const void*);
float ob_clip_length(int clip);
float ob_walk_speed(void);
float ob_attack_hit_time(void);
float ob_attack_range(void);

MS int ob_mode(void);
MS const char *ob_mode_name(void);
MS void ob_cycle(void *ignored);
MS void ob_adjust(void *ignored,const int *direction);
MS void ob_shop_description(void *out);
MS bool ob_use(void *player,int gadget);
MS void ob_pose(void *root,float dt);
MS void ob_stop(void);
MS void ob_append(void *vector);
MS int ob_draw(const void *object);
/* Unattached render props need scene admission, without changing the native
 * scene_rebuild flag while the current input/animation update is running. */
H void ob_request_scene(void);
MS bool ob_scene_take(void);
MS void ob_arrest_pose(void *arrest,int index);
#endif
