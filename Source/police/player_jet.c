/* v1478: migrate the v0.38 Hover Pack to this game's native gadget/jump
 * engine. Ability 12, launch kind 17 and hover state 22 remain native.
 * Only the actual Sly player (including his Carmelita visual replacement)
 * gains access. Bentley's original behavior and tuning remain untouched. */
#include "player_jet.h"
#include "magnet_ui.h"
#include "carm_voice.h"
extern H MS bool pj_old_can(void *,int),pj_is_class(const void *,int),pj_jump_can(const void *,int);
extern H MS void pj_jump_kind(void *,int,int,void *),pj_old_drain(void *,float);
extern H MS void pj_set_slot(void *,int,int),pj_old_menu(void *),pj_item_emplace(void *,void *),pj_item_destroy(void *);
extern H MS unsigned pj_ability_mask(void *,int);
extern H MS void *pj_bentley(void);
extern H MS bool mm_is_hybrid(const void *);

H float pj_tune[4]={3.f,-400.f,300.f,1.f};
static int pj_slot=1;
static unsigned pj_pending_equip;
static bool pj_expanded;
H bool eggs_open;
extern H unsigned char f9_groups[14];
static void show_eggs(bool open){
 eggs_open=open;
 if(open)for(int k=0;k<14;k++)f9_groups[k]=0;
}
static const float lo[4]={1.f,-1500.f,0.f,0.f},hi[4]={60.f,400.f,1000.f,10.f},step[4]={1.f,25.f,25.f,.25f};

/* Fixed-size, versioned local preference record. No native save data
 * is touched. Persist only after the user finishes editing the menu. */
extern MS void *file_open(const char*,const char*);
extern MS int file_get(void*),file_put(int,void*),file_close(void*);
static bool pj_loaded,pj_dirty;
static unsigned pj_retry;
static unsigned char checksum_pref(const unsigned char *b){
 unsigned c=91;for(int i=0;i<8;i++)c=(c*33u)^b[i];return (unsigned char)c;
}
/* A separate preference leaves jetpack and base game saves untouched. */
#include "slide_mode.h"
H unsigned board_choice=STEALTH_SLIDE;
static bool board_loaded,board_dirty;
static void board_preferences(void){
 const char *path="Carmelita_Skateboard.dat";
 if(!board_loaded){
  board_loaded=true;
  if(!board_dirty){
   board_choice=STEALTH_SLIDE;
   void *f=file_open(path,"rb");
   if(f){
    int x=file_get(f),end=file_get(f);file_close(f);
    board_choice=end<0 && x>='0' && x<'0'+RIDE_COUNT ? (unsigned)(x-'0') : STEALTH_SLIDE;
   }
  }
 }
 if(board_dirty&&!native_debug_menu()){
  void*f=file_open(path,"wb");bool ok=false;
  if(f){ok=file_put('0'+board_choice,f)>=0;if(file_close(f))ok=false;}
  if(!ok)game_log("Skateboard choice could not be saved.\n");
  board_dirty=false;
 }
}
void pj_settings_tick(void){
 board_preferences();
 const char *path="Carmelita_Jetpack_v1.dat";
 unsigned char b[9]={'J','P',1};
 if(!pj_loaded){
  pj_loaded=true;
  if(!pj_dirty){
   void *f=file_open(path,"rb");
   if(f){
    int i=0;for(;i<9;i++){int c=file_get(f);if(c<0)break;b[i]=(unsigned char)c;}
    int tail=file_get(f);file_close(f);
    if(i==9&&tail<0&&b[0]=='J'&&b[1]=='P'&&b[2]==1&&b[7]<3&&b[8]==checksum_pref(b)){
     float values[4];for(int j=0;j<4;j++){values[j]=lo[j]+step[j]*b[3+j];if(values[j]>hi[j])return;}
     for(int j=0;j<4;j++)pj_tune[j]=values[j];pj_slot=b[7];
    }
   }
  }
 }
 if(!pj_dirty||native_debug_menu())return;
 for(int j=0;j<4;j++)b[j+3]=(unsigned char)((pj_tune[j]-lo[j])/step[j]);
 b[7]=(unsigned char)pj_slot;b[8]=checksum_pref(b);
 void *f=file_open(path,"wb");bool ok=f!=0;
 if(f){for(int i=0;i<9;i++)if(file_put(b[i],f)<0){ok=false;break;}if(file_close(f))ok=false;}
 if(!ok)game_log("Carmelita jetpack settings could not be saved.\n");
 pj_dirty=false;
}

bool pj_player(void *actor){
 if(!actor||!world_ptr||!P(actor,8)||!pj_is_class(P(actor,8),0x35))return false;
 return P(actor,8)==native_player(world_ptr);
}
void *pj_actor(void){
 if(!world_ptr)return 0;
 void *root=native_player(world_ptr),*actor=root?native_actor(root):0;
 return pj_player(actor)?actor:0;
}
void *pj_visible_root(void *actor){
 if(!pj_player(actor))return 0;
 void *source=P(actor,8);
 if(mm_is_hybrid(source)){
  if(source!=P(native_pup,0x60)||!P(native_pup,0x10)||U(native_pup,0x6c)!=U(world_ptr,0))return 0;
  return P(native_pup,0x10);
 }
 return source;
}
static bool playing(void){return world_ptr&&!in_safehouse&&!native_debug_menu()&&!native_gadgets()&&!native_shop()&&!native_cutscene()&&!native_replay();}
MS bool pj_can(void *actor,int ability){
 if(ability!=12||!pj_player(actor))return pj_old_can(actor,ability);
 if(!playing()||U(actor,0x9a0)<3u||!pj_visible_root(actor)||!pj_model_ready())return false;
 switch(I(actor,0x1410)){
  case 0:case 1:case 5:case 10:case 12:return true;
  case 2:return pj_jump_can((unsigned char*)actor+0xd0,12);
  default:return false;
 }
}
MS void pj_start(void *actor){
 if(!pj_can(actor,12))return;
 int cost=native_power_cost(12);
 if(cost<0||native_power(actor)<cost)return;
 native_spend(actor,12);
 pj_jump_kind((unsigned char*)actor+0xd0,17,0,0);
}
MS void pj_drain(void *actor,float rate){
 if(pj_player(actor))rate=pj_tune[3];
 if(rate>0.f)pj_old_drain(actor,rate);
}

/* Audited GNU std::string / std::function ITEM ABI. The engine moves the
 * temporary row and owns every resulting row, including string buffers.
 * Labels use the game constructor. Only short values use inline storage.
 * This adds one collapsible section to the existing F9 menu; no second F9
 * input or pause handler is installed. */
typedef struct {char *p;size_t n;char local[16];} PJString;
typedef struct {uintptr_t data[2];bool(MS *manager)(void *,const void *,int);void(MS *invoke)(void);} PJFunction;
typedef struct {PJString label,value;uint8_t disabled,header,pad[6];PJFunction select,adjust;} PJItem;
_Static_assert(sizeof(PJString)==32&&sizeof(PJFunction)==32&&sizeof(PJItem)==0x88,"native F9 item ABI");
static void str(PJString *s,const char *p){s->p=s->local;s->n=0;for(;p[s->n]&&s->n<15;s->n++)s->local[s->n]=p[s->n];s->local[s->n]=0;}
static void num(char *out,float f,int row){int n=(int)f,k=0,j=0;char rev[12];if(n<0){out[k++]='-';n=-n;}do{rev[j++]='0'+n%10;n/=10;}while(n);while(j)out[k++]=rev[--j];if(row==3){int frac=((int)(f*4.f)&3)*25;out[k++]='.';out[k++]='0'+frac/10;out[k++]='0'+frac%10;out[k++]='x';}else if(row==0){out[k++]=' ';out[k++]='s';}out[k]=0;}
static MS bool manager(void *out,const void *in,int op){
 if(op==1)P(out,0)=(void*)in;
 else if(op==2){*(uintptr_t*)out=*(const uintptr_t*)in;*((uintptr_t*)out+1)=*((const uintptr_t*)in+1);}
 else if(op==0)P(out,0)=0;
 return false;
}
MS void pj_adjust(const void *capture,const int *dir){
 if(!capture||!dir)return;unsigned row=*(const unsigned*)capture;int d=*dir<0?-1:*dir>0?1:0;if(!d)return;
 if(row==9){show_eggs(d>0);return;}
 if(row==8){board_choice=(board_choice+(d<0?RIDE_COUNT-1:1))%RIDE_COUNT;board_dirty=true;return;}
 if(row<=4)pj_dirty=true;
 if(row<4){float f=pj_tune[row]+step[row]*d;if(f<lo[row])f=lo[row];if(f>hi[row])f=hi[row];pj_tune[row]=f;}
 else if(row==4)pj_slot=(pj_slot+(d<0?2:1))%3;
 else if(row==7)pj_expanded=!pj_expanded;
}
MS void pj_select(const void *capture){
 if(!capture)return;unsigned row=*(const unsigned*)capture;
 if(row==9)show_eggs(!eggs_open);
 else if(row==5){pj_retry=0;__atomic_store_n(&pj_pending_equip,1,__ATOMIC_RELEASE);}
 else if(row==6){pj_dirty=true;pj_tune[0]=3;pj_tune[1]=-400;pj_tune[2]=300;pj_tune[3]=1;}
 else if(row==7)pj_expanded=!pj_expanded;
 else {int dir=1;pj_adjust(capture,&dir);}
}
extern H MS void f9_string_init(void*,const char*);
static void add_row(void *v,unsigned row,const char *label,const char *value,bool adjust){
 PJItem it={0};f9_string_init(&it.label,label);str(&it.value,value);
 it.select.data[0]=row;it.select.manager=manager;it.select.invoke=(void(MS *)(void))pj_select;
 if(adjust){it.adjust.data[0]=row;it.adjust.manager=manager;it.adjust.invoke=(void(MS *)(void))pj_adjust;}
 pj_item_emplace(v,&it);pj_item_destroy(&it);
}
MS void pj_menu(void *v){
 /* Give the voice items to the native group builder, including preview.
    Its open/collapse behavior and item ownership stay native. */
 cv_menu(v);
 pj_old_menu(v);
 if(eggs_open)for(int k=0;k<14;k++)if(f9_groups[k]){eggs_open=false;break;}
 cv_animation_menu(v);
 add_row(v,9,eggs_open?"[-] Easter Eggs":"[+] Easter Eggs","",true);
 if(!eggs_open)return;
 mg84_ui_menu(v);
 board_preferences();
 add_row(v,8,"  Skateboard",slide_mode()?"Stealth Slide":board_choice==DECK_KH2?"KH II Board":"Original Board",true);
 add_row(v,7,pj_expanded?"  [-] Jetpack":"  [+] Jetpack","Sly / Carmelita",true);
 if(!pj_expanded)return;
 char value[16];
 for(unsigned i=0;i<4;i++){num(value,pj_tune[i],i);const char *label=i==0?"    Duration":i==1?"    Vertical speed":i==2?"    Forward speed":"    Power drain";add_row(v,i,label,value,true);}
 add_row(v,4,"    Gadget button",pj_slot==0?"L1 / 1":pj_slot==1?"L2 / 2":"R2 / 3",true);
 add_row(v,5,"    Equip jetpack",__atomic_load_n(&pj_pending_equip,__ATOMIC_ACQUIRE)?"On resume":"Select to equip",false);
 add_row(v,6,"    Reset jetpack","Defaults",false);
}
/* Input update is independent of the scene's ALO inventory: a first equip
 * must work before the new pack is present in that inventory. */
void pj_tick(void){
 void *actor=pj_actor();
 if(playing()&&__atomic_exchange_n(&pj_pending_equip,0,__ATOMIC_ACQ_REL)){
  if(actor&&pj_visible_root(actor)&&pj_model_ready()){pj_retry=0;pj_set_slot(actor,pj_slot,12);scene_rebuild=1;game_log("Carmelita jetpack 1478: equipped native Hover Pack on slot %d.\n",pj_slot+1);}
  else if(actor&&++pj_retry<90){__atomic_store_n(&pj_pending_equip,1,__ATOMIC_RELEASE);}
  else game_log("Carmelita jetpack 1491: native Bentley pack unavailable in current world; equip request skipped.\n");
 }
}
/* NPcCharDrawOverride is called in PlaceScene's serial preparation loop,
 * before its placement workers. At this point player/puppet animation poses
 * are complete. Calls later in the same native frame must not advance FX or
 * repeat work for each ALO. The pack need not already be in the scene. */
void pj_render_tick(const void *p){
 (void)p;
 static void *last_world;
 static uint32_t last_serial;
 static int last_frame=-1;
 uint32_t serial=world_ptr?U(world_ptr,0):0;
 if(last_world==world_ptr&&last_serial==serial&&last_frame==native_frame)return;
 last_world=world_ptr;last_serial=serial;last_frame=native_frame;
 void *actor=pj_actor();
 bool enabled=actor&&!in_safehouse&&!native_cutscene()&&!native_replay()&&pj_ability_mask(actor,12)!=0;
 pj_model_update(actor,enabled);
}
void pj_append(void *vec){pj_model_append(vec);}
