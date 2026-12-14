/* Controller support for the current player's Carmelita moveset.
 * Use the same on-press toggle semantics as the Sly 3 input routine.
 * No controller state is fabricated. All camera, equipment, gameplay
 * and character-state decisions stay with the game's original routines. */
#include "officers.h"
extern H MS bool tri_aim_input(void *,bool,int),tri_living_aim(void),tri_mission(void);
extern H MS unsigned tri_aim_mask(void *),tri_ability_mask(void *,int);
extern H MS void *tri_player_data(void *);
extern H MS void tri_forget_press(void *,unsigned);
extern H unsigned char tri_pad_enabled,tri_pad[];
extern H int tri_paused;
enum { T_L2=1, T_TRIANGLE=0x10, T_SQUARE=0x80, T_SHOCK=0x2b };
extern H MS void tri_before(void *);

/* Last predicate of CarmShoulderEligible. The native checks for player,
 * camera, equipment and cane actions run before this point. Match the
 * rope-shot kinds only while the link still has a target. */
MS bool perch_shoulder(void *actor) {
    if (!actor) return false;
    if (I(actor,0x1410)!=7) return true;
    return U(actor,0x3d8)-3u<=1u && P(actor,0xc48)!=0;
}

static struct {
    void *player,*world,*root;
    uint32_t serial,frame;
    bool on,down;
} tri;

static bool tri_matches(void *player) {
    return player && player==tri.player && player==P(native_pup,0x60)
        && world_ptr && tri.world==world_ptr && tri.serial==U(world_ptr,0)
        && tri.root && tri.root==P(native_pup,0x10) && tri.serial==U(native_pup,0x6c);
}
static bool tri_live(void *player) {
    return tri.on && tri.frame==(uint32_t)native_frame && tri_matches(player)
        && (tri_pad_enabled&2) && !in_safehouse && !scene_rebuild && !tri_paused;
}
static bool tri_playable(void) {
    return (tri_pad_enabled&2) && !tri_paused && !in_safehouse && !scene_rebuild
        && !native_debug_menu() && !native_gadgets() && !native_shop()
        && !native_cutscene() && !native_replay() && !tri_mission();
}
static bool balance(void *p) {
    if (!p || p!=P(native_pup,0x60)) return false;
    void *a=native_actor(p);
    return a && P(a,8)==p && I(a,0x1410)==7 && perch_shoulder(a);
}
/* In gun-only mode an unconsumed Square can start a second, unaimed
 * action before PcCarmAfterCombatInput. Consume the press timestamp
 * solely during live aim. The held level remains available to fire. */
MS void perch_before(void *p) {
    tri_before(p);
    if (tri_living_aim() && balance(p)) {
        void *d=tri_player_data(p);
        if(d && P(d,0)) tri_forget_press(P(d,0),T_SQUARE);
    }
}
/* Read-only HUD predicate. The original frame stamp must also be live. */
bool ob_triangle_active(void) {
    return tri_live(tri.player) && tri_living_aim() && tri_playable();
}

/* Only the SLY player path passes this call. The original second argument
 * is the Triangle level from PADCTL+0x28. Cancel a stale latch after a
 * discontinuity, world/puppet change, loss of gameplay or rejected aim. */
MS bool ob_triangle_input(void *player,bool down,int state) {
    if (!player || !world_ptr || player!=P(native_pup,0x60) || !P(native_pup,0x10)
        || U(world_ptr,0)!=U(native_pup,0x6c))
        return tri_aim_input(player,down,state);
    uint32_t frame=(uint32_t)native_frame;
    if (!tri_matches(player) || frame-tri.frame>1u) {
        tri.on=false;
        tri.down=false;
        tri.player=player;
        tri.world=world_ptr;
        tri.root=P(native_pup,0x10);
        tri.serial=U(world_ptr,0);
    }
    tri.frame=frame;
    /* A balance interaction can consume the PADCTL edge early. Read
     * the same frame's held level before the cane input pass as well. */
    if (state==7 && (tri_pad_enabled&2) && balance(player))
        down=down || (U(tri_pad,0x90)&T_TRIANGLE);
    bool rising=down && !tri.down;
    tri.down=down;
    bool old=tri.on;
    bool valid=(old || rising) && tri_playable();
    tri.on=valid && (old!=rising);
    bool result=tri_aim_input(player,down,state);
    if (!result) tri.on=false;
    /* Remove the buffered cane press only for a successful toggle. Do not
     * change held buttons, other actions, or the cane when aim is unavailable. */
    if (rising && valid && (old || tri.on)) {
        void *po=tri_player_data(player);
        if (po && P(po,0)) tri_forget_press(P(po,0),T_TRIANGLE);
    }
    return result;
}

/* These three sites previously tested the held buttons against the native
 * mask. The patched TEST checks this result, preserving the original
 * conditional branch and all downstream camera and action checks. */
MS unsigned ob_triangle_button(void *player) {
    unsigned mask=tri_aim_mask(player);
    if (!mask || !(tri_pad_enabled&2)) return 0;
    unsigned held=U(tri_pad,0x90);
    return (held&mask) || tri_live(player)
        || ((held&T_L2) && balance(player) && tri_playable());
}

/* The gadget action path repeats its shoulder check inline after Square.
 * Only at that call, allow the Square bit while toggled. The original
 * binding, live camera, pose, cooldown and inventory checks still apply. */
MS unsigned ob_triangle_action(void *actor,int ability) {
    unsigned mask=tri_ability_mask(actor,ability);
    if (mask && ability==T_SHOCK && actor && tri_matches(tri.player)
        && actor==native_actor(tri.player)) {
        if (tri_live(tri.player)) mask|=T_SQUARE;
        if (balance(tri.player) && tri_playable()) mask|=T_L2;
    }
    return mask;
}

/* Context interactions already ran. Leave both PADCTL held and
 * the native preparation/jump animation callbacks alone. */
extern H MS bool guard_circle(void *);
extern H int mm_outfit;
MS bool carm_no_circle_kick(void *lo){
 if(lo && lo==P(native_pup,0x60) && P(native_pup,0x10) &&
    (unsigned)mm_outfit<=2 && world_ptr && U(native_pup,0x6c)==U(world_ptr,0))return false;
 return guard_circle(lo);
}
#define carm_dress_scene carm_costume_scene
#include "dress.inc"
#undef carm_dress_scene
extern H void shot_scene(void*,void*);
extern H void swing_pose(void*,void*);
extern H void board_pose(void*,void*);
MS void carm_dress_scene(void *root,void *scene){
 carm_costume_scene(root,scene);
 board_pose(root,scene);
 swing_pose(root,scene);
 shot_scene(root,scene);
}

extern H MS bool pj_is_class(const void*,int);
#include "travel.inc"

/* Only the duplicate scene made for a Binocucom render target comes here.
 * The game uses its speaker table even with subtitle display turned off.
 * Native dialogue time drives a bounded, nonuniform jaw cycle. */
extern H MS void native_place(void*,void*);
extern H unsigned int dialog_state[];
extern H MS bool dialog_playing(int);
extern H MS float dialog_elapsed(void),mm_sin(float),mm_cos(float);
MS void talk_place(void *root,void *entry){
 native_place(root,entry);
 if(!root||root!=P(native_pup,0x10)||!entry||dialog_state[1]!=0x7f996633u||
    (int)dialog_state[0]<0||!dialog_playing(dialog_state[0]))return;
 float t=dialog_elapsed();
 if(!(t>0.f&&t<3600.f))return;
 if(dress_size((OBVector*)((char*)root+0x110),8,512)<89)return;
 void **xf=P(root,0x110);
 if(!xf[85]||!xf[88]||I(xf[85],0xe4)!=4293||I(xf[88],0xe4)!=7558)return;
 OBVector *palette=(OBVector*)((char*)entry+0x78), *binds=dress_bindings(root);
 size_t n=dress_size(binds,24,2048);
 if(!n||dress_size(palette,24,2048)<n)return;
 float amount=.41f+.38f*mm_sin(29.f*t+.78f*mm_sin(8.7f*t))+.17f*mm_sin(16.f*t)-.13f*mm_cos(5.5f*t);
 if(!(amount>.035f))return;
 float angle=.365f*(amount>1?1:amount)*(t<.06f?t/.06f:1);
 float c=mm_cos(angle),s=mm_sin(angle);
 for(size_t i=0;i<n;i++){
  OBVector *skin=(OBVector*)palette->begin+i,*b=(OBVector*)binds->begin+i;
  size_t m=dress_size(b,72,256);
  if(!m||m!=dress_size(skin,64,256))continue;
  for(size_t j=0;j<m;j++){
   void *bone=P(b->begin,j*72);
   if(bone!=xf[85]&&bone!=xf[88])continue;
   /* XF85 lower jaw and XF88 inner mouth, hinge in XF2 bind space.
    * Apply the same correction to shaded and outline weights. */
   float *q=(float*)skin->begin+16*j;
   for(int k=0;k<3;k++){
    float a=q[k],z=q[8+k],x=c*a-s*z,h=s*a+c*z;
    q[k]=x;q[8+k]=h;q[12+k]+=13.11f*(a-x)+74.49f*(z-h);
   }
  }
 }
}
