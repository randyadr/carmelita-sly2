/* Standing Bentley's handheld magnet pole. F9 only queues an equip request;
 * the normal game update validates the player/assets and applies the native
 * gadget assignment after the menu closes. Native slot IDs are never edited
 * while constructing menu rows. */
#include "magnet_ui.h"
extern H MS void pj_item_emplace(void *,void *),pj_item_destroy(void *);
extern H void *mg84_current_bentley(void);

typedef struct {char *p;size_t n;char local[16];} MGString;
typedef struct {uintptr_t data[2];bool(MS *manager)(void *,const void *,int);void(MS *invoke)(void);} MGFunction;
typedef struct {MGString label,value;uint8_t disabled,header,pad[6];MGFunction select,adjust;} MGItem;
_Static_assert(sizeof(MGString)==32&&sizeof(MGFunction)==32&&sizeof(MGItem)==0x88,"native F9 row ABI");

static unsigned pending;
static unsigned selected_slot;
static bool expanded;
static void *requested_world,*requested_actor;
static uint32_t requested_serial;

static void text(MGString *s,const char *p){s->p=s->local;s->n=0;for(;p[s->n]&&s->n<15;s->n++)s->local[s->n]=p[s->n];s->local[s->n]=0;}
static MS bool manager(void *out,const void *in,int op){
 if(op==1)P(out,0)=(void*)in;
 else if(op==2){*(uintptr_t*)out=*(const uintptr_t*)in;*((uintptr_t*)out+1)=*((const uintptr_t*)in+1);}
 else if(op==0)P(out,0)=0;
 return false;
}
void mg84_ui_clear_request(void){__atomic_store_n(&pending,0,__ATOMIC_RELEASE);}
unsigned mg84_ui_peek_request(void){
 unsigned request=__atomic_load_n(&pending,__ATOMIC_ACQUIRE);
 if(!request)return 0;
 /* These old addresses are compared, never dereferenced. Only the freshly
  * queried current player/world supplies a readable native object. */
 void *actor=mg84_current_bentley();
 if(!actor||actor!=requested_actor||!world_ptr||world_ptr!=requested_world||U(world_ptr,0)!=requested_serial){mg84_ui_clear_request();return 0;}
 return request;
}
unsigned mg84_ui_take_request(void){
 unsigned request=mg84_ui_peek_request();
 return request?__atomic_exchange_n(&pending,0,__ATOMIC_ACQ_REL):0;
}
static void request(unsigned command){
 void *actor=mg84_current_bentley();
 if(!actor||!world_ptr)return;
 requested_world=world_ptr;requested_serial=U(world_ptr,0);requested_actor=actor;
 __atomic_store_n(&pending,command,__ATOMIC_RELEASE);
}
static MS void adjust(const void *capture,const int *direction){
 if(!capture||!direction||!*direction)return;
 unsigned row=*(const unsigned*)capture;
 if(row==0)expanded=!expanded;
 else if(row==1)selected_slot=(selected_slot+(*direction<0?2u:1u))%3u;
}
static MS void select(const void *capture){
 if(!capture)return;
 unsigned row=*(const unsigned*)capture;
 if(row==0)expanded=!expanded;
 else if(row==1)selected_slot=(selected_slot+1u)%3u;
 else if(row==2)request(selected_slot+1u);
 else if(row==3)request(4u);
}
extern H MS void f9_string_init(void*,const char*);
static void row(void *v,unsigned id,const char *label,const char *value,bool adjustable,bool disabled){
 MGItem item={0};f9_string_init(&item.label,label);text(&item.value,value);item.disabled=disabled;
 if(!disabled){
  item.select.data[0]=id;item.select.manager=manager;item.select.invoke=(void(MS *)(void))select;
  if(adjustable){item.adjust.data[0]=id;item.adjust.manager=manager;item.adjust.invoke=(void(MS *)(void))adjust;}
 }
 pj_item_emplace(v,&item);pj_item_destroy(&item);
}
void mg84_ui_menu(void *v){
 row(v,0,expanded?"  [-] Magnet Pole":"  [+] Magnet Pole","Bentley",true,false);
 if(!expanded)return;
 bool bentley=mg84_current_bentley()!=0;
 unsigned queued=mg84_ui_peek_request();
 row(v,1,"    Gadget button",selected_slot==0?"L1 / 1":selected_slot==1?"L2 / 2":"R2 / 3",true,false);
 row(v,2,"    Equip pole",!bentley?"Use Bentley":queued>=1&&queued<=3?"On resume":"Select to equip",false,!bentley);
 row(v,3,"    Remove pole",!bentley?"Use Bentley":queued==4?"On resume":"Select",false,!bentley);
 row(v,4,"    Hold to cast","Release: reel",false,true);
}
