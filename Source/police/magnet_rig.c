/* Standing Bentley + original Sly3 fishing gestures.
 * Native owned ASEGs contain only chest/head/arm FK channels. Target hips,
 * gait, jump/fall and both native leg IK pairs remain under game control.
 * Source arm IK was baked against the actual target fixed transform chains;
 * no original wheelchair/root/leg record or scalar IK channel is imported.
 */
#include <stdint.h>
#include <stddef.h>
#include "magnet_rig.h"
#define MS __attribute__((ms_abi))
#define H __attribute__((visibility("hidden")))
#define P(p,o) (*(void**)((unsigned char*)(p)+(o)))
#define I(p,o) (*(int32_t*)((unsigned char*)(p)+(o)))
#define U(p,o) (*(uint32_t*)((unsigned char*)(p)+(o)))
#define F(p,o) (*(float*)((unsigned char*)(p)+(o)))
#include "magnet_anim_metadata.h"
#include "magnet_rig_sig.h"
#include "magnet_mount.h"
#include "magnet_rig_rest.h"
extern H void *world_ptr;
extern H const unsigned char mg84_blob[],mg84_blob_end[];
/* Existing audited native import entry points from original_sly.ld. */
extern H MS void *os_near_obj(void*,void*,int);
extern H MS void *os_new_obj(int,void*,void*,int,int);
extern H MS void *os_aseg_data(void*);
extern H MS void os_bis_ctor(void*),os_bis_open(void*,int,const void*),os_bis_dtor(void*);
extern H MS void os_load_aseg(void*,void*,void*);
extern H MS int game_log(const char*,...);

static int finitef(float f) {union{float f;uint32_t u;}v={f};return(v.u&0x7f800000u)!=0x7f800000u;}
static int classid(void *p) {void*c=p?P(p,8):0;return c?I(c,0):-1;}
static const struct MGClip *meta(int oid) {
    for(int i=0;i<MG_CLIP_COUNT;i++)if(mg_clips[i].source==oid)return mg_clips+i;
    return 0;
}
static int goodrig(void *root) {
    if(!root||I(root,0x40)<=0||classid(root)!=55)return 0;
    void **a=P(root,0x110),**z=P(root,0x118),**cap=P(root,0x120);
    uintptr_t lo=(uintptr_t)a,hi=(uintptr_t)z,limit=(uintptr_t)cap;
    if(!lo||hi<lo||limit<hi||(hi-lo)%sizeof(void*)||(hi-lo)/sizeof(void*)<MG_TARGET_XFS
       ||(hi-lo)/sizeof(void*)>512)return 0;
    for(int i=0;i<MG_TARGET_XFS;i++) {
        void*x=a[i];int parent=mg_rig_sig[i].parent;
        if(!x||I(x,0xe0)!=mg_rig_sig[i].kind||I(x,0xe4)!=mg_rig_sig[i].tag
           ||P(x,0xd8)!=(parent<0?0:a[parent]))return 0;
    }
    for(int i=0;i<3;i++)if(P(root,0x128+8*i)!=a[mg_root_refs[i]])return 0;
    /* The fixed pre-rotations are part of the conversion proof. A modified
     * rig with identical tags but different bases must not play these clips. */
    for(unsigned i=0;i<sizeof(mg_rest_checks)/sizeof(mg_rest_checks[0]);i++) {
        const float *m=(const float*)((unsigned char*)a[mg_rest_checks[i].sub]+0x80);
        for(int j=0;j<16;j++) {
            float d=m[j]-mg_rest_checks[i].mat[j];
            if(!finitef(m[j])||d<-.0001f||d>.0001f)return 0;
        }
    }
    unsigned char *pairs=P(root,0x140),*end=P(root,0x148);
    if(!pairs||!end||(uintptr_t)end<(uintptr_t)pairs||(uintptr_t)end-(uintptr_t)pairs!=2*0xe8)return 0;
    unsigned seen=0;
    for(int i=0;i<2;i++)for(int j=0;j<2;j++) {
        void*q=pairs+0xe8*i;
        if(P(q,0)==a[mg_leg_pairs[j].target]&&P(q,8)==a[mg_leg_pairs[j].upper]
           &&P(q,16)==a[mg_leg_pairs[j].lower]&&P(q,24)==a[mg_leg_pairs[j].end]
           &&P(a[mg_leg_pairs[j].upper],0x140)==q)seen|=1u<<j;
    }
    return seen==3;
}
MS int mg84_rig_ready(void *root) {
    void*w=world_ptr;
    return w&&goodrig(root)&&os_near_obj(w,root,I(root,0x40))==root;
}
MS float mg84_clip_rate(int source_oid) {return meta(source_oid)?4.f:0.f;}

static int goodclip(void *clip,void *root,int actor_oid,const struct MGClip*m,int loaded) {
    if(!clip||classid(clip)!=0x6d||I(clip,0x40)!=m->private_oid
       ||P(clip,0x10)!=root||P(clip,0x60)||I(clip,0x1a8)!=(loaded?m->priority:0)
       ||I(clip,0x1ac)||F(clip,0x1b0)!=(loaded?4.f:1.f))return 0;
    unsigned char*d=os_aseg_data(clip);
    if(!d||d!=(unsigned char*)clip+0x110||U(d,0)!=m->duration_bits)return 0;
    unsigned char*a=P(d,8),*z=P(d,16);
    if(!a||!z||(uintptr_t)z<(uintptr_t)a||(uintptr_t)z-(uintptr_t)a!=(size_t)m->count*32)return 0;
    for(int i=0;i<m->count;i++) {
        unsigned char*c=a+32*i;int k=m->first_channel+i;
        if(I(c,0)!=actor_oid||I(c,4)!=mg_channels[k].sub||I(c,8)||I(c,12)
           ||!P(c,16)||P(c,24))return 0;
        if(I(c,4)<25||I(c,4)>=MG_TARGET_XFS)return 0;
    }
    if(P(d,32)!=P(d,40))return 0;
    int k=m->first_event;
    for(int list=0;list<3;list++) {
        unsigned char*ev=P(d,56+24*list),*evend=P(d,64+24*list);int count=m->event_count[list];
        if(!count){if(ev!=evend)return 0;continue;}
        if(!ev||!evend||(uintptr_t)evend<(uintptr_t)ev||(uintptr_t)evend-(uintptr_t)ev!=(size_t)count*60)return 0;
        for(int i=0;i<count;i++,ev+=60,k++) {
            if(I(ev,4)!=mg_events[k].kind||F(ev,0)!=mg_events[k].frame*(1.f/60.f)
               ||I(ev,8)!=mg_events[k].n)return 0;
            for(int off=12;off<60;off+=4)if(U(ev,off))return 0;
        }
    }
    return 1;
}
MS void *mg84_clip(void *root,int source_oid) {
    const struct MGClip*m=meta(source_oid);void*w=world_ptr;
    if(!m||!mg84_rig_ready(root))return 0;
    int actor_oid=I(root,0x40);void*clip=os_near_obj(w,root,m->private_oid);
    if(clip)return goodclip(clip,root,actor_oid,m,1)?clip:0;
    size_t total=(size_t)(mg84_blob_end-mg84_blob);
    if(m->size<32||m->size>65536||m->offset>total||m->size>total-m->offset)return 0;
    clip=os_new_obj(0x6d,w,root,m->private_oid,-1);if(!clip)return 0;
    _Alignas(16) unsigned char bis[64];
    os_bis_ctor(bis);os_bis_open(bis,(int)m->size,mg84_blob+m->offset);
    os_load_aseg(os_aseg_data(clip),clip,bis);
    size_t consumed=*(size_t*)(bis+0x18);os_bis_dtor(bis);
    /* Partially loaded rejected assets remain owned by the native world and
     * are never applied, manually deleted, or repeatedly registered. */
    if(consumed!=m->size||!goodclip(clip,root,8,m,0))return 0;
    I(clip,0x1a8)=m->priority;F(clip,0x1b0)=4.f;
    unsigned char*channels=P(os_aseg_data(clip),8);
    for(int i=0;i<m->count;i++)I(channels+32*i,0)=actor_oid;
    if(!goodclip(clip,root,actor_oid,m,1))return 0;
    game_log("Carmelita standing Bentley magnet: original %d loaded as %d, 23 upper-body channels, native legs retained.\n",source_oid,m->private_oid);
    return clip;
}
bool mg_rig_mount(void *root,float out[16]) {
    if(!out||!mg84_rig_ready(root))return false;
    void**xf=P(root,0x110);const float*w=(const float*)((unsigned char*)xf[36]+0x40);
    for(int j=0;j<16;j++)if(!finitef(w[j]))return false;
    /* Same current world matrix used by the native skinned hand, including
     * native gait/turn/jump. No skinning bind inverse belongs in this mount. */
    for(int c=0;c<4;c++)for(int r=0;r<4;r++) {
        float v=0.f;for(int k=0;k<4;k++)v+=w[k*4+r]*mg_hand_mount[c*4+k];
        if(!finitef(v))return false;
        out[c*4+r]=v;
    }
    return true;
}
