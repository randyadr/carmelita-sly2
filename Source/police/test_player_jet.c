#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "player_jet.c"
#include "player_jet_render.c"
/* Isolate jetpack rows; new menu components have separate native fixtures. */
unsigned char f9_groups[14];
MS void f9_string_init(void *v,const char *s){
 PJString *p=v;p->n=strlen(s);p->p=(char*)s;
}
void cv_menu(void *p){(void)p;}
void cv_animation_menu(void *p){(void)p;}
void mg84_ui_menu(void *p){(void)p;}

unsigned char police[8192],clock_state[64],native_pup[512],user_override[64],pj_emitters[24];
void *world_ptr;int native_frame;unsigned char scene_rebuild,in_safehouse,backup_gang;
static unsigned char board_data[4];static int board_size,board_pos;
static unsigned char saved[12];static int size,pos,writes;
MS void *file_open(const char *p,const char *mode){if(!strcmp(p,"Carmelita_Skateboard.dat")){board_pos=0;if(*mode=='w')board_size=0;return board_data;}assert(!strcmp(p,"Carmelita_Jetpack_v1.dat"));pos=0;if(*mode=='w'){size=0;writes++;}return saved;}
MS int file_get(void *f){if(f==board_data)return board_pos<board_size?board_data[board_pos++]:-1;assert(f==saved);return pos<size?saved[pos++]:-1;}
MS int file_put(int c,void *f){if(f==board_data){assert(board_size<4);board_data[board_size++]=c;return c;}assert(f==saved&&size<12);saved[size++]=c;return c;}
MS int file_close(void *f){assert(f==saved||f==board_data);return 0;}
static unsigned char world[8192],sly[0x2400],slylo[0x400],bentley[0x2400],bentlo[0x400],carmlo[0x400],slycls[16],bentcls[16];
static LFNativeXF slyxf[124],bentxf[24],carmxf[64];static LFNativeXF *slyptr[124],*bentptr[24],*carmptr[64];
static LFNativeGlobset donor;static LFNativeGlob dg[2];static LFNativeVertex dv[20];static uint32_t di[3]={0,1,2};static LFNativeSubglob ds;static PJSubcel dc;static float dcpos[9];static unsigned char dcedge[16];
static int current_kind=0,old_can_calls,spends,jumps,drains,slot_calls,equipped_mask,menu_calls,rows,available=1,power=100,cost=3;
static bool hybrid,menu,gadgets,shop,cutscene,replay,jump_ok=true;
static float drain_rate;static int last_slot;
static size_t alive,allocations,fail_at;static unsigned factory_calls,sound_starts,sound_stops,particle_batches;static bool sound_found;
static unsigned char clip[0x200],sound_event[60],emitter[0x50],emitterlo[0x180];static void *emarr[1];static PJItem items[16];
MS int game_log(const char *f,...){(void)f;return 0;}
MS bool pj_old_can(void *a,int id){(void)a;(void)id;old_can_calls++;return true;}
MS bool pj_is_class(const void *a,int id){if(a==emitterlo)return id==3;return a&&P(a,8)&&I(P(a,8),0)==id;}
MS void *native_player(void *w){return w==world&&current_kind!=2?(current_kind?slylo:slylo):bentlo;}
MS void *native_actor(void *lo){return lo==slylo?sly:lo==bentlo?bentley:0;}
MS void *pj_bentley(void){return available?bentley:0;}
MS LFNativeXF *pj_find_xf(void *root,int id){assert(root==bentlo&&id>=0&&id<24);return bentxf+id;}
MS bool mm_is_hybrid(const void *p){return hybrid&&p==slylo;}
MS bool native_debug_menu(void){return menu;}MS bool native_gadgets(void){return gadgets;}MS bool native_shop(void){return shop;}MS bool native_replay(void){return replay;}MS uint64_t native_cutscene(void){return cutscene;}
MS bool pj_jump_can(const void *j,int id){assert(j==sly+0xd0&&id==12);return jump_ok;}
MS void pj_jump_kind(void *j,int kind,int a,void *b){assert(j==sly+0xd0&&kind==17&&!a&&!b);jumps++;}
MS int native_power(void *a){assert(a==sly);return power;}MS int native_power_cost(int id){assert(id==12);return cost;}
MS void native_spend(void *a,int id){assert(a==sly&&id==12);spends++;power-=cost;}
MS void pj_old_drain(void *a,float rate){assert(a==sly||a==bentley);drains++;drain_rate=rate;}
MS unsigned pj_ability_mask(void *a,int id){assert(a==sly&&id==12);return equipped_mask;}
MS void pj_set_slot(void *a,int slot,int id){assert(a==sly&&id==12);last_slot=slot;slot_calls++;equipped_mask=1;}
MS void pj_old_menu(void *v_){assert(v_==items);menu_calls++;}
MS void pj_item_emplace(void *v_,void *it_){assert(v_==items&&rows<16);PJItem *it=it_,*d=items+rows++;*d=*it;d->value.p=d->value.local;}
MS void pj_item_destroy(void *it_){PJItem *it=it_;if(it->select.manager)it->select.manager(&it->select,&it->select,3);if(it->adjust.manager)it->adjust.manager(&it->adjust,&it->adjust,3);}
MS void *native_new(size_t n,const void *t){(void)t;if(++allocations==fail_at)return 0;void *p=calloc(1,n);assert(p);alive++;return p;}
MS void native_delete(void *p,size_t n){(void)n;if(p){assert(alive);alive--;free(p);}}
static void *get(size_t n){void *p=native_new(n,0);assert(p);return p;}
static void ident(float *m){for(int i=0;i<16;i++)m[i]=i%5==0?1:0;}
MS void *native_factory(void **out,const void *d,uint64_t n,int id){(void)d;assert(n==1&&id==-147800);factory_calls++;void *p=get(0x400);I(p,0x40)=id;LFNativeGlobset *gs=get(sizeof(*gs));P(p,0x230)=gs;LFNativeGlob *g=get(sizeof(*g));vec(&gs->globs,g,sizeof(*g));LFNativeXF *x=get(sizeof(*x));ident(x->mat);ident(x->world);LFNativeXF **xs=get(sizeof(void*));*xs=x;vec((void*)((char*)p+0x110),xs,sizeof(void*));*out=p;return p;}
MS void native_alo_delete(void *p){if(!p)return;LFNativeGlobset *gs=P(p,0x230);if(gs){LFNativeGlob *g=gs->globs.begin;size_t n=len(&gs->globs,400,16);for(size_t i=0;i<n;i++)drop(g+i);release(&gs->globs);native_delete(gs,sizeof(*gs));}LFNativeVec *x=(void*)((char*)p+0x110);for(size_t i=0,n=len(x,8,124);i<n;i++)native_delete(((void**)x->begin)[i],sizeof(LFNativeXF));release(x);native_delete(p,0x400);}
MS void native_emplace(void *vv,void **p){OBVector *a=vv;assert(a->end<a->capacity);*(void**)a->end=*p;a->end=(char*)a->end+8;}
MS void *pj_part_aseg(void *p,unsigned tag){assert(p==bentlo&&tag==0x488);return sound_found?clip:0;}
MS void pj_sound_event(void *owner,void *ev){if(I(ev,4)==0){assert(I(ev,8)==311&&I(ev,0xc)==-1&&P(owner,0x18)&&I(P(owner,0x18),0x40)==-147800&&P(owner,0x10)==clip&&F(owner,0x4c)==1);sound_starts++;}else{assert(I(ev,4)==1&&I(ev,8)==-1&&!P(owner,0x18)&&!P(owner,0x10));sound_stops++;}}
MS float pj_emitter_float(void *lo,bool b,int o){assert(lo==emitterlo&&b&&o==0x8c);return .2f;}
MS void *pj_mat_lo(void *m_,void *lo){assert(lo==emitterlo);float *m=m_;ident(m);m[12]=-10;m[13]=10;m[14]=-20;return m;}
MS bool pj_emit(void *lo,int n,const void *p_,const void *v_,const float *a,const float *b){assert(lo==emitterlo&&n==2);const V *p=p_,*vel=v_;assert(finv(p[0])&&finv(p[1])&&finv(vel[0])&&fabsf(b[0]-a[0]-.2f)<.0001f);particle_batches++;return true;}
static void init_fixture(void){
 world_ptr=world;U(world,0)=91;P(sly,8)=slylo;P(slylo,8)=slycls;I(slycls,0)=53;P(bentley,8)=bentlo;P(bentlo,8)=bentcls;I(bentcls,0)=55;I(sly,0x9a0)=3;P(sly,0xd0)=sly;
 for(int i=0;i<124;i++){ident(slyxf[i].world);slyptr[i]=slyxf+i;}for(int i=0;i<24;i++){ident(bentxf[i].world);bentptr[i]=bentxf+i;}for(int i=0;i<64;i++){ident(carmxf[i].world);carmptr[i]=carmxf+i;}
 vec((void*)(slylo+0x110),slyptr,sizeof(slyptr));vec((void*)(bentlo+0x110),bentptr,sizeof(bentptr));vec((void*)(carmlo+0x110),carmptr,sizeof(carmptr));
 /* Sly chest's authored axes: +Z forward, -Y up. */
 float *ch=slyxf[63].world;memset(ch,0,64);ch[0]=0;ch[1]=-1;ch[6]=-1;ch[8]=1;ch[14]=55;ch[15]=1;
 carmxf[5].world[14]=55;carmxf[15].world[14]=100;P(native_pup,0x10)=carmlo;P(native_pup,0x60)=slylo;U(native_pup,0x6c)=91;
 for(int i=0;i<20;i++){dv[i].pos[0]=i%2?-20:0;dv[i].pos[1]=(i%5-2)*10;dv[i].pos[2]=i<10?-30:30;dv[i].normal[0]=1;dv[i].weight[0]=255;}
 dg[0].name=dg[1].name=589;dg[0].template_index=dg[1].template_index=-1;dg[0].owner=dg[1].owner=20;dg[1].meshk=1;dg[0].group_flags=dg[1].group_flags=0x800;dg[0].hidden=dg[1].hidden=1;ident(dg[0].matrix);ident(dg[1].matrix);vec(&dg[0].vertices,dv,sizeof(dv));vec(&dg[0].indices,di,sizeof(di));ds.vertex_count=20;ds.index_count=3;ds.shader=(void*)0x13572468;ds.saa=(void*)0x24681357;ds.gpu=(void*)0x12345;vec(&dg[0].subglobs,&ds,sizeof(ds));vec(&dc.positions,dcpos,sizeof(dcpos));vec(&dc.edges,dcedge,sizeof(dcedge));vec(&dg[1].subcels,&dc,sizeof(dc));vec(&donor.globs,dg,sizeof(dg));P(bentlo,0x230)=&donor;
 I(sound_event,4)=0;I(sound_event,8)=311;F(sound_event,0x20)=.7f;vec((void*)(clip+0x160),sound_event,60);P(emitter,0)=emitterlo;P(emitterlo,0x10)=bentlo;P(emitterlo,0x110)=bentxf+18;emarr[0]=emitter;vec((void*)pj_emitters,emarr,8);F(clock_state,0)=100;
}
int main(void){
 init_fixture();assert(pj_model_ready());world_ptr=0;assert(!pj_model_ready());world_ptr=world;assert(alive==0);factory_calls=0;
 for(size_t fail=1;fail<=6;fail++){allocations=0;fail_at=fail;assert(!pj_model_ready());assert(alive==0&&factory_calls==0);}fail_at=0;allocations=0;
 available=0;assert(!pj_can(sly,12));available=1;assert(pj_can(sly,12));assert(factory_calls==1);size_t retained=alive,before=allocations;
 assert(!pj_can(bentley,12)==false&&old_can_calls==1);assert(pj_can(sly,44)&&old_can_calls==2);current_kind=2;assert(pj_can(sly,12)&&old_can_calls==3);current_kind=0;
 const int valid[]={0,1,5,10,12};for(unsigned i=0;i<sizeof(valid)/sizeof(*valid);i++){I(sly,0x1410)=valid[i];assert(pj_can(sly,12));}I(sly,0x1410)=2;assert(pj_can(sly,12));jump_ok=false;assert(!pj_can(sly,12));jump_ok=true;I(sly,0x1410)=3;assert(!pj_can(sly,12));I(sly,0x1410)=0;
 I(sly,0x9a0)=2;assert(!pj_can(sly,12));I(sly,0x9a0)=3;menu=true;assert(!pj_can(sly,12));menu=false;in_safehouse=1;assert(!pj_can(sly,12));in_safehouse=0;
 power=2;pj_start(sly);assert(!spends&&!jumps);power=100;pj_start(sly);assert(spends==1&&jumps==1&&power==97);
 pj_tune[3]=0;pj_drain(sly,1);assert(drains==0);pj_drain(bentley,1);assert(drains==1&&drain_rate==1);pj_tune[3]=5;pj_drain(sly,1);assert(drains==2&&drain_rate==5);
 rows=0;pj_menu(items);assert(rows==1&&menu_calls==1&&!strcmp(items[0].label.p,"[+] Easter Eggs"));
 pj_select(&items[0].select);
 rows=0;pj_menu(items);assert(rows==3&&menu_calls==2&&!strcmp(items[2].label.p,"  [+] Jetpack"));
 assert(!strcmp(items[1].label.p,"  Skateboard")&&!strcmp(items[1].value.p,"Stealth Slide"));
 assert(slide_mode());pj_select(&items[1].select);assert(board_choice==DECK_ORIGINAL);
 menu=true;pj_select(&items[1].select);pj_settings_tick();assert(board_choice==1&&board_size==0);
 menu=false;pj_settings_tick();assert(board_size==1&&board_data[0]=='1'&&!writes);
 board_loaded=false;board_choice=0;pj_settings_tick();assert(board_choice==1);
 pj_select(&items[2].select);rows=0;pj_menu(items);assert(rows==10&&!strcmp(items[1].value.p,"KH II Board"));
 int direction=-1;pj_adjust(&items[1].adjust,&direction);pj_settings_tick();assert(!board_choice&&board_data[0]=='0');
 menu=true;pj_adjust(&items[1].adjust,&direction);rows=0;pj_menu(items);
 assert(slide_mode()&&rows==10&&!strcmp(items[1].value.p,"Stealth Slide")&&board_data[0]=='0');
 menu=false;pj_settings_tick();assert(board_size==1&&board_data[0]=='2');
 board_loaded=false;board_choice=0;pj_settings_tick();assert(slide_mode());
 pj_select(&items[1].select);assert(!board_choice);
 pj_select(&items[1].select);assert(board_choice==DECK_KH2);
 pj_select(&items[1].select);assert(slide_mode());
 pj_adjust(&items[1].adjust,&direction);assert(board_choice==DECK_KH2);
 pj_settings_tick();board_loaded=false;board_size=1;board_data[0]='3';pj_settings_tick();assert(slide_mode());
 board_loaded=false;board_data[1]='x';board_size=2;board_data[0]='1';pj_settings_tick();assert(slide_mode());
 puts("PASS F9 Skateboard row and deferred choice save, reload, reverse and invalid file");
 for(unsigned row=0;row<4;row++){int dir=1;for(int j=0;j<300;j++)pj_adjust(&row,&dir);assert(pj_tune[row]==hi[row]);dir=-1;for(int j=0;j<300;j++)pj_adjust(&row,&dir);assert(pj_tune[row]==lo[row]);}unsigned resetrow=6;pj_select(&resetrow);assert(pj_tune[0]==3&&pj_tune[1]==-400&&pj_tune[2]==300&&pj_tune[3]==1);
 unsigned equiprow=5;pj_select(&equiprow);void *objects[2];OBVector out={objects,objects,objects+2};scene_rebuild=0;
 menu=true;pj_tick();pj_append(&out);assert(!slot_calls&&!scene_rebuild);menu=false;out.end=out.begin;pj_append(&out);assert(!slot_calls); /* Scene construction must not service input. */
 hybrid=true;U(native_pup,0x6c)=90;pj_tick();assert(!slot_calls&&!scene_rebuild);U(native_pup,0x6c)=91;hybrid=false;
 pj_tick();assert(slot_calls==1&&last_slot==1&&equipped_mask&&scene_rebuild);scene_rebuild=0;pj_tick();assert(slot_calls==1&&!scene_rebuild);
 native_frame++;pj_render_tick(slylo);assert(pj_visible(pj_pack.alo)&&!scene_rebuild);
 LFNativeGlob *cloned=((LFNativeGlobset*)P(pj_pack.alo,0x230))->globs.begin;assert(len(&((LFNativeGlobset*)P(pj_pack.alo,0x230))->globs,400,16)==2);assert(cloned[0].vertices.begin!=dv&&memcmp(cloned[0].vertices.begin,dv,sizeof(dv))==0);assert(((LFNativeSubglob*)cloned[0].subglobs.begin)->shader==ds.shader&&((LFNativeSubglob*)cloned[0].subglobs.begin)->saa==ds.saa&&!((LFNativeSubglob*)cloned[0].subglobs.begin)->gpu);assert(dg[0].hidden&&dg[1].hidden&&ds.gpu==(void*)0x12345);
 V mapped=point(pj_pack.mount,pj_pack.contact);assert(fabsf(mapped.x+8.5f)<.001f&&fabsf(mapped.z-17.5f)<.001f);
 hybrid=true;pj_model_update(sly,true);assert(pj_visible(pj_pack.alo));mapped=point(pj_pack.mount,pj_pack.contact);assert(fabsf(mapped.x+15.75f)<.001f&&fabsf(mapped.z-84.25f)<.001f);U(native_pup,0x6c)=90;assert(!pj_can(sly,12));pj_model_update(sly,true);assert(!pj_visible(pj_pack.alo));U(native_pup,0x6c)=91;
 carmxf[15].world[12]=45;carmxf[15].world[14]=carmxf[5].world[14];
 pj_model_update(sly,true);assert(pj_visible(pj_pack.alo));assert(pj_pack.mount[8]>.84f);
 carmxf[15].world[12]=0;carmxf[15].world[14]=carmxf[5].world[14]+45;
 for(int i=0;i<240;i++){
  carmxf[5].world[12]=carmxf[15].world[12]=i*2;native_frame++;pj_tick();pj_render_tick(slylo);
  mapped=point(pj_pack.mount,pj_pack.contact);assert(fabsf(mapped.x-(i*2-15.75f))<.001f);
  carmxf[5].world[12]=carmxf[15].world[12]=i*2+999;pj_render_tick(pj_pack.alo);
  V twice=point(pj_pack.mount,pj_pack.contact);assert(twice.x==mapped.x); /* One final-pose tick, not once per ALO. */
  carmxf[5].world[12]=carmxf[15].world[12]=i*2;assert(!scene_rebuild&&slot_calls==1);
 }assert(alive==retained&&allocations==before); /* No append call, rebuild or model allocation over four seconds. */
 sound_found=true;I(sly,0xd8)=17;I(sly,0xf4)=22;native_frame++;pj_render_tick(slylo);assert(sound_starts==1&&particle_batches==1);
 pj_render_tick(pj_pack.alo);assert(sound_starts==1&&particle_batches==1);F(clock_state,0)+=.05f;native_frame++;pj_render_tick(slylo);assert(particle_batches==2);
 menu=true;native_frame++;pj_render_tick(slylo);assert(sound_stops==1);menu=false;native_frame++;pj_render_tick(slylo);assert(sound_starts==2);
 I(sly,0xf4)=4;native_frame++;pj_render_tick(slylo);assert(sound_stops==2&&!scene_rebuild);
 sound_found=false;I(sly,0xf4)=22;F(clock_state,0)+=.05f;pj_model_update(sly,true);assert(pj_sound.state==2&&sound_starts==2);pj_model_hide();assert(!pj_sound.state&&!pj_visible(pj_pack.alo));
 U(world,0)=92;equipped_mask=0;pj_render_tick(slylo);assert(!pj_pack.alo&&alive==0); /* World-serial changes bypass the frame guard. */
 U(native_pup,0x6c)=92;equipped_mask=1;I(sly,0xf4)=4;native_frame++;pj_render_tick(slylo);assert(factory_calls==2&&pj_visible(pj_pack.alo)&&scene_rebuild);
 scene_rebuild=0;out.end=out.begin;pj_append(&out);assert(out.end==(char*)out.begin+8);native_frame++;pj_render_tick(slylo);assert(!scene_rebuild);
 world_ptr=0;pj_render_tick(0);assert(!pj_pack.alo&&alive==0);
 pj_tune[0]=45;pj_tune[1]=-675;pj_tune[2]=650;pj_tune[3]=.25;pj_slot=2;pj_dirty=true;
 menu=true;pj_settings_tick();assert(!writes);menu=false;pj_settings_tick();pj_settings_tick();assert(writes==1&&size==9);
 pj_loaded=false;pj_slot=0;pj_tune[0]=1;pj_tune[1]=pj_tune[2]=pj_tune[3]=0;
 pj_settings_tick();assert(pj_tune[0]==45&&pj_tune[1]==-675&&pj_tune[2]==650&&pj_tune[3]==.25f&&pj_slot==2);
 pj_loaded=false;saved[3]^=1;pj_slot=0;pj_settings_tick();assert(!pj_slot);
 puts("PASS deferred preferences, fresh load, checksum rejection");
 puts("PASS player Hover Pack: Sly/Carmelita eligibility, native launch/cost, Bentley isolation, F9 ranges/callbacks/deferred equip, deep-owned original model/cels, mount matrices, true per-frame mount/FX cadence, one scene insertion, zero per-frame model allocations, world cleanup, authored pj_sound start/stop, native emitter positioning/rate, allocation rollback.");return 0;
}
