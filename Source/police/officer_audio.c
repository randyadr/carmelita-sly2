#include "officer_audio.h"
#include "carm_voice.h"
#include "sly_audio.h"

/* Play the user's original sound83 through the game's own 989snd engine.
 * The embedded bank keeps its LFO, two differently tuned tones, ADSR and loop.
 * Only the three read calls inside snd_BankLoadByLoc are wrapped. Every normal
 * bank read is forwarded byte-for-byte to CDisc::FReadFileBytes. */
extern H unsigned char officer_sound_blob[],officer_sound_end[],ob_audio_hooks[];
extern H MS bool ob_disc_read(const void*,uint32_t,uint64_t,void*,uint64_t);
extern H MS uint32_t ob_snd_bank_load(uint32_t,uint32_t),ob_snd_bank_id(uint32_t);
extern H MS int ob_snd_bank_count(uint32_t);
extern H MS void ob_snd_bank_unload(uint32_t),ob_snd_stop(uint32_t);
extern H MS uint32_t ob_snd_play(const void*),ob_snd_playing(uint32_t);
extern H MS void ob_snd_params(uint32_t,uint32_t,int,int,int,int);
extern H MS void ob_sound_attenuate(const OBVec3*,float,float,float*,int*);
extern H MS bool ob_sound_paused(int);

#define JET_BANK_SECTOR 0xfff14780u
#define JET_BANK_OFFSET 0x01478001u
#define JET_BANK_ID 0x434a3830u
typedef struct {uint32_t mask,bank;int sound,volume,pan,pm,pb;int8_t registers[4];} JetPlay;
_Static_assert(sizeof(JetPlay)==32,"native SNDPLAYPARAMS host ABI");
typedef struct {uint32_t handle;bool requested,have_distance;float distance;int frame,pm;} JetVoice;
static JetVoice jet_voices[2];
static uint32_t jet_bank;
static bool bank_loading,bank_failed;

static void zero(void *p,size_t n){unsigned char *b=p;for(size_t i=0;i<n;i++)b[i]=0;}
static bool audio_finite(float x){return x>-1.e7f&&x<1.e7f;}
static float unit(float x){return !(x>0)?0:x>=1?1:x;}

/* Same MS ABI and five arguments as the original CDisc method. The sentinel
 * is meaningful only during our synchronous native load; no disc is changed. */
MS bool ob_audio_bank_read(const void *disc,uint32_t sector,uint64_t offset,void *out,uint64_t bytes){
    bool handled=false;bool result=cv_bank_read(sector,offset,out,bytes,&handled);
    if(handled)return result;
    result=sly_audio_bank_read(sector,offset,out,bytes,&handled);
    if(handled)return result;
    if(sector!=JET_BANK_SECTOR)return ob_disc_read(disc,sector,offset,out,bytes);
    size_t size=(size_t)(officer_sound_end-officer_sound_blob);
    if(!bank_loading||offset!=JET_BANK_OFFSET||!out||bytes>size)return false;
    unsigned char *p=out;
    for(uint64_t i=0;i<bytes;i++)p[i]=officer_sound_blob[i];
    return true;
}

static bool valid_bank(void){return jet_bank&&ob_snd_bank_id(jet_bank)==JET_BANK_ID&&ob_snd_bank_count(jet_bank)==1;}
static bool load_bank(void){
    if(valid_bank())return true;
    /* A complete native sound-system restart can reuse handles. Discard our
     * old voice identities before loading a fresh private bank. */
    if(jet_bank)zero(jet_voices,sizeof(jet_voices));
    jet_bank=0;
    if(bank_failed)return false;
    bank_loading=true;
    uint32_t h=ob_snd_bank_load(JET_BANK_SECTOR,JET_BANK_OFFSET);
    bank_loading=false;
    jet_bank=h;
    if(!valid_bank()){
        if(h)ob_snd_bank_unload(h);
        jet_bank=0;bank_failed=true;
        game_log("Interpol audio 1480: original flight bank could not load; flight remains silent.\n");
        return false;
    }
    game_log("Interpol audio 1480: original Sly 3 flight program loaded (LFO, two tones, ADSR and original loop).\n");
    return true;
}

static void stop(JetVoice *v){
    if(v->handle&&valid_bank()){
        /* Native StopSound keys off ADSR; its release can still be audible.
         * Silence first, then let the engine finish/reclaim the release. */
        ob_snd_params(v->handle,1,0,0,0,0);
        ob_snd_stop(v->handle);
    }
    zero(v,sizeof(*v));
}
void ob_audio_stop_all(void){
    for(int i=0;i<2;i++)stop(&jet_voices[i]);
    /* A transient load failure may be retried after the next deployment. */
    bank_failed=false;
}

static bool distance_to_listener(OBVec3 p,float *out){
    typedef bool (MS *Listener)(OBVec3*,float*);
    Listener listener=*(Listener*)ob_audio_hooks;
    if(!listener)return false;
    OBVec3 ear={0,0,0};float mat[9]={1,0,0,0,1,0,0,0,1};
    if(!listener(&ear,mat)||!audio_finite(ear.x)||!audio_finite(ear.y)||!audio_finite(ear.z))return false;
    float x=p.x-ear.x,y=p.y-ear.y,z=p.z-ear.z;
    float q=x*x+y*y+z*z;
    if(!(q>=0&&q<1.e14f))return false;
    __asm__("sqrtss %1,%0":"=x"(*out):"x"(q));
    return true;
}

static int pitch(JetVoice *v,OBVec3 p){
    if(v->have_distance&&v->frame==native_frame)return v->pm;
    float distance=0,dt=F(clock_state,4);int doppler=0;
    bool has=distance_to_listener(p,&distance);
    if(has&&v->have_distance&&dt>=.0001f&&dt<=.25f){
        /* Original Sly3 strength1: cm/s -> mph, then trunc(mph*1524/741).
         * A discontinuity beyond plausible flight speed resets the history. */
        float speed=(v->distance-distance)/dt*.02236936241388321f;
        if(speed>-8192.f&&speed<8192.f){int mph=(int)speed;doppler=mph*1524/741;}
    }
    v->distance=distance;v->have_distance=has;v->frame=native_frame;
    v->pm=-762+doppler; /* descriptor pitch -0.5 *1524, before native tone tuning */
    return v->pm;
}

void ob_audio_update(int index,bool playing,OBVec3 position,float fade){
    if((unsigned)index>=2)return;
    JetVoice *v=&jet_voices[index];
    if(!playing||!(fade>0)||!audio_finite(fade)||!audio_finite(position.x)||!audio_finite(position.y)||!audio_finite(position.z)||
       ob_sound_paused(3)||ob_sound_paused(0)){
        stop(v);return;
    }
    if(!load_bank()){stop(v);return;}
    float gain=1;int pan=0;
    ob_sound_attenuate(&position,3000.f,7000.f,&gain,&pan);
    int volume=(int)(1024.f*unit(gain)*unit(fade));
    if(!volume){stop(v);return;}
    int pm=pitch(v,position);
    if(v->handle&&!ob_snd_playing(v->handle)){
        v->handle=0;v->requested=false;v->have_distance=false;
        pm=-762;
    }
    if(!v->requested){
        v->requested=true;
        JetPlay params={31,jet_bank,0,volume,pan,-762,0,{0,0,0,0}};
        v->handle=ob_snd_play(&params);
        if(!v->handle)game_log("Interpol audio 1480: native sound voice unavailable for officer %d.\n",index);
    }
    if(v->handle)ob_snd_params(v->handle,13,volume,pan,pm,0);
}
