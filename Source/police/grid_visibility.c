#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#define MS __attribute__((ms_abi))
#define H __attribute__((visibility("hidden")))
#define U(p,o) (*(const uint32_t *)((const unsigned char *)(p)+(o)))
#define I(p,o) (*(const int *)((const unsigned char *)(p)+(o)))
#define P(p,o) (*(void *const *)((const unsigned char *)(p)+(o)))
/* The logical menu is process-global. SCREENRT and CScreenPlayer belong to a
 * world and can independently stop or fail synchronous first-use loading.
 * A character match in native SetGadgetMenu is not proof that a menu can draw.
 * These two entry wrappers give one native re-open to an invalid activation.
 * They never use FScreenObjVisible as the test: an intact menu underneath a
 * higher-priority screen must remain untouched.
 */
extern H unsigned char grid_gadget_state[],grid_screen_map[],clock_state[];
extern H void *world_ptr;
extern H bool MS carm_active(void),grid_shown(void);
extern H void MS grid_open_menu_original(void *,void *);
extern H void MS grid_update_menu_original(void *,void *);
extern H void MS grid_set_gadget_menu(int),grid_select_gadget(int);
extern H void MS grid_set_screen_state(void *,int),grid_stop_screen(void *);
extern H void *MS grid_find_object(void *,int);
extern H bool MS grid_class_derived(int,int);
extern H uint32_t MS grid_object_field(const void *,int,unsigned,uint32_t);
extern H void *MS file_open(const char *,const char *);
extern H int MS file_print(void *,const char *,...),file_close(void *);
typedef struct {const void *first,*last,*cap;} GV;
typedef struct GN {const struct GN *next;const void *key;const unsigned char *rt;} GN;
typedef struct {void *buckets;size_t bucket_count;const GN *first;size_t count;} GM;
typedef struct {
 void *lo;unsigned char *so;const unsigned char *rt;
 unsigned serial,elements,groups;int state,part,root,ready,priority;
 bool bound,in_world,occluded;
} Snapshot;
static struct {
 const void *world,*lo,*runtime;unsigned serial,activation;
 unsigned paints,empty_paints,tri,line,quad;
 bool armed,retried;float empty_since;
} visible;
/* Remember only an actually bound Carmelita screen. The pointers are identity
 * tokens, never dereferenced: every use must match a fresh current-world lookup
 * and its still-owned SCREENRT, including the world generation. Keep this after
 * logical close because native screen scripts may restart a root later in the
 * same frame. A stock Sly/Bentley/Murray activation never claims this ownership.
 */
static struct {const void *world,*lo,*runtime;unsigned serial;} owner;
static unsigned visibility_log_count;
enum {GV_OK,GV_NO_OBJECT,GV_WRONG_BINDING,GV_NO_RUNTIME,GV_NO_ASSET,
      GV_NO_PLAYER,GV_STOPPED_ROOT,GV_OUT_OF_WORLD,GV_EMPTY_PAINT,GV_ORPHAN_ROOT};
static size_t count(GV v,size_t stride){
 uintptr_t a=(uintptr_t)v.first,b=(uintptr_t)v.last,c=(uintptr_t)v.cap;
 return a&&b>=a&&c>=b&&stride&&(b-a)%stride==0&&(b-a)/stride<2000000?(b-a)/stride:0;
}
static const unsigned char *runtime(const void *lo,unsigned serial){
 const GM *m=(const GM *)grid_screen_map;
 const GN *n=m->first;
 for(size_t left=m->count;n&&left;--left,n=n->next)
  if(n->key==lo)return n->rt&&U(n->rt,8)==serial?n->rt:0;
 return 0;
}
static Snapshot snapshot(void *world){
 Snapshot s={0};s.state=s.part=s.root=-1;
 if(!world||world!=world_ptr)return s;
 s.serial=U(world,0);s.lo=grid_find_object(world,0x375);
 if(!s.lo)return s;
 const void *cls=P(s.lo,8);
 if(!cls||!grid_class_derived(I(cls,0),0x7e)){s.lo=0;return s;}
 s.so=P(s.lo,0x188);
 if(!s.so||I(s.so,0)!=0x375){s.lo=0;s.so=0;return s;}
 s.bound=P(grid_gadget_state,0)==world&&P(grid_gadget_state,0x10)==s.lo;
 s.in_world=*((const unsigned char *)s.lo+0x92)!=0;
 s.elements=(unsigned)count(*(const GV *)(s.so+0x30),200);
 s.groups=(unsigned)count(*(const GV *)(s.so+0x48),32);
 s.rt=runtime(s.lo,s.serial);
 s.priority=s.rt?I(s.rt,0x80):(int)grid_object_field(s.lo,0,0xa4,0);
 if(s.rt){
  s.ready=s.rt[0x50]!=0;s.state=I(s.rt,0x54);s.part=I(s.rt,0x70);
  const GV *groups=(const GV *)(s.rt+0x20);
  if(count(*groups,80)){
   const GV *entries=(const GV *)groups->first;
   if(count(*entries,40))s.root=I(entries->first,0);
  }
 }
 const GM *m=(const GM *)grid_screen_map;
 const GN *n=m->first;
 for(size_t left=m->count;n&&left;--left,n=n->next)
  if(n->rt&&U(n->rt,8)==s.serial&&n->rt[0x85]&&I(n->rt,0x80)>s.priority){s.occluded=true;break;}
 return s;
}
static unsigned why(const Snapshot *s){
 if(!s->lo)return GV_NO_OBJECT;
 if(!s->bound)return GV_WRONG_BINDING;
 if(!s->rt)return GV_NO_RUNTIME;
 if(!s->elements||!s->groups)return GV_NO_ASSET;
 if(!s->ready)return GV_NO_PLAYER;
 /* StartScreenObjPart intentionally starts a root without changing state.
  * A state1 player can therefore be fully visible and interactive. Native
  * FVisible reads the active part at +0x70; CScreenPlayer::Draw reads root0.
  * Reject stopped output, not the unrelated lifecycle-state enum. */
 if(s->part<0||s->root<0)return GV_STOPPED_ROOT;
 if(!s->in_world)return GV_OUT_OF_WORLD;
 return GV_OK;
}
static void note(const char *event,const Snapshot *s,unsigned reason){
 if(visibility_log_count>=32)return;
 ++visibility_log_count;
 void *f=file_open("Carmelita_Menu_Visibility.log","a");
 if(!f)return;
 file_print(f,"v0.155.5 menu %s activation=%u reason=%u serial=%u bound=%d ready=%d state=%d part=%d root=%d elements=%u groups=%u in_world=%d occluded=%d paints=%u tri=%u line=%u quad=%u retried=%d menu_character=%d carm_menu=%d\n",
  event,visible.activation,reason,s->serial,s->bound,s->ready,s->state,s->part,s->root,s->elements,s->groups,s->in_world,s->occluded,
  visible.paints,visible.tri,visible.line,visible.quad,visible.retried,
  I(grid_gadget_state,0x28),grid_shown());
 file_close(f);
}
static void disarm(void){
 visible.armed=false;visible.world=visible.lo=visible.runtime=0;
 visible.paints=visible.empty_paints=visible.tri=visible.line=visible.quad=0;
 visible.empty_since=-1.f;visible.retried=false;
}
static void arm(void *world,Snapshot s){
 disarm();visible.armed=true;visible.world=world;visible.serial=s.serial;
 visible.lo=s.lo;visible.runtime=s.rt;++visible.activation;
 if(s.bound&&s.lo&&s.rt){owner.world=world;owner.serial=s.serial;owner.lo=s.lo;owner.runtime=s.rt;}
 note("open",&s,why(&s));
}
static bool owned_orphan(void *world,const Snapshot *s){
 return I(grid_gadget_state,0x28)==-1&&world==owner.world&&s->serial==owner.serial
  &&s->lo&&s->lo==owner.lo&&s->rt&&s->rt==owner.runtime
  &&s->ready&&s->part>=0&&s->root>=0;
}
static bool stop_orphan(void *world){
 Snapshot s=snapshot(world);
 if(!owned_orphan(world,&s))return false;
 note("orphan-stop",&s,GV_ORPHAN_ROOT);
 /* Native StopScreenObj uses SetState(1), whose same-state early return does
  * not stop a root started while state is already1. State0 is native's stopped
  * state: enter it, then let the ordinary StopScreenObj settle at1 and clear
  * timers/parts. Both native paths release nested slots and sound ownership;
  * no runtime vector, root field, asset or pause counter is edited here. */
 grid_set_screen_state(s.lo,0);
 grid_stop_screen(s.lo);
 return true;
}
/* A failed first read is deliberately made permanent by native FReady:
 * fExternal becomes0 while the FK remains intact. Only an empty, originally
 * external screen with an intact key is rearmed. Partially parsed data and a
 * live CScreenPlayer are never erased or edited here. Loading stays native.
 */
static bool rearm_external(Snapshot s){
 if(!s.so||s.elements||s.groups||s.ready)return false;
 if(!U(s.so,0x24)||!U(s.so,0x28)||U(s.so,0x28)>256u*1024u*1024u)return false;
 s.so[0x10]=1;return true;
}
static void detach_foreign_menu(void *world){
 int character=I(grid_gadget_state,0x28);
 if((unsigned)character>=3)return;
 const void *old=P(grid_gadget_state,0x10);
 bool live=P(grid_gadget_state,0)==world&&old
  &&grid_find_object(world,0x375+character)==old&&runtime(old,U(world,0));
 if(live)return;
 *(void **)(grid_gadget_state+0x10)=0;
 grid_set_gadget_menu(-1);
}
void MS grid_open_menu(void *world,void *actor){
 disarm();
 bool carm=world&&world==world_ptr&&carm_active();
 if(carm){detach_foreign_menu(world);rearm_external(snapshot(world));}
 grid_open_menu_original(world,actor);
 if(carm&&grid_shown())arm(world,snapshot(world));
}
static void close_invalid(Snapshot s){
 /* Detach a foreign/stale handle before native close can touch its LO. The
  * freshly looked-up current LO and matching runtime remain safe to stop. */
 if(!s.bound||!s.rt)*(void **)(grid_gadget_state+0x10)=0;
 grid_set_gadget_menu(-1);
 if(world_ptr==owner.world)stop_orphan(world_ptr);
}
static bool selection_exists(int key){
 const GV *v=(const GV *)(grid_gadget_state+0x58);
 size_t n=count(*v,32);
 const unsigned char *e=v->first;
 for(size_t j=0;j<n;++j,e+=32)if(I(e,0)==key&&(U(e,28)&4))return true;
 return false;
}
static void recover(void *world,void *actor,Snapshot s,unsigned reason){
 if(visible.retried){
  note("closed-unrenderable",&s,reason);close_invalid(s);disarm();return;
 }
 visible.retried=true;note("retry",&s,reason);
 int selected=I(grid_gadget_state,0x2c);
 close_invalid(s);rearm_external(snapshot(world));
 grid_open_menu_original(world,actor);
 s=snapshot(world);
 if(grid_shown()&&s.bound&&s.rt&&selection_exists(selected))grid_select_gadget(selected);
 visible.lo=s.lo;visible.runtime=s.rt;
 if(s.bound&&s.lo&&s.rt){owner.world=world;owner.serial=s.serial;owner.lo=s.lo;owner.runtime=s.rt;}
 visible.paints=visible.empty_paints=visible.tri=visible.line=visible.quad=0;visible.empty_since=-1.f;
 reason=why(&s);note(reason?"retry-failed":"recovered",&s,reason);
 if(reason){close_invalid(s);disarm();}
}
void MS grid_update_menu(void *world,void *actor){
 /* Native UpdateGadgetMenu overwrites p.psw before consulting p.plo. Rebind a
  * foreign logical handle before that native body can consume menu input and
  * call a screen method on the retired LO. snapshot uses only the fresh world
  * lookup and the still-owned SCREENRT map, never that logical handle. */
 if(world&&world==world_ptr&&grid_shown()&&carm_active()){
  Snapshot pre=snapshot(world);
  if(!pre.lo||!pre.bound){
   if(!visible.armed||visible.world!=world||visible.serial!=pre.serial)arm(world,pre);
   recover(world,actor,pre,why(&pre));
  }
 }
 grid_update_menu_original(world,actor);
 if(!world||world!=world_ptr||!carm_active()){disarm();return;}
 if(!grid_shown()){
  stop_orphan(world);
  disarm();return;
 }
 Snapshot s=snapshot(world);
 if(!visible.armed||visible.world!=world||visible.serial!=s.serial)arm(world,s);
 visible.lo=s.lo;visible.runtime=s.rt;
 if(s.occluded){visible.empty_paints=0;visible.empty_since=-1.f;return;}
 unsigned reason=why(&s);
 float now=*(const float *)(clock_state+0x14);
 /* Native Show/FReady is synchronous, so structural failures above need no
  * speculative delay. A valid timeline gets two real seconds to enter/fade
  * before empty draw output can request the one bounded recovery. */
 if(!reason&&visible.empty_paints>=2&&visible.empty_since>=0.f&&now-visible.empty_since>2.f)reason=GV_EMPTY_PAINT;
 if(!reason)return;
 recover(world,actor,s,reason);
}
/* A script can restart the old root after UpdateGadgetMenu has run. Catch that
 * exact owned, logically closed screen before it draws a stock-Sly flash. The
 * fresh runtime/player identity is checked before native cleanup. Other screen
 * objects, other worlds and all ordinary character menus remain untouched. */
bool grid_visibility_allow_draw(const void *player,const void *world){
 if(!world||world!=world_ptr||world!=owner.world||!owner.runtime
  ||player!=(const unsigned char *)owner.runtime+0x10
  ||I(grid_gadget_state,0x28)!=-1||!carm_active())return true;
 Snapshot s=snapshot((void *)world);
 if(!owned_orphan((void *)world,&s)||player!=s.rt+0x10)return true;
 stop_orphan((void *)world);
 return false;
}
/* Called only after the actual Carmelita CScreenPlayer::Draw has returned,
 * before wide re-layout or the F4 label can add geometry of their own. */
void grid_visibility_paint(const void *player,size_t tri,size_t line,size_t quad){
 if(!visible.armed||!visible.runtime||player!=(const unsigned char *)visible.runtime+0x10)return;
 visible.tri=(unsigned)tri;visible.line=(unsigned)line;visible.quad=(unsigned)quad;
 ++visible.paints;
 if(tri||line||quad){visible.empty_paints=0;visible.empty_since=-1.f;}
 else{
  if(!visible.empty_paints)visible.empty_since=*(const float *)(clock_state+0x14);
  ++visible.empty_paints;
 }
 if(visible.paints==1){Snapshot s=snapshot((void *)visible.world);note("paint",&s,tri||line||quad?GV_OK:GV_EMPTY_PAINT);}
}
