/* Original Sly3 Triangle sound programs, dispatched by the exact authored
 * native ASEGA events. The source SFX IDs never enter Sly2's world map. */
#include "sly_audio.h"
#include "sly_audio_data.h"
#include "original_sly.h"
extern H const unsigned char sly_audio_blob[],sly_audio_end[];
extern H int tri_paused;
extern H MS void *os_near_obj(void *,void *,int);
extern H MS uint32_t ob_snd_bank_load(uint32_t,uint32_t),ob_snd_bank_id(uint32_t);
extern H MS int ob_snd_bank_count(uint32_t);
extern H MS void ob_snd_bank_unload(uint32_t),ob_snd_stop(uint32_t);
extern H MS uint32_t ob_snd_play(const void *),ob_snd_playing(uint32_t);
extern H MS void ob_snd_params(uint32_t,uint32_t,int,int,int,int);
extern H MS void ob_sound_attenuate(const OBVec3 *,float,float,float *,int *);
extern H MS bool ob_sound_paused(int);

#define SA_SECTOR 0xfff14900u
#define SA_OFFSET 0x01490001u
#define SA_VOICES 32
typedef struct {uint32_t mask,bank;int sound,volume,pan,pm,pb;int8_t registers[4];} SAPlay;
_Static_assert(sizeof(SAPlay)==32,"native SNDPLAYPARAMS ABI");
typedef struct {uint32_t handle;int target,near,far,pm;float volume;} SAVoice;
static SAVoice sa_voices[SA_VOICES];
static struct {void *root,*source,*world,*anim;uint32_t serial,generation,completed_generation;int oid,source_oid;bool valid,finishing;} sa_owner;
static uint32_t sa_generation;
static uint32_t sa_bank;
static bool sa_loading,sa_failed;
static unsigned sa_next;
static struct {unsigned events,plays,rejected,stopped,loads;} sa_stats;

static void sa_zero(void *p,size_t n){unsigned char *b=p;for(size_t i=0;i<n;i++)b[i]=0;}
static bool sa_finite(float f){union{float f;uint32_t u;}v={f};return(v.u&0x7f800000u)!=0x7f800000u;}
static float sa_unit(float f){return !(f>0)?0:f>=1?1:f;}
static bool sa_valid_bank(void){return sa_bank&&ob_snd_bank_id(sa_bank)==SA_BANK_ID&&ob_snd_bank_count(sa_bank)==SA_BANK_SOUNDS;}

bool sly_audio_bank_read(uint32_t sector,uint64_t offset,void *out,uint64_t bytes,bool *handled){
 if(sector!=SA_SECTOR){*handled=false;return false;}*handled=true;
 if(!sa_loading||offset!=SA_OFFSET||!out||bytes>SA_BANK_BYTES||
    (size_t)(sly_audio_end-sly_audio_blob)!=SA_BANK_BYTES)return false;
 for(uint64_t i=0;i<bytes;i++)((unsigned char *)out)[i]=sly_audio_blob[i];return true;
}
static bool sa_load(void){
 if(sa_valid_bank())return true;
 /* Once the sound system has restarted, old handle numbers may belong to
  * somebody else. Forget them before a fresh load; never stop stale voices. */
 sa_zero(sa_voices,sizeof(sa_voices));sa_bank=0;
 if(sa_failed)return false;
 sa_loading=true;sa_bank=ob_snd_bank_load(SA_SECTOR,SA_OFFSET);sa_loading=false;sa_stats.loads++;
 if(!sa_valid_bank()){
  if(sa_bank)ob_snd_bank_unload(sa_bank);sa_bank=0;sa_failed=true;
  game_log("Sly Triangle audio 1490: original Sly3 sound bank could not load.\n");return false;
 }
 game_log("Sly Triangle audio 1490: original Sly3 programs loaded; authored timing and pitch preserved.\n");return true;
}
static void sa_stop_voice(SAVoice *v){
 if(v->handle&&sa_valid_bank()&&ob_snd_playing(v->handle)){
  ob_snd_params(v->handle,1,0,0,0,0);ob_snd_stop(v->handle);sa_stats.stopped++;
 }sa_zero(v,sizeof(*v));
}
void sly_audio_release(void *root){
 if(root&&sa_owner.root!=root)return;
 for(int i=0;i<SA_VOICES;i++)sa_stop_voice(sa_voices+i);
 sa_zero(&sa_owner,sizeof(sa_owner));sa_next=0;sa_failed=false;
}
void sly_audio_finish(void *root){
 if(root&&sa_owner.valid&&sa_owner.root==root)sa_owner.finishing=true;
}
static bool sa_blocked(void){
 return !world_ptr||scene_rebuild||in_safehouse||tri_paused||ob_sound_paused(0)||ob_sound_paused(3)||
        native_cutscene()||native_replay()||native_debug_menu()||native_gadgets()||native_shop();
}
static bool sa_owner_ok(void){
 if(!sa_owner.valid||!world_ptr||scene_rebuild||world_ptr!=sa_owner.world||U(world_ptr,0)!=sa_owner.serial)return false;
 void *r=os_near_obj(world_ptr,0,sa_owner.oid);
 if(!r||r!=sa_owner.root||native_player(world_ptr)!=r)return false;
 void *s=os_near_obj(world_ptr,r,sa_owner.source_oid);
 return s&&s==sa_owner.source&&P(s,0x10)==r;
}
bool sly_audio_completed(void *root,void *source){
 return root&&source&&sa_owner.root==root&&sa_owner.source==source&&sa_owner.generation&&
        sa_owner.completed_generation==sa_owner.generation&&sa_owner_ok();
}
void sly_audio_bind(void *root,void *source){
 if(!root||!source||!world_ptr||scene_rebuild||P(source,0x10)!=root){sly_audio_release(0);return;}
 int oid=I(source,0x40);
 if(oid<506000||oid>=506013){sly_audio_release(0);return;}
 bool same=sa_owner.valid&&sa_owner.world==world_ptr&&sa_owner.serial==U(world_ptr,0)&&sa_owner.root==root;
 if(!same)sly_audio_release(0);
 sa_owner.root=root;sa_owner.source=source;sa_owner.world=world_ptr;
 sa_owner.serial=U(world_ptr,0);sa_owner.oid=I(root,0x40);sa_owner.source_oid=oid;sa_owner.valid=true;
 sa_owner.finishing=false;sa_owner.anim=0;sa_owner.completed_generation=0;
 if(!++sa_generation)++sa_generation;sa_owner.generation=sa_generation;
 if(!sa_owner_ok()||sa_blocked())sly_audio_release(0);
}
static bool sa_position(int target,OBVec3 *position){
 void *object=sa_owner.root;
 if(target==349){
  object=os_near_obj(world_ptr,sa_owner.root,316);
  if(!object||P(object,0x10)!=sa_owner.root||I(object,0x40)!=316)return false;
 }else if(target!=-1)return false;
 native_position(position,object);
 return sa_finite(position->x)&&sa_finite(position->y)&&sa_finite(position->z);
}
static bool sa_levels(const SAVoice *v,int *volume,int *pan){
 OBVec3 p;if(!sa_position(v->target,&p))return false;
 float gain=1;*pan=0;ob_sound_attenuate(&p,(float)v->near,(float)v->far,&gain,pan);
 if(!sa_finite(gain))return false;
 *volume=(int)(1024.f*sa_unit(gain)*v->volume);return true;
}
/* Shake 541 has exactly two start events. The user donor's world 7
 * header maps sound 187 to program 178, and sound 138 to program 138.
 * Keep one pair separate from the cane voice pool and never retain a
 * pointer to Murray's animation or the released guard. */
static struct {void *world,*root; unsigned serial; SAVoice voices[2];} ma;
static void murray_audio_end(void){
 for(int i=0;i<2;i++)sa_stop_voice(ma.voices+i);
 sa_zero(&ma,sizeof(ma));
}
MS void murray_audio_begin(void *root){
 murray_audio_end();
 if(!root||sa_blocked()||native_player(world_ptr)!=root)return;
 OBVec3 pos;native_position(&pos,root);
 if(!sa_finite(pos.x)||!sa_finite(pos.y)||!sa_finite(pos.z))return;
 float gain=1;int pan=0;ob_sound_attenuate(&pos,300.f,3000.f,&gain,&pan);
 if(!sa_finite(gain)||gain<=0||!sa_load())return;
 ma.world=world_ptr;ma.serial=U(world_ptr,0);ma.root=root;
 for(int i=0;i<2;i++){
  SAPlay params={31,sa_bank,i?138:178,(int)(1024.f*sa_unit(gain)),pan,0,0,{0,0,0,0}};
  ma.voices[i].handle=ob_snd_play(&params);
 }
}
static void murray_audio_tick(void){
 if(!ma.root)return;
 if(!world_ptr||world_ptr!=ma.world||U(world_ptr,0)!=ma.serial||
    sa_blocked()||native_player(world_ptr)!=ma.root||!sa_valid_bank()){
  murray_audio_end();return;
 }
 for(int i=0;i<2;i++){
  SAVoice *v=ma.voices+i;
  if(v->handle&&!ob_snd_playing(v->handle))v->handle=0;
 }
 if(!ma.voices[0].handle&&!ma.voices[1].handle)ma.root=0;
}
void sly_audio_tick(void){
 murray_audio_tick();
 if(!sa_owner.valid)return;
 if(!sa_owner_ok()||sa_blocked()){sly_audio_release(0);return;}
 if(!sa_valid_bank()){sa_zero(sa_voices,sizeof(sa_voices));return;}
 bool live=false;
 for(int i=0;i<SA_VOICES;i++){
  SAVoice *v=sa_voices+i;if(!v->handle)continue;
  if(!ob_snd_playing(v->handle)){sa_zero(v,sizeof(*v));continue;}
  int volume,pan;if(!sa_levels(v,&volume,&pan)||!volume){sa_stop_voice(v);continue;}
  ob_snd_params(v->handle,13,volume,pan,v->pm,0);
  live=true;
 }
 if(sa_owner.finishing&&!live){sa_zero(&sa_owner,sizeof(sa_owner));sa_failed=false;}
}
static void sa_observe_endpoint(void *anim,void *source,void *event){
 float end=F(source,0x110),at=F(anim,0x20),stamp=F(event,0);
 if(sa_owner.anim==anim&&F(anim,0x4c)==0&&sa_finite(end)&&end>0&&sa_finite(at)&&sa_finite(stamp)&&
    at>=end-.0001f&&at<=end+.0001f&&stamp>=end-.0001f&&stamp<=end+.0001f&&
    mv_original_sly_endpoint_event(source,event))sa_owner.completed_generation=sa_owner.generation;
}
bool sly_audio_event(void *anim,void *event){
 void *source=anim?P(anim,0x10):0;int id=source?I(source,0x40):0;
 if(!source||id<506000||id>=506013||!event)return false;
 int kind=I(event,4);
 if(kind==8){
  if(sa_owner.anim==anim&&sa_owner_ok()&&!sa_owner.finishing&&!sa_blocked()&&
     source==sa_owner.source&&P(anim,0x18)==sa_owner.root)sa_observe_endpoint(anim,source,event);
  return false; /* Visual events remain owned by the unchanged FX adapter. */
 }
 if(kind!=0)return false;
 /* Return handled even when ownership fails: a Sly3 ID must not dispatch
  * through the Sly2 original sound map during cancellation or world loss. */
 sa_stats.events++;
 if(!sa_owner_ok()||sa_owner.finishing||sa_blocked()||source!=sa_owner.source||P(anim,0x18)!=sa_owner.root||
    (sa_owner.anim&&sa_owner.anim!=anim)||
    (!sa_owner.anim&&F(anim,0x4c)==0)||
    !sa_finite(F(anim,0x4c))||F(anim,0x4c)<0||!mv_original_sly_audio_event(source,event)){
  sa_stats.rejected++;return true;
 }
 if(!sa_owner.anim)sa_owner.anim=anim;
 sa_observe_endpoint(anim,source,event);
 int index=-1;for(unsigned i=0;i<sizeof(sa_sounds)/sizeof(sa_sounds[0]);i++)if(sa_sounds[i].source==I(event,8)){index=sa_sounds[i].index;break;}
 if(index<0){sa_stats.rejected++;return true;}
 SAVoice fresh={0,I(event,12),I(event,16),I(event,20),0,F(event,32)};
 if(!sa_finite(fresh.volume)||fresh.volume<=0||fresh.volume>1.5f||fresh.near<0||fresh.far<=fresh.near||fresh.far>5000||
    !sa_finite(F(event,24))||F(event,24)<-1.f||F(event,24)>1.5f||F(event,28)!=0){sa_stats.rejected++;return true;}
 fresh.pm=(int)(F(event,24)*1524.f);
 int volume,pan;if(!sa_levels(&fresh,&volume,&pan)||!volume||!sa_load())return true;
 unsigned slot=sa_next;bool available=false;
 for(unsigned j=0;j<SA_VOICES;j++){
  unsigned k=(sa_next+j)%SA_VOICES;
  if(!sa_voices[k].handle||!ob_snd_playing(sa_voices[k].handle)){slot=k;sa_zero(sa_voices+k,sizeof(*sa_voices));available=true;break;}
 }
 if(!available)sa_stop_voice(sa_voices+slot);
 SAPlay params={31,sa_bank,index,volume,pan,fresh.pm,0,{0,0,0,0}};
 fresh.handle=ob_snd_play(&params);
 if(fresh.handle){sa_voices[slot]=fresh;sa_next=(slot+1)%SA_VOICES;sa_stats.plays++;}
 return true;
}
