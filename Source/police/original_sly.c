/* Original Sly3 combo clips, independently owned by the current native world.
 * No cached actor/clip pointer, fake ASEG layout or borrowed track ownership. */
#include <stdint.h>
#include <stddef.h>
#include "original_sly.h"
#define MS __attribute__((ms_abi))
#define H __attribute__((visibility("hidden")))
#define P(p,o) (*(void**)((unsigned char*)(p)+(o)))
#define I(p,o) (*(int32_t*)((unsigned char*)(p)+(o)))
#define U(p,o) (*(uint32_t*)((unsigned char*)(p)+(o)))
#define F(p,o) (*(float*)((unsigned char*)(p)+(o)))
#include "original_sly_rig.h"
#include "original_sly_metadata.h"
extern H void *world_ptr;
extern H const unsigned char os_blob[],os_blob_end[];
extern H MS void *os_near_obj(void*,void*,int);
extern H MS void *os_new_obj(int,void*,void*,int,int);
extern H MS void *os_aseg_data(void*);
extern H MS void os_bis_ctor(void*),os_bis_open(void*,int,const void*),os_bis_dtor(void*);
extern H MS void os_load_aseg(void*,void*,void*);
extern H MS int game_log(const char*,...);

static int classid(void *p) {void*c=p?P(p,8):0;return c?I(c,0):-1;}
static int goodcane(void *world,void *root) {
    void *cane=os_near_obj(world,root,316);
    if(!cane||P(cane,0x10)!=root||classid(cane)!=0x30||I(cane,0x40)!=316)return 0;
    void **a=P(cane,0x110),**z=P(cane,0x118),**r=P(root,0x110);
    if(!a||!z||(uintptr_t)z<(uintptr_t)a||z-a!=2||!r)return 0;
    for(int i=0;i<2;i++) {
        void*x=a[i];
        if(!x||I(x,0xe0)!=(i?6:1)||I(x,0xe4)!=316||P(x,0xd8)!=(i?a[0]:r[36]))return 0;
        for(int j=0;j<16;j++)if(U(x,0x80+j*4)!=os_cane_rest[i][j])return 0;
    }
    return P(cane,0x128)==a[0]&&P(cane,0x130)==a[1]&&P(cane,0x138)==a[1];
}
static int goodrig(void *root) {
    if(!root||I(root,0x40)<=0||classid(root)!=0x35)return 0;
    void **a=P(root,0x110),**z=P(root,0x118);
    if(!a||!z||(uintptr_t)z<(uintptr_t)a||z-a<SLY_TARGET_XFS||z-a>512)return 0;
    for(int i=0;i<SLY_TARGET_XFS;i++) {
        void*x=a[i];int p=os_rig[i].parent;
        if(!x||I(x,0xe0)!=os_rig[i].kind||I(x,0xe4)!=os_rig[i].tag
           ||P(x,0xd8)!=(p<0?0:a[p]))return 0;
    }
    for(int i=0;i<3;i++)if(P(root,0x128+8*i)!=a[os_refs[i]])return 0;
    unsigned char *pairs=P(root,0x140),*end=P(root,0x148);
    if(!pairs||!end||end-pairs!=4*0xe8)return 0;
    unsigned seen=0;
    for(int i=0;i<4;i++)for(int j=0;j<4;j++) {
        void*q=pairs+0xe8*i;
        if(P(q,0)==a[os_pairs[j].target]&&P(q,8)==a[os_pairs[j].upper]
           &&P(q,16)==a[os_pairs[j].lower]&&P(q,24)==a[os_pairs[j].end]
           &&P(a[os_pairs[j].upper],0x140)==q)seen|=1u<<j;
    }
    return seen==15;
}
static int good_event(void *ev,const struct OSEvent *m,int list,int pristine,float duration){
    if(I(ev,4)!=m->kind)return 0;
    /* Native RetractAsega stamps end events with the stopping time. */
    if(list==2&&!pristine){
        if((U(ev,0)&0x7f800000u)==0x7f800000u||F(ev,0)<0.f||F(ev,0)>duration)return 0;
    }else if(F(ev,0)!=m->frame*(1.0f/60.0f))return 0;
    uint32_t expected[13]={0};expected[0]=(uint32_t)m->an0;expected[1]=(uint32_t)m->an1;
    if(m->kind==0){
        expected[2]=(uint32_t)m->near;expected[3]=(uint32_t)m->far;
        expected[4]=m->pitch_bits;expected[5]=m->doppler_bits;expected[6]=m->volume_bits;
    }else if(m->kind==5){
        union{float f;uint32_t u;}t={m->to_frame*(1.0f/60.0f)};
        expected[4]=t.u;expected[5]=m->speed_bits;
    }else if(m->kind==7||m->kind==8)expected[4]=m->fade_bits;
    for(int i=0;i<13;i++)if(U(ev,8+i*4)!=expected[i])return 0;
    return 1;
}
static int goodclip(void *clip,void *root,int actor_oid,const struct OSClip *m,int priority,int pristine) {
    if(!clip||classid(clip)!=0x6d||I(clip,0x40)!=m->private_oid
       ||P(clip,0x10)!=root||P(clip,0x60)||I(clip,0x1a8)!=priority
       ||I(clip,0x1ac)||F(clip,0x1b0)!=1.f)return 0;
    unsigned char*d=os_aseg_data(clip);
    if(!d||d!=(unsigned char*)clip+0x110||U(d,0)!=m->duration_bits)return 0;
    unsigned char*a=P(d,8),*z=P(d,16);
    if(!a||!z||z-a!=m->count*32)return 0;
    for(int i=0;i<m->count;i++) {
        unsigned char*c=a+32*i;int k=m->first_channel+i;
        if(I(c,0)!=(os_channels[k].cane?316:actor_oid)||I(c,4)!=os_channels[k].sub||I(c,8)!=0
           ||I(c,12)!=os_channels[k].scalar)return 0;
        if(I(c,12)) {if(P(c,16)||!P(c,24))return 0;}
        else if(!P(c,16)||P(c,24))return 0;
    }
    if(P(d,32)!=P(d,40))return 0;
    int k=m->first_event;
    for(int list=0;list<3;list++) {
        unsigned char *ev=P(d,56+24*list),*evend=P(d,64+24*list);
        int count=m->event_count[list];
        if(!count) {if(ev!=evend)return 0;continue;}
        if(!ev||!evend||evend-ev!=count*60)return 0;
        for(int i=0;i<count;i++,ev+=60,k++) {
            if(!good_event(ev,os_events+k,list,pristine,F(d,0)))return 0;
        }
    }
    return 1;
}
int mv_original_sly_audio_event(void *source,void *event){
    if(!source||!event||classid(source)!=0x6d||I(event,4)!=0)return 0;
    const struct OSClip *m=0;
    for(int i=0;i<SLY_ORIGINAL_CLIPS;i++)if(os_clips[i].private_oid==I(source,0x40)){m=os_clips+i;break;}
    if(!m)return 0;
    unsigned char *d=os_aseg_data(source);
    if(d!=(unsigned char*)source+0x110||U(d,0)!=m->duration_bits)return 0;
    int k=m->first_event;
    for(int list=0;list<3;list++){
        uintptr_t a=(uintptr_t)P(d,56+list*24),z=(uintptr_t)P(d,64+list*24),p=(uintptr_t)event;
        unsigned n=(unsigned)m->event_count[list];
        if(z<a||z-a!=(size_t)n*60)return 0;
        if(a&&p>=a&&p<z&&(p-a)%60==0){
            const struct OSEvent *e=os_events+k+(p-a)/60;
            return e->kind==0&&good_event(event,e,list,0,F(d,0));
        }
        k+=(int)n;
    }
    return 0;
}
int mv_original_sly_endpoint_event(void *source,void *event){
    if(!source||!event||classid(source)!=0x6d||(I(event,4)!=0&&I(event,4)!=8))return 0;
    const struct OSClip *m=0;
    for(int i=0;i<SLY_ORIGINAL_CLIPS;i++)if(os_clips[i].private_oid==I(source,0x40)){m=os_clips+i;break;}
    if(!m)return 0;
    unsigned char *d=os_aseg_data(source);
    if(d!=(unsigned char*)source+0x110||U(d,0)!=m->duration_bits)return 0;
    uintptr_t a=(uintptr_t)P(d,104),z=(uintptr_t)P(d,112),p=(uintptr_t)event;
    if(!a||z<a||z-a!=(size_t)m->event_count[2]*60||p<a||p>=z||(p-a)%60)return 0;
    const struct OSEvent *e=os_events+m->first_event+m->event_count[0]+m->event_count[1]+(p-a)/60;
    return (e->kind==0||e->kind==8)&&good_event(event,e,2,0,F(d,0));
}
MS void *mv_original_sly_clip(void *root,int source_oid) {
    const struct OSClip *m=0;
    for(int i=0;i<SLY_ORIGINAL_CLIPS;i++)if(os_clips[i].source==source_oid) {m=&os_clips[i];break;}
    void *world=world_ptr;
    if(!m||!world||!goodrig(root))return 0;
    int actor_oid=I(root,0x40);
    if(os_near_obj(world,root,actor_oid)!=root||!goodcane(world,root))return 0;
    void *clip=os_near_obj(world,root,m->private_oid);
    if(clip)return goodclip(clip,root,actor_oid,m,m->priority,0)?clip:0;
    size_t total=(size_t)(os_blob_end-os_blob);
    if(m->size<32||m->size>65536||m->offset>total||m->size>total-m->offset)return 0;
    clip=os_new_obj(0x6d,world,root,m->private_oid,-1);
    if(!clip)return 0;
    _Alignas(16) unsigned char bis[64];
    os_bis_ctor(bis);os_bis_open(bis,(int)m->size,os_blob+m->offset);
    os_load_aseg(os_aseg_data(clip),clip,bis);
    size_t consumed=*(size_t*)(bis+0x18);os_bis_dtor(bis);
    /* A failed partial object remains owned by the world. Repeated lookup
     * rejects it; no reload or manual deletion of registered objects occurs. */
    if(consumed!=m->size||!goodclip(clip,root,7,m,0,1))return 0;
    /* Verified source EOPID118 -> target EOPID112 / ASEG::prio. The native
     * ApplyAseg reads this field into each real CTRLASEG priority. */
    I(clip,0x1a8)=m->priority;
    unsigned char *channels=P(os_aseg_data(clip),8);
    for(int i=0;i<m->count;i++)if(!os_channels[m->first_channel+i].cane)I(channels+32*i,0)=actor_oid;
    if(!goodclip(clip,root,actor_oid,m,m->priority,1))return 0;
    game_log("Carmelita original Sly combo: source %d loaded as %d; %d mapped channels.\n",
             source_oid,m->private_oid,m->count);
    return clip;
}
