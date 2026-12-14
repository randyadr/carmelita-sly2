#include "ob_wave.h"

static uint16_t le16(const unsigned char *p){return (uint16_t)(p[0]|p[1]<<8);}
static uint32_t le32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static bool tag(const unsigned char *p,const char *s){return p[0]==s[0]&&p[1]==s[1]&&p[2]==s[2]&&p[3]==s[3];}

bool ob_wave_parse(const void *bytes,size_t n,OBWave *out){
    if(!bytes||!out||n<12||n>OB_WAVE_MAX_BYTES)return false;
    const unsigned char *p=bytes,*fmt=0,*pcm=0,*smpl=0;
    uint32_t nfmt=0,npcm=0,nsmpl=0;
    if(!tag(p,"RIFF")||!tag(p+8,"WAVE")||(uint64_t)le32(p+4)+8!=n)return false;
    size_t at=12;
    while(at<n){
        if(n-at<8)return false;
        uint32_t len=le32(p+at+4);size_t data=at+8;
        if((uint64_t)len+(len&1u)>n-data)return false;
        if(tag(p+at,"fmt ")){if(fmt)return false;fmt=p+data;nfmt=len;}
        else if(tag(p+at,"data")){if(pcm)return false;pcm=p+data;npcm=len;}
        else if(tag(p+at,"smpl")){if(smpl)return false;smpl=p+data;nsmpl=len;}
        at=data+(size_t)len+(len&1u);
    }
    if(!fmt||nfmt<16||!pcm||!npcm||le16(fmt)!=1||le16(fmt+14)!=16)return false;
    uint32_t channels=le16(fmt+2),rate=le32(fmt+4),align=le16(fmt+12);
    if(channels<1||channels>2||rate<8000||rate>192000||align!=2*channels||
       le32(fmt+8)!=rate*align||npcm%align)return false;
    OBWave w={.samples=(const int16_t*)pcm,.rate=rate,.channels=channels,
              .frames=npcm/align,.loop_start=0,.loop_end=npcm/align,
              .loop=smpl==0,.has_smpl=smpl!=0};
    if(smpl){
        if(nsmpl<36)return false;
        uint32_t loops=le32(smpl+28),extra=le32(smpl+32);
        /* One simple forward/infinite authored loop is the exporter format.
         * Reject alternate loops or sampler data instead of guessing. */
        if(loops>1||nsmpl!=36u+loops*24u||extra)return false;
        if(loops){
            if(le32(smpl+40)||le32(smpl+52)||le32(smpl+56))return false;
            uint32_t start=le32(smpl+44),last=le32(smpl+48);
            if(start>last||last>=w.frames)return false;
            w.loop=true;w.loop_start=start;w.loop_end=last+1;
        }
    }
    *out=w;return true;
}

size_t ob_wave_fill(const OBWave *w,uint32_t *cursor,int16_t *dst,size_t cap){
    if(!w||!cursor||!dst||!w->samples||!cap||cap>OB_AUDIO_CHUNK||
       w->channels<1||w->channels>2||!w->frames||
       (w->loop&&(w->loop_start>=w->loop_end||w->loop_end>w->frames)))return 0;
    uint32_t end=w->loop?w->loop_end:w->frames,at=*cursor;
    if(at>end)return 0;
    size_t done=0;
    while(done<cap){
        if(at==end){if(!w->loop)break;at=w->loop_start;}
        size_t take=end-at;if(take>cap-done)take=cap-done;
        const int16_t *source=w->samples+(size_t)at*w->channels;
        for(size_t i=0;i<take*w->channels;i++)dst[done*w->channels+i]=source[i];
        at+=(uint32_t)take;done+=take;
    }
    *cursor=at;return done;
}
