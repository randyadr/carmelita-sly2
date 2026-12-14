/* Carmelita1478: two original Sly3 Interpol officers, separate friendly visual
 * actors driven only by this bounded controller. No donor script registration.
 * Native collision, draw, contact, cuff pose and pool cleanup remain the owners
 * of their respective engine operations. All imported addresses are checked
 * against the exact1462 image before packaging.
 */
#include "officers.h"
#include "magnet_runtime.h"
#include "magnet_model.h"
#include "carm_voice.h"
#include "sly_fx.h"
#include "sly_audio.h"
#include "player_jet.h"
#include "officer_audio.h"
extern H int tri_paused;
extern H MS bool ob_sound_paused(int);
extern H unsigned char native_jobmove_vtable[],native_jobstand_vtable[];

enum {OB_IDLE,OB_WALK,OB_ATTACK,OB_RUN,OB_TAKEOFF,OB_FLY,OB_LAND};
typedef struct {
 OBVec3 pos,goal,escort_start;float heading,age,transition,attack_age,blocked,escort_age,guard_walk;
 float cleanup_age,cleanup_at,cleanup_before;
 int clip,old_clip,slot,shots,sequence;void *guard,*guard_alo,*target,*target_alo;bool guard_moving,delivering,cleanup_pending;
} Officer;
static struct {Officer officer[2];uint32_t serial;void *player,*handoff_failed[8];int frame,last_hp;float alert;bool active,pending;} team;
typedef struct {OBVec3 start,hover,land,via[3],anchor;
 float age,probe;int phase;bool landable;
 unsigned corner,count,trial,alternative;} OfficerFlight;
static OfficerFlight flight[2];
static bool air_corridor(OBVec3,OBVec3);
static bool flight_peer_clear(OBVec3,OBVec3,int);
static unsigned char shot_contacts[2][3]; /* rotate native contact identities on successive actions */
static int chosen=-1,setting_status;
static bool settings_readonly;
static uint16_t settings_path[32768],temporary_path[32768],trace_path[32768];
static bool radio_request;
static uint64_t trace_bits;
enum { T_CALL,T_ACCEPTED,T_REJECTED,T_RIG,T_CONTEXT,T_POSE,T_AFTER,T_CLOCK,
       T_VALIDATE,T_LAND,T_CREATE,T_POSE1,T_POSE2,T_SPEND,T_READY,T_APPEND,T_DRAW,
       T_TICK,T_TIMEOUT,T_CANCEL,T_END,T_DEPLOY_FAILED,T_DROPPED,T_SKIP,
       T_THREAT,T_ASSIST,T_ACCEPT_HIT,T_REJECT_HIT,T_HURT,T_KO,T_ALERT,T_CHASE,
       T_SEEN,T_RESPOND,T_PICK,T_FOCUS,T_BACK,T_COVER,T_SPREAD,T_FLY,T_DESCEND,T_TOUCHDOWN };
/* A truncated stdout pipe is common after an access violation. Write each
 * milestone once per call, closing the dedicated file before the next step. */
static void trace(unsigned bit,const char *msg) {
 if(bit>=64 || (trace_bits & (1ull<<bit)))return;
 trace_bits|=1ull<<bit;
 game_log("Interpol 1478 | %s\n",msg);
 if(!trace_path[0])return;
 const uint16_t mode[]={bit==T_CALL?'w':'a','b',0};
 void *file=native_wfopen(trace_path,mode);
 if(!file)return;
 size_t n=0;while(msg[n])n++;
 native_fwrite(msg,1,n,file);native_fwrite("\r\n",1,2,file);native_fclose(file);
}

static void zero(void*p,size_t n){unsigned char*d=p;for(size_t i=0;i<n;i++)d[i]=0;}
static void copy(void*d,const void*s,size_t n){unsigned char*a=d;const unsigned char*b=s;for(size_t i=0;i<n;i++)a[i]=b[i];}
static float ab(float x){return x<0?-x:x;}
static float min(float a,float b){return a<b?a:b;}
static float max(float a,float b){return a>b?a:b;}
static float root(float x){float v;__asm__("sqrtss %1,%0":"=x"(v):"x"(x));return v;}
static bool ob_finite(float x){union {float f;uint32_t i;}q={x};return (q.i&0x7f800000u)!=0x7f800000u;}
static bool finite3(OBVec3 p){return ob_finite(p.x)&&ob_finite(p.y)&&ob_finite(p.z);}
static OBVec3 add(OBVec3 a,OBVec3 b){return (OBVec3){a.x+b.x,a.y+b.y,a.z+b.z};}
static OBVec3 sub(OBVec3 a,OBVec3 b){return (OBVec3){a.x-b.x,a.y-b.y,a.z-b.z};}
static OBVec3 scale(OBVec3 a,float s){return (OBVec3){a.x*s,a.y*s,a.z*s};}
static float distance(OBVec3 a,OBVec3 b){float x=a.x-b.x,y=a.y-b.y;return root(x*x+y*y);}
static OBVec3 pos(const void*p){OBVec3 q={0};if(p)native_position(&q,p);return q;}
static float heading(OBVec3 d){return native_atan2(d.y,d.x);}
static OBVec3 direction(float h){return (OBVec3){native_cos(h),native_sin(h),0};}
static float dt_safe(float dt){return ob_finite(dt)&&dt>0?min(dt,.1f):0;}
static bool same_world(void){return world_ptr&&team.serial==U(world_ptr,0)&&team.serial==U(police,0);}
static void *arrest(int i){return (unsigned)i<8?police+0x378+(size_t)i*0xf0:0;}

/* New selector file uses the same resolved user directory as Carmelita_Mod.ini.
 * Keep the existing boolean for legacy Sly/gang readers and save a separate
 * versioned mode. Unknown/unreadable files are retained; atomic replacement
 * avoids truncating a previous setting on failed writes.
 */
static bool make_path(void){
 const uint16_t *p=P(user_override,0);size_t n=*(size_t*)(user_override+8);
 if(n){if(!p||n>32690)return false;copy(settings_path,p,n*2);}
 else {n=native_module_path(0,settings_path,32768);if(!n||n>=32768)return false;while(n&&settings_path[n-1]!='\\'&&settings_path[n-1]!='/')n--;if(!n)return false;}
 if(n&&settings_path[n-1]!='\\'&&settings_path[n-1]!='/')settings_path[n++]='\\';
 const char log_name[]="Carmelita_Interpol_LastCall.log";
 copy(trace_path,settings_path,2*n);
 for(size_t i=0;i<sizeof(log_name);i++)trace_path[n+i]=(uint8_t)log_name[i];
 const char name[]="Carmelita_Backup.ini";for(size_t i=0;i<sizeof(name);i++)settings_path[n+i]=(uint8_t)name[i];
 n+=sizeof(name)-1;copy(temporary_path,settings_path,(n+1)*2);
 const char suffix[]=".tmp";for(size_t i=0;i<sizeof(suffix);i++)temporary_path[n+i]=(uint8_t)suffix[i];return true;
}
static int parse_mode(const char*b,size_t n){
 const char prefix[]="version=1\nbackup_mode=";size_t j=0;
 for(size_t i=0;i<n;i++){if(b[i]=='\r')continue;if(j<sizeof(prefix)-1){if(b[i]!=prefix[j++])return -1;}else{int mode=b[i]-'0';if(mode<0||mode>2)return -1;for(size_t k=i+1;k<n;k++)if(b[k]!='\r'&&b[k]!='\n'&&b[k]!=' '&&b[k]!='\t')return -1;return mode;}}
 return -1;
}
static void load_mode(void){
 if(chosen>=0)return;chosen=backup_gang?1:2;if(!make_path()){settings_readonly=true;return;}
 const uint16_t rb[]={'r','b',0};void*f=native_wfopen(settings_path,rb);
 if(!f){if(native_file_attributes(settings_path)!=0xffffffffu)settings_readonly=true;return;}
 char text[128];size_t n=native_fread(text,1,sizeof(text),f);int close=native_fclose(f);
 int m=n<sizeof(text)&&!close?parse_mode(text,n):-1;
 if(m<0){settings_readonly=true;game_log("Carmelita backup: existing settings retained unreadable/unknown.\n");return;}chosen=m;backup_gang=(m==1);
}
static bool save_mode(void){
 if(settings_readonly||!settings_path[0])return false;
 char text[]="version=1\nbackup_mode=0\n";text[sizeof(text)-3]=(char)('0'+chosen);
 const uint16_t wb[]={'w','b',0};void*f=native_wfopen(temporary_path,wb);if(!f)return false;
 bool ok=native_fwrite(text,1,sizeof(text)-1,f)==sizeof(text)-1;int c=native_fclose(f);ok=ok&&!c;
 if(ok)ok=native_move_file(temporary_path,settings_path,9)!=0; /* replace+write through */
 if(!ok)native_delete_file(temporary_path);return ok;
}
static void status(const char*text){struct {const char*p;size_t n;char space[16];} s={text,0,{0}};while(text[s.n])s.n++;native_status(&s);}
MS int ob_mode(void){load_mode();return chosen;}
MS const char *ob_mode_name(void){int m=ob_mode();return m==2?"Interpol Officers":m==1?"Whole gang":"Sly only";}
static void choose(int delta){
 int m=ob_mode();if(!delta)return;chosen=(m+(delta>0?1:2))%3;backup_gang=chosen==1;
 setting_status=save_mode()?1:-1;native_save_settings(0);
 if(setting_status<0)status("Backup choice active this session; its settings file could not be saved.");
 else if(chosen==2)status("Interpol Officers selected. Use the walkie-talkie to call two officers; use it again to dismiss. Guards can spot and attack the officers. They defend the team and escort cuffed guards.");
 else status("Backup choice saved. Use the radio to call or dismiss; R1 + D-pad Right cycles your Cooper Gang companions.");
}
MS void ob_cycle(void *ignored){(void)ignored;choose(1);}
MS void ob_adjust(void *ignored,const int*direction){(void)ignored;if(direction)choose(*direction);}
MS void ob_shop_description(void*out){
 const char*t=ob_mode()==2?"Call two Interpol officers to defend you, draw enemy attention and escort cuffed guards. Use the radio again to dismiss. Uses gadget power.":ob_mode()==1?"Call the gang to follow and fight with you. R1 + D-pad Right switches characters. Use again as Carmelita to dismiss. Uses gadget power.":"Call Sly to follow and fight with you. R1 + D-pad Right switches characters. Use again as Carmelita to dismiss. Uses gadget power.";
 size_t n=0;while(t[n])n++;static const unsigned char tag=0;char*b=native_new(n+1,&tag);
 if(b){copy(b,t,n+1);P(out,0)=b;*(size_t*)((char*)out+8)=n;*(size_t*)((char*)out+16)=n;}
 else {P(out,0)=(char*)out+16;*(size_t*)((char*)out+8)=0;B(out,16)=0;}
}

static bool line(OBVec3 a,OBVec3 b,float height){a.z+=height;b.z+=height;return native_clear(&a,&b);}
static bool on_floor(OBVec3 *q,float up,float down){return native_drop(q,up,down,false)&&finite3(*q);}
static bool footprint(OBVec3 p,float radius){
 const OBVec3 sides[4]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0}};
 for(int i=0;i<4;i++){OBVec3 edge=add(p,scale(sides[i],radius));if(!on_floor(&edge,45,-65)||ab(edge.z-p.z)>40||!line(p,edge,90))return false;}
 OBVec3 low=add(p,(OBVec3){0,0,20}),high=add(p,(OBVec3){0,0,310});return native_clear(&low,&high);
}
static bool landing(OBVec3 center,int slot,OBVec3 other,bool has_other,OBVec3*out){
 for(int n=0;n<32;n++){float a=3.14159265f+slot*2.5f+(n/2)*.27f*(n%2?-1:1);OBVec3 q=add(center,scale(direction(a),330.f+12*n));
  if(!on_floor(&q,160,-300)||ab(q.z-center.z)>220||!line(center,q,100)||!footprint(q,70)|| (has_other&&distance(q,other)<(n<20?390:230)))continue;*out=q;return true;
 }return false;
}
static bool move(OBVec3 from,OBVec3 goal,float step,OBVec3*out){
 float d=distance(from,goal);*out=from;if(d<.5f)return true;float a=heading(sub(goal,from));step=min(step,d);
 const float turns[7]={0,.45f,-.45f,.8f,-.8f,1.15f,-1.15f};
 for(int i=0;i<7;i++){OBVec3 dir=direction(a+turns[i]),q=add(from,scale(dir,step));if(!on_floor(&q,65,-90)||ab(q.z-from.z)>55)continue;
  bool clear=true;for(int j=-1;j<=1;j++){OBVec3 side={-dir.y*40*j,dir.x*40*j,0};OBVec3 start=add(from,side),end=add(add(q,side),scale(dir,30));if(!line(start,end,90)||!line(start,end,220))clear=false;}
  if(clear){*out=q;return true;}
 }return false;
}
static bool is_active_guard(void*g){OBVector*v=native_guards();if(!v||!v->begin)return false;size_t n=((uintptr_t)v->end-(uintptr_t)v->begin)/8;if(n>4096)return false;for(size_t i=0;i<n;i++)if(((void**)v->begin)[i]==g)return true;return false;}
static bool guard_ok(void*g){
 if(!g||!is_active_guard(g))return false;void*p=P(g,0);if(!p||!B(p,0x92)||B(p,0x91)||B(p,0xb8)||I(g,0x204)<=0||(U(g,0x150)&0x80)||native_guard(p)!=g||native_busy(g)||!native_ordinary(p))return false;return true;
}
/* A frozen patrol keeps its move job because the native arrested-guard update
 * returns before UpdateJobs. Recognize only an intact ordinary walk/stand stack.
 * Use native symbol addresses (vtable + two Itanium header words), never call a
 * guessed virtual slot or clear jobs here: the pool manager owns their teardown. */
static bool ordinary_move(void*g){
 void*j=P(g,0x1c70);if(!j)return true;
 uintptr_t b=(uintptr_t)P(g,0x28),e=(uintptr_t)P(g,0x30),c=(uintptr_t)P(g,0x38);
 if(!b||e<=b||c<e||(b%sizeof(void*))||(e-b)%sizeof(void*)||(c-b)%sizeof(void*)||(e-b)/sizeof(void*)>64||P(g,0x20)!=g)return false;
 size_t n=(e-b)/sizeof(void*);void**jobs=(void**)b;if(jobs[n-1]!=j)return false;
 for(size_t i=0;i<n;i++){void*q=jobs[i];if(!q||P(q,0x30)!=g||P(q,0x38)||P(q,0x40)!=(i?jobs[i-1]:0)||P(q,0x48)!=(i+1<n?jobs[i+1]:0)||I(q,0x50)||I(q,0x54))return false;}
 bool walk=P(j,0)==native_jobmove_vtable+16&&I(j,0x28)==0x9d&&I(j,0x68)==9;
 bool stand=P(j,0)==native_jobstand_vtable+16&&I(j,0x28)==0x9e&&I(j,0x68)==2;
 return (walk||stand)&&I(j,0x58)==0&&P(j,0x70);
}
static bool cuffed(void*g){for(int i=0;i<8;i++)if(P(arrest(i),0)==g)return true;return false;}
static bool escortable(int slot){void*a=arrest(slot),*g=a?P(a,0):0;
 return g&&team.handoff_failed[slot]!=g&&B(a,0xa8)&&F(a,0x2c)>3.6f&&F(a,0x30)<0&&!(I(police,0x18)==46&&I(police,0x20)==slot)&&guard_ok(g)&&I(g,0x2e8)==1&&I(g,0x1ca4)==0&&ordinary_move(g)&&native_proxy(P(g,0));
}
static bool owns_guard(const Officer*o){return same_world()&&o->guard&&o->guard_alo&&native_guard(o->guard_alo)==o->guard&&P(o->guard,0)==o->guard_alo;}
static void clear_assignment(Officer*o){
 /* On cancellation restore only the timer value this attempt installed. A new
  * world or a changed native owner/timer must never be touched. */
 if(o->cleanup_pending&&owns_guard(o)&&B(o->guard_alo,0x92)&&!B(o->guard_alo,0x91)&&F(o->guard,0x1ca0)==o->cleanup_at)F(o->guard,0x1ca0)=o->cleanup_before;
 o->slot=-1;o->guard=o->guard_alo=0;o->delivering=false;o->guard_moving=false;o->escort_age=o->guard_walk=0;o->cleanup_pending=false;o->cleanup_age=0;
}
static void set_clip(Officer*o,int clip){if(o->clip!=clip){o->old_clip=o->clip;o->clip=clip;o->transition=0;o->age=0;}}
static void stop_team(void){bool was=team.active||team.pending;if(was&&same_world()){F(police,0x34)=-1;F(police,0x30)=-1;I(police,0x24)=0;}team.active=team.pending=false;team.player=0;team.frame=-1;for(int i=0;i<2;i++){clear_assignment(&team.officer[i]);team.officer[i].target=0;}zero(flight,sizeof(flight));zero(team.handoff_failed,sizeof(team.handoff_failed));ob_render_hide();if(was)scene_rebuild=1;}
/* Rendering can continue while a menu freezes only the game clock.
 * These states are independent of g_gamepause and the effects-group mask. */
static bool audio_suspended(void){
 return !team.active||!same_world()||in_safehouse||tri_paused||
        (ob_finite(F(clock_state,4))&&F(clock_state,4)==0.f)||
        native_shop()||native_gadgets()||native_debug_menu()||
        native_cutscene()||native_replay()||ob_sound_paused(3);
}
static bool player_context(void){
 if(!same_world()||!team.player||P(police,8)!=team.player||!P(police,0x10)||P(native_pup,0x60)!=team.player||!native_own_gadgets(team.player)||in_safehouse||native_player(world_ptr)!=team.player)return false;
 if(!B(team.player,0x92)||B(team.player,0x91))return false;
 void*a=native_actor(team.player);int*h=a?native_hp(a):0;return h&&*h>0&&!native_cutscene()&&!native_replay();
}
static bool spawn(void){
 if(!player_context()||P(world_ptr,0x1350))return false;
 trace(T_VALIDATE,"Checking embedded officer model");
 if(!ob_asset_ready())return false;
 trace(T_LAND,"Model verified. Looking for two clear landing spots");
 void*a=native_actor(team.player);if(!a||native_power(a)<native_power_cost(45))return false;
 OBVec3 center=pos(team.player),places[2];if(!finite3(center)||!landing(center,0,center,false,&places[0])||!landing(center,1,places[0],true,&places[1]))return false;
 trace(T_CREATE,"Building officer models and binding skeletons");
 if(!ob_render_create()){trace(T_DEPLOY_FAILED,"Model creation failed");return false;}
 zero(team.handoff_failed,sizeof(team.handoff_failed));zero(flight,sizeof(flight));
 for(int i=0;i<2;i++){Officer*o=&team.officer[i];zero(o,sizeof(*o));o->slot=-1;o->pos=places[i];o->heading=heading(sub(center,o->pos));o->attack_age=-1;o->transition=1;o->goal=o->pos;trace(i?T_POSE2:T_POSE1,i?"Posing second officer":"Posing first officer");ob_render_pose(i,o->pos,o->heading,OB_IDLE,0,1,0);}
 trace(T_SPEND,"Both officers posed. Applying radio cost");team.pending=false;team.active=true;team.frame=-1;I(police,0x24)=2;F(police,0x34)=0;F(police,0x30)=-1;F(police,0x38)=0;native_spend(a,45);scene_rebuild=1;
 team.alert=0;int*health=native_hp(a);team.last_hp=health?*health:0;
 trace(T_READY,"Both officers deployed");return true;
}
static bool exit_goal(Officer*o,OBVec3 player){
 float base=heading(sub(o->pos,player));for(int n=0;n<24;n++){float a=base+(n/2)*.23f*(n%2?-1:1);OBVec3 q=add(o->pos,scale(direction(a),850.f+20*n));
  if(on_floor(&q,150,-300)&&ab(q.z-o->pos.z)<180&&distance(q,player)>1000&&line(o->pos,q,100)&&footprint(q,70)){o->goal=q;return true;}}
 return false;
}
static bool handoff(Officer*o,OBVec3 player){
 if(o->cleanup_pending||!same_world()||!owns_guard(o)||!escortable(o->slot)||P(arrest(o->slot),0)!=o->guard||P(world_ptr,0x1350)||distance(o->pos,player)<850)return false;
 void*a=arrest(o->slot),*g=o->guard;float now=F(clock_state,0),before=F(g,0x1ca0);
 if(!ob_finite(now)||now<0||now>=1e8f||!ob_finite(before)||before<now)return false;
 o->cleanup_pending=true;o->cleanup_age=0;o->cleanup_at=now;o->cleanup_before=before;o->guard_moving=false;
 F(g,0x1ca0)=now;F(a,0x34)=0;
 game_log("Carmelita Interpol: guard %d escorted; waiting for native pool cleanup with cuffs retained.\n",I(o->guard_alo,0x40));return true;
}
static void pending_cleanup(Officer*o,float dt){
 if(!o->cleanup_pending)return;
 if(!owns_guard(o)){clear_assignment(o);return;}
 void*a=arrest(o->slot);bool ours=a&&P(a,0)==o->guard;
 if(!B(o->guard_alo,0x92)||B(o->guard_alo,0x91)){
  int oid=I(o->guard_alo,0x40),slot=o->slot;o->cleanup_pending=false;
  if(ours){native_clear_arrest(a);void*c=P(police,0x40+(slot+2)*8);if(c)F(c,0x224)=0;}
  clear_assignment(o);game_log("Carmelita Interpol: native pool cleanup confirmed for guard %d; custody complete.\n",oid);return;
 }
 float now=F(clock_state,0);o->cleanup_age+=dt;
 bool eligible=ours&&escortable(o->slot)&&!P(world_ptr,0x1350);
 if(!eligible||!ob_finite(now)||now<o->cleanup_at||o->cleanup_age>2.f||now-o->cleanup_at>2.f||F(o->guard,0x1ca0)!=o->cleanup_at){
  if(ours)team.handoff_failed[o->slot]=o->guard;
  clear_assignment(o);game_log("Carmelita Interpol: native cleanup did not complete; cuffs retained and owned timer restored.\n");return;
 }
 F(a,0x34)=0; /* prevent native departure while the pool manager still owns removal */
}
static bool assign(Officer*o,int which){
 float best=900;int choice=-1;
 for(int i=0;i<8;i++){if(team.handoff_failed[i]!=P(arrest(i),0))team.handoff_failed[i]=0;if(team.officer[1-which].slot==i||!escortable(i))continue;void*a=arrest(i);OBVec3 q;copy(&q,(char*)a+0x10,sizeof(q));float d=distance(o->pos,q);if(d<best&&ab(o->pos.z-q.z)<150&&line(o->pos,q,95)){choice=i;best=d;}}
 if(choice<0)return false;o->slot=choice;o->guard=P(arrest(choice),0);o->guard_alo=P(o->guard,0);o->target=o->target_alo=0;o->attack_age=-1;o->escort_age=0;o->delivering=false;o->blocked=0;return true;
}
static bool escort(Officer*o,float dt,OBVec3 player){
 o->guard_moving=false;if(o->slot<0)return false;if((unsigned)o->slot>=8){clear_assignment(o);return false;}if(!escortable(o->slot)||P(arrest(o->slot),0)!=o->guard){clear_assignment(o);return false;}
 void*a=arrest(o->slot);OBVec3 gpos;copy(&gpos,(char*)a+0x10,sizeof(gpos));
 if((o->escort_age+=dt)>25){clear_assignment(o);return false;}
 if(!o->delivering){o->goal=gpos;if(distance(o->pos,gpos)<150){o->escort_start=o->pos;if(!exit_goal(o,player)){clear_assignment(o);return false;}o->delivering=true;o->blocked=0;}}
 OBVec3 next;float speed=min(ob_walk_speed(),220.f);bool moved=move(o->pos,o->goal,dt*speed,&next)&&distance(next,o->pos)>.05f;
 int index=(int)(o-team.officer);
 if(moved&&(flight[index].phase||flight[1-index].phase))moved=flight_peer_clear(o->pos,next,index);
 if(moved){o->heading=heading(sub(next,o->pos));o->pos=next;o->blocked=0;}else o->blocked+=dt;
 set_clip(o,moved?OB_WALK:OB_IDLE);
 if(o->delivering){
  OBVec3 desired=sub(o->pos,scale(direction(o->heading),100)),gfloor=gpos;float origz=gfloor.z;
  if(on_floor(&gfloor,100,-200)){OBVec3 gn;if(distance(gfloor,desired)>20&&move(gfloor,desired,dt*speed,&gn)&&distance(gn,gfloor)>.05f){OBVec3 gd=sub(gn,gfloor);gpos.x+=gd.x;gpos.y+=gd.y;gpos.z=gn.z+(origz-gfloor.z);copy((char*)a+0x10,&gpos,sizeof(gpos));F(a,0x28)=heading(gd);o->guard_walk+=dt*.72f;o->guard_moving=true;}}
  F(a,0x34)=0; /* transport is still an active custody, not player departure */
  if(distance(o->pos,o->goal)<90&&distance(gpos,o->pos)<180){if(handoff(o,player))set_clip(o,OB_IDLE);}
 }
 if(o->blocked>4){clear_assignment(o);set_clip(o,OB_IDLE);}return true;
}
/* SetGuardPursued updates g+230 and the native companion's target record in
 * one operation. Use this relationship, not the arrest job's spawn table.
 * A brief close-range fallback covers the frames after the player takes
 * damage when the guard has already left the chase job. */
static bool knocked_out(void*g){
 void*j=native_job(g,0x9c);
 return j&&I(j,0x58)==11;
}
/* Interpol actors are persistent class-0x30 objects owned by the renderer.
 * Restrict all targeting to the two model roots in this deployment. No
 * detector-list ownership, raw pursuit writes or persistent guard pointers. */
static bool officer_lo(void*lo){
 return lo&&team.active&&(lo==ob_officer_root(0)||lo==ob_officer_root(1));
}
static bool on_player(void*lo){
 return lo&&(lo==team.player||lo==P(police,0x10));
}
static bool pursuing(void*g){
 void*lo=P(g,0x230);
 return on_player(lo)||officer_lo(lo)||on_player(P(g,0x238));
}
/* Count teammates already under pursuit, excluding this guard. Group
 * scoring is optional. Skip malformed or oversized lists, and cap the
 * number of peers requiring native actor and job checks per close choice.
 * Nothing from the borrowed list survives this call. */
static void other_pursuits(void*self,OBVec3 from,void*roots[2],unsigned pressure[3]){
 const OBVector*v=native_guards();
 if(!v)return;
 uintptr_t start=(uintptr_t)v->begin,end=(uintptr_t)v->end,cap=(uintptr_t)v->capacity;
 if(!start||end<=start||cap<end||((start|end|cap)%sizeof(void*))||
    end-start>128*sizeof(void*)||end-start<=sizeof(void*))return;
 void*const*active=v->begin;
 unsigned checked=0;
 for(size_t i=0;i<(end-start)/sizeof(void*);i++){
  void*peer=active[i];
  if(!peer||peer==self)continue;
  void*focus=P(peer,0x230);
  if(!focus)continue;
  int k=on_player(focus)?2:focus==roots[0]?0:focus==roots[1]?1:-1;
  if(k<0||pressure[k]>=2||P(peer,0x238)||P(peer,0x1c08)||I(peer,0x204)<=0||
     I(peer,0x1c50)==14||(U(peer,0x150)&0xc10080u)||(U(peer,0x154)&0xc00u))continue;
  void*p=P(peer,0);
  if(!p||!B(p,0x92)||B(p,0x91)||B(p,0xb8)||!P(p,8)||U(P(p,8),0)-0x38u>2u||cuffed(peer))continue;
  if(++checked>8)break;
  if(native_guard(p)!=peer)continue;
  OBVec3 q=pos(p);
  if(!finite3(q)||ab(q.z-from.z)>345||distance(q,from)>1300)continue;
  if(native_busy(peer)||native_job(peer,0xa9)||knocked_out(peer))continue;
  pressure[k]++;
 }
}
/* Only the four ordinary JOBREACT target choices call this adapter. The
 * original result remains authoritative for scripted and unrelated targets.
 * The reaction job handles changing its child job, path and target record. */
MS void* ob_enemy_target(void*g){
 void*stock=native_enemy_target(g);
 if(!team.active||!same_world()||!g||in_safehouse||!team.player||
    P(police,8)!=team.player||P(native_pup,0x60)!=team.player||
    F(police,0x34)<0||P(world_ptr,0x1350)||P(g,0x238)||P(g,0x1c08)||
    (stock&&!on_player(stock)))return stock;
 void*current=P(g,0x230);
 if(current&&!on_player(current)&&!officer_lo(current))return stock;
 void*p=P(g,0),*det=P(g,0x1bc8);
 if(!p||!det||!P(det,8)||I(det,0x2c)||!B(p,0x92)||B(p,0x91)||B(p,0xb8))return stock;
 void*cl=P(p,8);
 if(!cl||U(cl,0)-0x38u>2u||I(g,0x204)<=0||I(g,0x1c50)==14||
    (U(g,0x150)&0x80u)||cuffed(g)||native_guard(p)!=g||
    native_job(g,0xa9)||knocked_out(g))return stock;
 OBVec3 from=pos(p),hero=pos(team.player);
 if(!finite3(from)||!finite3(hero)||distance(from,hero)>2450||
    native_cutscene()||native_replay())return stock;
 float hero_score=stock?distance(from,hero):1e8f;
 void*roots[2]={ob_officer_root(0),ob_officer_root(1)};
 float base[2]={1e8f,1e8f},cover[2]={0,0};
 bool close=false;
 void*pick=stock;
 for(int i=0;i<2;i++){
  Officer*o=team.officer+i;
  void*lo=roots[i];
  if(!lo||o->cleanup_pending||!B(lo,0x92)||B(lo,0x91)||!P(lo,0x138)||
     !P(lo,8)||U(P(lo,8),0)!=0x30||!finite3(o->pos))continue;
  float dist=distance(from,o->pos);
  if(dist>1650||ab(from.z-o->pos.z)>345)continue;
  bool engaged=o->target==g&&o->target_alo==p&&o->attack_age>=0;
  /* Keep an existing target in a close contest. A nearby officer fighting
   * this guard can pull attention from the player. Neither ally has an
   * unconditional priority, and the next choice can be Carmelita again. */
  float score=dist-(current==lo?180.f:0.f)-(engaged?385.f:0.f);
  /* Extra attention fades out between 800 and 1100 units. Avoid even
   * testing sight when no possible group bonus could change the result. */
  float bonus=stock&&hero_score>=160.f?min(100.f,max(0.f,(1100.f-dist)/3.f)):0.f;
  if(score>=hero_score+bonus||(i&&score>=base[0]+120.f+bonus)||!line(from,o->pos,110))continue;
  int state=native_sight(det,lo,0);
  bool fired=engaged&&o->shots&&dist<=1000;
  if(state!=1&&!fired)continue;
  if(state==1)trace(T_SEEN,"Guard saw an Interpol officer");
  else trace(T_RESPOND,"Guard reacted to a nearby officer attack");
  base[i]=score;cover[i]=bonus;
  if(score>=hero_score)close=true;
 }
 unsigned pressure[3]={0,0,0};
 if(close||(base[0]<1e8f&&base[1]<1e8f&&ab(base[0]-base[1])<220.f))
  other_pursuits(g,from,roots,pressure);
 /* Existing focus retains 180 units of preference. An extra pursuer
  * costs 60, capped at 120. Apply crowding between visible officers
  * only, so another guard cannot make the sole visible ally disappear. */
 float best=1e8f;
 int selected=-1;
 for(int i=0;i<2;i++){
  float score=base[i]-(pressure[2]?cover[i]:0.f);
  if(score>=hero_score)continue;
  float rank=score+60.f*pressure[i];
  if(rank>=best)continue;
  pick=roots[i];best=rank;selected=i;
 }
 if(pick&&pick!=stock){
  if(selected>=0&&base[selected]>=hero_score)trace(T_COVER,"Another guard was chasing Carmelita, so this guard chose nearby backup");
  if(selected>=0&&pressure[selected]<pressure[1-selected]&&base[selected]>=base[1-selected])
   trace(T_SPREAD,"Guard chose the less crowded visible officer");
  trace(T_PICK,"Guard selected an Interpol officer");
  if(pick==current){
   void*rec=P(g,0x290);
   if(rec&&P(rec,0x10)==pick)native_target_timer(rec,1);
   trace(T_FOCUS,"Guard pursuing an Interpol officer");
  }
 }else if(officer_lo(current)&&on_player(pick))trace(T_BACK,"Guard switched back to Carmelita");
 return pick;
}
/* Only call on entries from ApguardActive. Never dereference cached pointers
 * until they are found again in the current world's live list. */
static bool threat(void*g,OBVec3 player,OBVec3*q){
 if(!g||(!pursuing(g)&&(team.alert<=0||P(g,0x230))))return false;
 void*p=P(g,0);
 if(!p||p==team.player||p==P(police,0x10)||!B(p,0x92)||B(p,0x91)||B(p,0xb8))return false;
 void*cl=P(p,8);
 if(!cl||U(cl,0)-0x38u>2u)return false;
 if(I(g,0x204)<=0||I(g,0x1c50)==14||(U(g,0x150)&0xc10080u)||(U(g,0x154)&0xc00u)||cuffed(g))return false;
 if(native_guard(p)!=g||native_busy(g)||native_job(g,0xa9)||knocked_out(g))return false;
 *q=pos(p);
 return finite3(*q)&&ab(q->z-player.z)<370&&distance(*q,player)<(pursuing(g)?2050.f:480.f);
}
static bool clear_to(Officer*o,OBVec3 q){
 return ab(q.z-o->pos.z)<330&&line(o->pos,q,100);
}
static void *target(Officer*o,OBVec3 player,OBVec3*where){
 OBVector*v=native_guards();if(!v||!v->begin)return 0;
 uintptr_t bytes=(uintptr_t)v->end-(uintptr_t)v->begin;
 if((bytes%sizeof(void*))||bytes>4096*sizeof(void*))return 0;
 const Officer*peer=&team.officer[1-(o-team.officer)];
 void*self=ob_officer_root((int)(o-team.officer));
 float best=1e8f;void*result=0;
 for(size_t i=0;i<bytes/sizeof(void*);i++){
  void*g=((void**)v->begin)[i];OBVec3 q;
  if(g&&on_player(P(g,0x230)))trace(T_CHASE,"An active guard is pursuing Carmelita");
  if(g&&officer_lo(P(g,0x230)))trace(T_FOCUS,"Guard pursuing an Interpol officer");
  if(!threat(g,player,&q))continue;
  float d=distance(o->pos,q),nearby=distance(q,player);
  float score=nearby+d*.24f+(pursuing(g)?0.f:4000.f);
  if(U(g,0x150)&8)score-=300;
  if(d>ob_attack_range())score+=450;
  /* Split nearby threats when one is a few steps beyond immediate
   * reach. A reused guard address must match the peer's actor too. */
  if(g==peer->target&&P(g,0)==peer->target_alo)score+=800;
  if(self&&P(g,0x230)==self&&d<=ob_attack_range()+160.f)score-=110;
  if(g==o->target&&P(g,0)==o->target_alo)score-=135;
  if(score>=best||!clear_to(o,q))continue;
  best=score;result=g;*where=q;
 }
 return result;
}
static void strike(Officer*o){
 void*g=o->target;OBVec3 q;
 if(!same_world()||!team.active||!g||!is_active_guard(g)||P(g,0)!=o->target_alo)return;
 if(!threat(g,pos(team.player),&q)||distance(o->pos,q)>ob_attack_range()+35||!clear_to(o,q))return;
 void*p=P(g,0);int before=I(g,0x204);
 o->heading=heading(sub(q,o->pos));
 OBContact hit;zero(&hit,sizeof(hit));
 hit.sender=team.player;hit.other=&shot_contacts[o-team.officer][o->sequence];hit.receiver=p;
 /* Same native physical damage as the mod's verified patrol contact. The
  * engine handles resistance, reaction, HP and knockout, including rejection. */
 hit.filter=2;hit.damage=-10;
 hit.position=add(q,(OBVec3){0,0,70});hit.direction=scale(direction(o->heading),220);
 ob_render_shot((int)(o-team.officer),hit.position);
 trace(T_ASSIST,"Officer sent a native guard contact");
 o->sequence=(o->sequence+1)%3;
 void*accepted=native_contact(&hit);
 if(accepted==p)trace(T_ACCEPT_HIT,"Guard contact accepted");
 else trace(T_REJECT_HIT,"Guard contact declined or redirected");
 if(!team.active||!same_world()||!is_active_guard(g)||P(g,0)!=p||native_guard(p)!=g)return;
 if(I(g,0x204)<before)trace(T_HURT,"Guard health decreased");
 if(knocked_out(g))trace(T_KO,"Guard entered knockout reaction");
}
static void clear_target(Officer*o){
 o->attack_age=-1;o->target=o->target_alo=0;o->shots=0;
 if(o->clip==OB_ATTACK)set_clip(o,OB_IDLE);
}
/* Approach and follow use wider passing space than the small patrol models.
 * Keep all steps on the same collision-checked walk path. When blocked, try a
 * tangent step around the partner. A narrow landing may start inside the gap. */
static bool walk_free(Officer*o,OBVec3 goal,float step,OBVec3*out){
 int index=(int)(o-team.officer);Officer*peer=team.officer+1-index;
 bool airborne=flight[index].phase||flight[1-index].phase;
 OBVec3 away=sub(o->pos,peer->pos);float gap=distance(o->pos,peer->pos);
 if(!move(o->pos,goal,step,out)||distance(*out,o->pos)<=.05f)return false;
 float next=distance(*out,peer->pos);
 if((next>=370||next>gap||ab(o->pos.z-peer->pos.z)>210)
    &&(!airborne||flight_peer_clear(o->pos,*out,index)))return true;
 OBVec3 lateral=gap>1?scale((OBVec3){-away.y,away.x,0},1.f/gap):(OBVec3){0,1,0};
 OBVec3 to=sub(goal,o->pos);
 if(to.x*lateral.x+to.y*lateral.y<0)lateral=scale(lateral,-1);
 OBVec3 sidestep=add(o->pos,scale(lateral,120));
 if(gap<340) sidestep=add(sidestep,scale(away,100.f/max(gap,1)));
 return move(o->pos,sidestep,step,out)&&distance(*out,o->pos)>.05f&&distance(*out,peer->pos)>gap
     &&(!airborne||flight_peer_clear(o->pos,*out,index));
}
static bool fight(Officer*o,float dt,OBVec3 player){
 OBVec3 q;void*g=0;
 if(o->attack_age>=0){
  g=o->target;
  if(g&&is_active_guard(g)&&P(g,0)==o->target_alo&&threat(g,player,&q)
     &&distance(o->pos,q)<=ob_attack_range()+35&&clear_to(o,q)){
   o->heading=heading(sub(q,o->pos));o->attack_age+=dt;
   /* Variant 42034 uses clip 36135: one event at 20/60. Show the
    * event pose even when the game step straddles the authored frame. */
   const float at=ob_attack_hit_time();
   if(!o->shots&&o->attack_age+.00001f>=at){
    o->attack_age=at;o->shots=1;strike(o);
   }
   if(o->attack_age+.00001f>=ob_clip_length(OB_ATTACK)){
    /* The ready poses at frames 80 and 0 match. Stay out of the
     * unrelated upright idle pose between consecutive attacks. */
    o->target=o->target_alo=0;o->shots=0;o->attack_age=-1;
   }else {set_clip(o,OB_ATTACK);return true;}
  }else {
   /* Preserve follow-through after a hit. Never keep an invalid actor
    * reference or submit another contact to a departed guard. */
   o->target=o->target_alo=0;
   if(o->shots&&o->attack_age<.80f){
    OBVec3 alt;
    if(!target(o,player,&alt)){
     o->attack_age+=dt;set_clip(o,OB_ATTACK);return true;
    }
   }
   clear_target(o);
  }
 }
 if(distance(o->pos,player)>1550){clear_target(o);return false;}
 g=target(o,player,&q);
 if(!g){clear_target(o);return false;}
 trace(T_THREAT,"Officer tracking a visible threat to Carmelita");
 o->target=g;o->target_alo=P(g,0);
 float d=distance(o->pos,q);o->heading=heading(sub(q,o->pos));
 if(d<=ob_attack_range()){
  /* Start the second animation a little later for a shared target,
   * without delaying the first officer or two independent targets. */
  Officer*peer=team.officer+(1-(o-team.officer));
  if(peer->target==g&&peer->target_alo==o->target_alo&&peer->attack_age>=0&&peer->attack_age<.15f){
   set_clip(o,OB_IDLE);return true;
  }
  o->attack_age=0;o->shots=0;set_clip(o,OB_ATTACK);return true;
 }
 if(d>ob_attack_range()*.82f){
  OBVec3 next;
  if(walk_free(o,q,dt*min(ob_walk_speed()*1.45f,340),&next)){
   o->pos=next;set_clip(o,OB_WALK);return true;
  }
 }
 set_clip(o,OB_IDLE);return true;
}
#include "flight_follow.inc"
static void follow(Officer*o,int i,float dt,OBVec3 player){
 OBVec3 goal=formation(player,i);
 bool floor=on_floor(&goal,150,-300);
 if(!floor||ab(goal.z-o->pos.z)>150||distance(o->pos,player)>850||o->blocked>.65f){
  if(begin_flight(o,i,player)){flight_tick(o,i,dt,player);return;}
 }
 if(!floor||ab(goal.z-o->pos.z)>250){set_clip(o,OB_IDLE);return;}
 float d=distance(o->pos,goal);OBVec3 next=o->pos;if(d>80&&walk_free(o,goal,dt*min(ob_walk_speed()*(d>650?1.45f:1.f),320),&next)){
  /* Shuffling sideways against a post is still blocked. */
  if(d>160&&distance(next,goal)>d-dt*24)o->blocked+=dt;else o->blocked=0;
  o->heading=heading(sub(next,o->pos));o->pos=next;set_clip(o,OB_WALK);return;}
 set_clip(o,OB_IDLE);if(d>160)o->blocked+=dt;else o->blocked=0;
}
static void tick(float dt){
 if(!team.active)return;if(!player_context()||P(world_ptr,0x1350)||F(police,0x34)<0){stop_team();return;}
 if(dt<=0||team.frame==native_frame)return;team.frame=native_frame;
 if(native_shop()||native_gadgets()||native_debug_menu()){ob_audio_stop_all();return;}
 OBVec3 player=pos(team.player);if(!finite3(player)){stop_team();return;}
 bool busy=I(police,0x18)!=0;
 int*health=native_hp(native_actor(team.player));
 team.alert=max(0,team.alert-dt);
 if(health){
  if(*health<team.last_hp){team.alert=1.6f;trace(T_ALERT,"Carmelita took damage. Checking nearby guards");}
  team.last_hp=*health;
 }
 for(int i=0;i<2;i++){Officer*o=&team.officer[i];o->guard_moving=false;
  if((unsigned)(o->slot+1u)>8u){clear_assignment(o);continue;}
  if(flight_tick(o,i,dt,player)){ /* Airborne officers land before ground combat/custody. */ }
  else if(o->cleanup_pending){pending_cleanup(o,dt);set_clip(o,OB_IDLE);}
  else if(o->slot>=0&&busy)set_clip(o,OB_IDLE);
  else if(o->slot>=0&&escort(o,dt,player)){ /* keep existing custody */ }
  else if(ab(player.z-o->pos.z)>300&&begin_flight(o,i,player)){flight_tick(o,i,dt,player);}
  else if(!fight(o,dt,player)){
   /* Reserve one defender while the other handles a cuffed guard. */
   if(!busy&&team.officer[1-i].slot<0&&assign(o,i)&&escort(o,dt,player)){}
   else follow(o,i,dt,player);
  }
  if(!team.active||!same_world())return;
  o->age+=dt;o->transition=min(1,o->transition+dt/.18f);float fade=min(1,F(police,0x34)*2+.02f);
  ob_render_pose(i,o->pos,o->heading,o->clip,o->clip==OB_ATTACK?o->attack_age:o->age,o->transition,fade);
 }
}
/* Only the gang's world preload at the successful native radio call site
 * is redirected. The regular radio animation and eligibility checks stay native.
 * The two officer models come from the embedded donor, not world zero. */
MS void ob_radio_world(int world){
 if(radio_request&&world==0&&I(police,0x18)==45){
  trace(T_SKIP,"Using embedded Interpol team. Gang preload skipped");
  return;
 }
 native_kept_world(world);
}
static bool radio_rig(void *root){
 if(!root || P(native_pup,0x10)!=root)return false;
 /* A cold call constructs the radio in native_use_original. For a retained
  * prop, PoliceProp writes to transform[0] without checking for an empty list. */
 void *radio=P(police,0x40);
 if(radio){
  uintptr_t first=(uintptr_t)P(radio,0x110),last=(uintptr_t)P(radio,0x118),limit=(uintptr_t)P(radio,0x120);
  if(!first || first%8 || last<=first || limit<last || (last-first)%8 || (limit-first)%8 ||
     last-first>4096*8 || !*(void**)first)return false;
 }
 uintptr_t b=(uintptr_t)P(root,0x110),e=(uintptr_t)P(root,0x118),c=(uintptr_t)P(root,0x120);
 if(!b || b%8 || e<b || c<e || (e-b)%8 || (c-b)%8 || e-b<98*8 || e-b>4096*8)return false;
 /* Native radio pose reads these transforms via the live puppet array. */
 static const unsigned char needed[]={0,5,18,21,23,25,27,29,59,63,65};
 for(unsigned j=0;j<sizeof(needed);j++){
  unsigned slot=needed[j];void *xf=((void**)b)[slot];
  if(!xf)return false;
  /* The native wrist inverse (42fd56) uses parent.world with no null test.
   * Finger and late pose loops also rely on a parent for local transforms. */
  if((slot==18||slot==21||slot==23||slot==59||slot==63||(slot>=25&&slot<=29&&I(xf,0xe0)==6)) && !P(xf,0xd8))return false;
 }
 return true;
}
MS bool ob_use(void*player,int gadget){
 int mode=ob_mode();backup_gang=mode==1;
 bool was=team.active,pending=team.pending;
 bool initial=gadget==45&&mode==2&&!was&&!pending&&!I(police,0x18)&&F(police,0x34)<0;
 if(initial){
  trace_bits=0;trace(T_CALL,"Carmelita 0.147.8 | Interpol radio requested");
  if(!world_ptr || !player || player!=P(native_pup,0x60) || !radio_rig(P(native_pup,0x10))){
   trace(T_RIG,"Waiting for a complete player rig. No charge");return false;
  }
  if(in_safehouse||P(world_ptr,0x1350)){
   trace(T_REJECTED,"Free roam required. No charge");return false;
  }
 }
 bool previous=radio_request;radio_request=initial;
 bool ok=native_use_original(player,gadget);
 radio_request=previous;
 if(initial&&!ok)trace(T_REJECTED,"Radio unavailable. Native gadget check declined the call");
 if(gadget!=45||!ok)return ok;
 if(was&&F(police,0x34)<0){stop_team();trace(T_END,"Backup dismissed");return ok;}
 if(I(police,0x18)==45&&P(police,8)==player&&mode==2){
  team.pending=true;team.active=false;team.serial=world_ptr?U(world_ptr,0):0xffffffffu;team.player=player;team.frame=-1;
  trace(T_ACCEPTED,"Radio accepted");
 }else if(pending&&I(police,0x18)!=45&&F(police,0x30)<0){stop_team();trace(T_CANCEL,"Call cancelled");}
 return ok;
}
MS void ob_pose(void*root_alo,float raw_dt){
 float dt=dt_safe(raw_dt);
 if(audio_suspended())ob_audio_stop_all();
 if(team.pending)trace(T_CONTEXT,"Checking player and world");
 if(team.active||team.pending){
  bool owned=same_world()&&P(police,8)==team.player;
  bool ready=owned && root_alo==P(police,0x10)&&root_alo==P(native_pup,0x10)&&player_context()&&!P(world_ptr,0x1350);
  if(!ready || (team.pending&&!radio_rig(root_alo))){
   trace(T_DROPPED,"Player or rig changed. Cancelling backup");
   if(owned&&I(police,0x18)==45&&root_alo==P(police,0x10)&&root_alo==P(native_pup,0x10))native_cancel_radio();
   stop_team();
  }
 }
 bool ours=(team.active||team.pending)&&same_world()&&root_alo==P(police,0x10);
 bool frame=ours&&dt>0&&I(police,0x1c)!=native_frame;
 if(ours&&team.active&&frame){trace(T_TICK,"First officer update");tick(dt);}
 bool hold=ours&&team.pending&&F(police,0x30)>=0;float arrival=hold?F(police,0x30):-1;
 if(hold)F(police,0x30)=-1;
 if(team.pending)trace(T_POSE,"Entering radio animation");
 native_pose_original(root_alo,raw_dt);
 if(!team.pending)return;
 trace(T_AFTER,"First radio pose returned");
 if(!player_context()){stop_team();return;}
 if(hold){
  trace(T_CLOCK,"Radio animation completed. Waiting for arrival");
  F(police,0x30)=arrival+(frame?dt:0);
  if(frame&&F(police,0x30)>=4.4f&&!spawn()&&(F(police,0x30)>9||!ob_asset_ready())){
   F(police,0x30)=-1;stop_team();
   trace(T_TIMEOUT,"Deployment skipped. No charge");
   status(ob_asset_ready()?"Interpol backup could not deploy. Check for a clear landing area. No gadget power was used.":"Interpol backup could not load the officer assets. No gadget power was used.");
  }
 }else if(I(police,0x18)!=45&&F(police,0x30)<0&&!team.active)stop_team();
}
MS void ob_stop(void){stop_team();native_stop_original();}
static unsigned char ob_scene_pending;
void ob_request_scene(void){__atomic_store_n(&ob_scene_pending,1,__ATOMIC_RELEASE);}
MS bool ob_scene_take(void){
 /* The native caller polls before simulation input, then clears/builds the
  * scene. A request during input or placement must wait for that boundary;
  * setting scene_rebuild immediately would cancel the requesting gadget. */
 bool native=native_scene_take_original();
 return __atomic_exchange_n(&ob_scene_pending,0,__ATOMIC_ACQ_REL)!=0||native;
}
extern H void board_tick(void),board_append(void*);
extern H int board_draw(const void*);
MS void ob_append(void*vec){if(audio_suspended())ob_audio_stop_all();native_append_original(vec);pj_append(vec);mg_model_append(vec);board_append(vec);sly_fx_append(vec);if(team.active&&same_world()){trace(T_APPEND,"Adding officers to scene");ob_render_append(vec);}}
/* This hook runs in PlaceScene's serial preparation, before placement workers.
 * Multiple ALO visibility queries in one frame must not repeat model updates. */
static void extensions_tick(void){
 static void *last_world;static uint32_t last_serial;static int last_frame=-1;
 uint32_t serial=world_ptr?U(world_ptr,0):0;
 if(last_world==world_ptr&&last_serial==serial&&last_frame==native_frame)return;
 last_world=world_ptr;last_serial=serial;last_frame=native_frame;
 pj_settings_tick();mg84_render_tick();board_tick();cv_tick();sly_audio_tick();sly_fx_update();
}
MS int ob_draw(const void*p){extensions_tick();pj_render_tick(p);int board=board_draw(p);if(board>=0)return board;if(pj_owns(p))return pj_visible(p)?1:0;if(mg_model_owns(p))return mg_model_visible(p)?1:0;if(sly_fx_owns(p))return sly_fx_visible(p)?1:0;if(ob_render_owns(p)){if(audio_suspended())ob_audio_stop_all();if(team.active)trace(T_DRAW,"First officer visibility check");return team.active&&same_world()&&!in_safehouse&&ob_render_visible(p)?1:0;}return native_draw_original(p);}
MS void ob_arrest_pose(void*a,int index){
 Officer*o=0;if(team.active&&same_world())for(int i=0;i<2;i++)if(team.officer[i].slot==index&&team.officer[i].guard==P(a,0)&&team.officer[i].guard_moving)o=&team.officer[i];
 float old=F(a,0x30);if(o)F(a,0x30)=o->guard_walk;native_pose_arrest_original(a,index);if(o&&P(a,0)==o->guard)F(a,0x30)=old;
}

#include "gang_follow.inc"
