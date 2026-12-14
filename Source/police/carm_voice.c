/* Optional original Sly3 effort replacement. Both original voice dispatchers
 * retain an exact trampoline when this option is off. Bank208/209 programs
 * keep their native random/no-repeat selection, pitch and five ADPCM samples.
 * Sly2's additional acrobatic actions reuse the original kick effort group;
 * this is a standing-Sly2 action mapping, not a dialogue replacement. */
#include "carm_voice.h"
#include "carm_voice_pcm.h"
extern H unsigned char carm_voice_blob[],carm_voice_end[],cv_sound[];
extern H int16_t carm_voice_pcm[],carm_voice_pcm_end[];
extern H MS void cv_decode_original(const CVVector*,size_t,size_t,CVVector*,bool*,uint32_t*,uint32_t*);
extern H uint8_t cv_voice_enabled;
extern H int cv_voice_volume,tri_paused;
extern H MS bool cv_original_file(int,bool,int),cv_original_native(int,int),cv_active(void);
extern H MS uint32_t ob_snd_bank_load(uint32_t,uint32_t),ob_snd_bank_id(uint32_t),ob_snd_play(const void*),ob_snd_playing(uint32_t);
extern H MS int ob_snd_bank_count(uint32_t);
extern H MS void ob_snd_bank_unload(uint32_t),ob_snd_stop(uint32_t),ob_snd_params(uint32_t,uint32_t,int,int,int,int);
extern H MS bool ob_sound_paused(int);
extern H MS void *hf_user_directory(void*);
extern H MS void hf_path_destroy(void*),pj_item_emplace(void*,void*),pj_item_destroy(void*);

#define CV_SECTOR 0xfff14834u
#define CV_OFFSET 0x01483401u
#define CV_BANK 0x43563834u
typedef struct {uint32_t mask,bank;int sound,volume,pan,pm,pb;int8_t registers[4];} CVPlay;
_Static_assert(sizeof(CVPlay)==32,"native SNDPLAYPARAMS");
static unsigned enabled;
static bool initialized,readonly_file,bank_loading,bank_failed;
static uint16_t path[32768],temporary[32768];
static uint32_t bank,voice,voice_serial;
static void *voice_world,*voice_player;
static bool voice_preview,have_last;
static float last_time;
static int last_frame=-1;

/* Run the original decoder first. Native EffectToneSample owns its vector and
 * cache allocation. Only replace existing elements of the exact private bank;
 * never allocate/free, change frame count, or touch any ordinary sound bank. */
MS void cv_decode(const CVVector *data,size_t begin,size_t end,CVVector *pcm,
                  bool *loop,uint32_t *loop_begin,uint32_t *loop_length){
 cv_decode_original(data,begin,end,pcm,loop,loop_begin,loop_length);
 if(!data||!pcm||!loop||*loop||!data->begin||!pcm->begin||end!=CV_BANK_BYTES||
    (uintptr_t)data->end<(uintptr_t)data->begin||
    (uintptr_t)data->capacity<(uintptr_t)data->end||
    (uintptr_t)data->end-(uintptr_t)data->begin!=CV_BANK_BYTES||
    (uintptr_t)pcm->end<(uintptr_t)pcm->begin||
    (uintptr_t)pcm->capacity<(uintptr_t)pcm->end||
    (size_t)(carm_voice_end-carm_voice_blob)!=CV_BANK_BYTES||
    (size_t)(carm_voice_pcm_end-carm_voice_pcm)!=CV_PCM_FRAMES)return;
 const CVPcm *sample=0;
 for(unsigned i=0;i<sizeof(cv_pcm_samples)/sizeof(cv_pcm_samples[0]);i++)
  if(begin==cv_pcm_samples[i].begin){sample=&cv_pcm_samples[i];break;}
 if(!sample||(uintptr_t)pcm->end-(uintptr_t)pcm->begin!=sample->frames*2u||
    sample->offset>CV_PCM_FRAMES||sample->frames>CV_PCM_FRAMES-sample->offset)return;
 const unsigned char *b=data->begin;
 for(unsigned i=0;i<CV_BANK_BYTES;i++)if(b[i]!=carm_voice_blob[i])return;
 int16_t *dst=pcm->begin;
 for(unsigned i=0;i<sample->frames;i++)dst[i]=carm_voice_pcm[sample->offset+i];
}

static bool finite(float x){return x>-1.e10f&&x<1.e10f;}
static bool same_text(const char *a,size_t n,const char *b){size_t i=0;for(;b[i];i++)if(i==n||a[i]!=b[i])return false;return i==n;}
static bool make_path(const char *name){
 unsigned char fallback[40]={0};const unsigned char *dir=user_override;
 bool own=*(const size_t*)(dir+8)==0;
 if(own){hf_user_directory(fallback);dir=fallback;}
 size_t n=*(const size_t*)(dir+8);const uint16_t *p=*(const uint16_t*const*)dir;
 bool valid=p&&n&&n<32730;
 if(valid)for(size_t i=0;i<n;i++)path[i]=p[i];
 if(own)hf_path_destroy(fallback);
 if(!valid)return false;
 if(path[n-1]!='\\'&&path[n-1]!='/')path[n++]='\\';
 size_t len=0;while(name[len])len++;
 for(size_t i=0;i<=len;i++)path[n+i]=(uint8_t)name[i];
 n+=len;for(size_t i=0;i<n;i++)temporary[i]=path[i];
 const char suffix[]=".tmp";for(size_t i=0;i<sizeof(suffix);i++)temporary[n+i]=(uint8_t)suffix[i];
 return true;
}
static void load_setting(void){
 if(initialized)return;initialized=true;
 if(!make_path("Carmelita_Voice.ini")){readonly_file=true;game_log("Carmelita voice1484: profile folder unavailable; Sly3 replacement off.\n");return;}
 const uint16_t rb[]={'r','b',0};void *f=native_wfopen(path,rb);
 if(!f){readonly_file=native_file_attributes(path)!=0xffffffffu;return;}
 char text[80];size_t n=native_fread(text,1,sizeof(text),f);int closed=native_fclose(f);
 if(!closed&&same_text(text,n,"version=1\r\nsly3_voice=1\r\n"))enabled=1;
 else if(!closed&&same_text(text,n,"version=1\r\nsly3_voice=0\r\n"))enabled=0;
 else if(!closed&&same_text(text,n,"version=1\nsly3_voice=1\n"))enabled=1;
 else if(!closed&&same_text(text,n,"version=1\nsly3_voice=0\n"))enabled=0;
 else{readonly_file=true;game_log("Carmelita voice1484: invalid/unsupported %ls retained unchanged.\n",path);}
}
static bool write_choice(const char *text,size_t bytes){
 const uint16_t wb[]={'w','b',0};void *f=native_wfopen(temporary,wb);if(!f)return false;
 bool ok=native_fwrite(text,1,bytes,f)==bytes;int closed=native_fclose(f);ok=ok&&!closed;
 if(ok)ok=native_move_file(temporary,path,9)!=0;
 if(!ok)native_delete_file(temporary);return ok;
}
static bool save_setting(void){
 if(readonly_file||!make_path("Carmelita_Voice.ini"))return false;
 char text[]="version=1\r\nsly3_voice=0\r\n";text[22]=enabled?'1':'0';
 return write_choice(text,sizeof(text)-1);
}
static bool valid_bank(void){return bank&&ob_snd_bank_id(bank)==CV_BANK&&ob_snd_bank_count(bank)==2;}
bool cv_bank_read(uint32_t sector,uint64_t offset,void *out,uint64_t bytes,bool *handled){
 if(sector!=CV_SECTOR){*handled=false;return false;}*handled=true;
 size_t n=(size_t)(carm_voice_end-carm_voice_blob);
 if(!bank_loading||offset!=CV_OFFSET||!out||bytes>n)return false;
 for(uint64_t i=0;i<bytes;i++)((unsigned char*)out)[i]=carm_voice_blob[i];return true;
}
static bool ensure_bank(void){
 if(valid_bank())return true;
 bank=voice=0;if(bank_failed)return false;
 bank_loading=true;bank=ob_snd_bank_load(CV_SECTOR,CV_OFFSET);bank_loading=false;
 if(!valid_bank()){
  if(bank)ob_snd_bank_unload(bank);bank=0;bank_failed=true;
  game_log("Carmelita voice1484: original Sly3 bank unavailable; current voice remains the fallback.\n");return false;
 }
 game_log("Carmelita voice1484: original Sly3 programs208/209 loaded; five source efforts use length-preserving PCM cleanup.\n");return true;
}
static void stop_voice(void){
 if(voice&&valid_bank()){ob_snd_params(voice,1,0,0,0,0);ob_snd_stop(voice);}
 voice=0;voice_world=voice_player=0;voice_preview=false;have_last=false;last_frame=-1;
}
static bool blocked(bool preview){
 if(!world_ptr||!cv_voice_enabled||cv_voice_volume<=0||P(cv_sound,0x250))return true;
 if(preview)return false;
 return !cv_active()||in_safehouse||tri_paused||scene_rebuild||!finite(F(clock_state,0))||
        !(F(clock_state,4)>0.f)||native_debug_menu()||native_gadgets()||native_shop()||
        native_cutscene()||native_replay()||ob_sound_paused(0)||ob_sound_paused(3);
}
void cv_tick(void){
 if(!initialized||!voice)return;
 bool changed=!world_ptr||world_ptr!=voice_world||(world_ptr&&U(world_ptr,0)!=voice_serial);
 if(!changed&&!voice_preview)changed=native_player(world_ptr)!=voice_player;
 if(!__atomic_load_n(&enabled,__ATOMIC_ACQUIRE)||changed||blocked(voice_preview)){stop_voice();return;}
 if(!valid_bank()||!ob_snd_playing(voice)){voice=0;voice_world=voice_player=0;voice_preview=false;}
}
/* -1 means delegate to the old exact dispatcher;0/1 are handled results. */
static int replacement(int action,bool preview){
 load_setting();if(!__atomic_load_n(&enabled,__ATOMIC_ACQUIRE)||(unsigned)action>5u)return -1;
 cv_tick();if(blocked(preview))return 0;
 if(!ensure_bank())return -1;
 float now=F(clock_state,0);
 if(!preview&&have_last&&last_frame==native_frame)return 1;
 if(!preview&&have_last&&finite(now)&&now>=last_time&&now-last_time<.08f)return 1;
 /* Landing effort should not cut off the same just-triggered attack. */
 if(!preview&&action==1&&voice&&have_last&&now>=last_time&&now-last_time<.18f)return 1;
 stop_voice();int volume=cv_voice_volume;if(volume>200)volume=200;
 CVPlay p={31,bank,action==1?0:1,volume*1024/100,0,0,0,{0,0,0,0}};
 voice=ob_snd_play(&p);if(!voice)return -1;
 voice_world=world_ptr;voice_serial=U(world_ptr,0);voice_player=native_player(world_ptr);voice_preview=preview;
 have_last=true;last_time=now;last_frame=native_frame;return 1;
}
MS bool cv_file(int action,bool preview,int supplied){int r=replacement(action,preview);return r<0?cv_original_file(action,preview,supplied):r!=0;}
MS bool cv_native(int action,int preview){int r=replacement(action,preview!=0);return r<0?cv_original_native(action,preview):r!=0;}

typedef struct {char *p;size_t n;char local[16];} CVString;
typedef struct {uintptr_t data[2];bool(MS *manager)(void*,const void*,int);void(MS *invoke)(void);} CVFunction;
typedef struct {CVString label,value;uint8_t disabled,header,pad[6];CVFunction select,adjust;} CVItem;
_Static_assert(sizeof(CVItem)==0x88,"native F9 row ABI");
static MS bool manager(void *out,const void *in,int op){
 if(op==1)P(out,0)=(void*)in;else if(op==2){*(uintptr_t*)out=*(const uintptr_t*)in;*((uintptr_t*)out+1)=*((const uintptr_t*)in+1);}else if(op==0)P(out,0)=0;return false;
}
extern H MS bool f9_prefix(const CVString*,const char*);
/* Reuse the UI thread's temporary path space. Each write rebuilds
 * its destination so changing a gait cannot touch the voice file. */
#define WALK_LABEL "Walk animation"
#define RUN_LABEL "Run animation"
#define MOTION_FILE "Carmelita_Movement.ini"
#define LEGACY_MOTION "walk=0\r\nrun=0\r\n"
#include "rope_styles.h"
#define HEELS_TEXT LEGACY_MOTION "heels=0\r\n"
#define MOTION_TEXT LEGACY_MOTION "rope=3\r\n"
extern H unsigned char f9_groups[14];
extern H bool eggs_open;
static bool anim_open;
static void show_anim(bool open){
 anim_open=open;
 if(open){
  eggs_open=false;
  for(int k=0;k<14;k++)f9_groups[k]=0;
 }
}
static bool motion_loaded,motion_readonly;
static unsigned motion_flags=3|ROPE_EXPERIMENTAL;
unsigned cv_motion_choice(void){
 if(motion_loaded)return motion_flags;
 motion_loaded=true;
 if(!make_path(MOTION_FILE)){motion_readonly=true;return motion_flags;}
 const uint16_t rb[]={'r','b',0};
 void *f=native_wfopen(path,rb);
 if(!f){motion_readonly=native_file_attributes(path)!=0xffffffffu;return motion_flags;}
 char buf[sizeof(HEELS_TEXT)]={0};
 size_t n=native_fread(buf,1,sizeof(buf),f);
 bool closed=!native_fclose(f);
 char a=buf[5],b=buf[12];
 buf[5]=buf[12]='0';
 unsigned style=ROPE_EXPERIMENTAL;
 bool valid=false;
 if(n==sizeof(LEGACY_MOTION)-1)valid=same_text(buf,n,LEGACY_MOTION);
 else if(n==sizeof(HEELS_TEXT)-1){
  char c=buf[21];buf[21]='0';
  valid=(c=='1'||c=='0')&&same_text(buf,n,HEELS_TEXT);
  if(c=='1')style=ROPE_HEELS;
 }else if(n==sizeof(MOTION_TEXT)-1){
  char c=buf[20];buf[20]='3';
  valid=c>='1'&&c<='6'&&same_text(buf,n,MOTION_TEXT);
  if(valid)style=(const unsigned char[]){ROPE_ONE,ROPE_TWO,ROPE_EXPERIMENTAL,ROPE_HEELS,ROPE_ONE_HALF,ROPE_EXPERIMENTAL_2}[c-'1'];
 }
 if(closed&&valid&&(a=='1'||a=='0')&&(b=='1'||b=='0'))
  motion_flags=(a=='1')|((b=='1')<<1)|style;
 else motion_readonly=true;
 return motion_flags;
}
static void motion_toggle(unsigned bit){
 cv_motion_choice();
 if(bit<4)motion_flags^=bit;
 else {
  static const unsigned char order[]={ROPE_ONE,ROPE_ONE_HALF,ROPE_TWO,ROPE_EXPERIMENTAL,ROPE_EXPERIMENTAL_2,ROPE_HEELS};
  unsigned idx=0;
  while(idx<6&&order[idx]!=(motion_flags&ROPE_MASK))idx++;
  motion_flags=(motion_flags&3u)|order[(idx+(bit==4?1:5))%6];
 }
 char buf[]=MOTION_TEXT;
 if(motion_flags&1)buf[5]='1';
 if(motion_flags&2)buf[12]='1';
 buf[20]="341256"[(motion_flags&ROPE_MASK)>>2];
 if(motion_readonly||!make_path(MOTION_FILE)||!write_choice(buf,sizeof(buf)-1))
  game_log("Carmelita movement changed for this session only.\n");
}
static MS void select(const void *capture){
 unsigned id=capture?*(const unsigned*)capture:0;
 if(id==5){show_anim(!anim_open);return;}
 if(id>=2&&id<=4){motion_toggle(1u<<(id-2));return;}
 if(capture&&*(const unsigned*)capture==1){replacement(2,true);return;}
 load_setting();stop_voice();bank_failed=false;__atomic_store_n(&enabled,!enabled,__ATOMIC_RELEASE);
 bool saved=save_setting();game_log("Carmelita voice1484: Sly3 gameplay efforts %s; %s.\n",enabled?"ON":"OFF",saved?"choice saved":"choice active for this session; preference file could not be saved");
}
static MS void adjust(const void *capture,const int *direction){if(!direction||!*direction)return;
 if(capture&&*(const unsigned*)capture==5)show_anim(*direction>0);
 else if(capture&&*(const unsigned*)capture==4)motion_toggle(*direction>0?4:12);
 else select(capture);}
/* Hand the native string constructor full labels, including long ones.
 * pj_item_emplace moves the string and pj_item_destroy releases the temp. */
extern H MS void f9_string_init(void*,const char*);

#define CV_LABEL "Sly 3 \"Carmelita Voice\""
#define CV_PREVIEW "Preview Sly 3"
MS bool cv_voice_group(const CVString *s,const char *prefix){
 return f9_prefix(s,prefix) || f9_prefix(s,CV_LABEL) || f9_prefix(s,CV_PREVIEW);
}
static void row(void *v,unsigned id,const char *label,const char *value,bool adjustable){
 CVItem it={0};f9_string_init(&it.label,label);f9_string_init(&it.value,value);it.select.data[0]=id;it.select.manager=manager;it.select.invoke=(void(MS*)(void))select;
 if(adjustable){it.adjust.data[0]=id;it.adjust.manager=manager;it.adjust.invoke=(void(MS*)(void))adjust;}
 pj_item_emplace(v,&it);pj_item_destroy(&it);
}
void cv_animation_menu(void *v){
 if(eggs_open)anim_open=false;
 if(anim_open)for(int k=0;k<14;k++)if(f9_groups[k]){anim_open=false;break;}
 row(v,5,anim_open?"[-] Animations":"[+] Animations","",true);
 if(!anim_open)return;
 unsigned flags=cv_motion_choice();
 row(v,2,"  " WALK_LABEL,(flags&1)?"Sly 3":"Original",true);
 row(v,3,"  " RUN_LABEL,(flags&2)?"Sly 3":"Original",true);
 unsigned style=flags&ROPE_MASK;
 row(v,4,"  Rope walk",style==ROPE_ONE?"Default 1":style==ROPE_ONE_HALF?"Default 1.5":
     style==ROPE_TWO?"Default 2":
     style==ROPE_HEELS?"High Heels Ropewalk":
     style==ROPE_EXPERIMENTAL_2?"Experimental Rope Walk 2":"Experimental Rope Walk 1",true);
}
void cv_menu(void *v){
 load_setting();row(v,0,CV_LABEL,enabled?"ON":"OFF",true);if(enabled)row(v,1,CV_PREVIEW,"Effort sounds",false);}
