/* Native Sly3 shake541, mapped to the verified Sly2 Murray skeleton.
 * The engine constructs and owns every ASEG and decoded track. No copied
 * C++ vector ownership, borrowed track objects, external world pointers or
 * cached actor/clip pointer survive across calls. */
#include <stdint.h>
#include <stddef.h>
#include "original_moves.h"
#define MS __attribute__((ms_abi))
#define H __attribute__((visibility("hidden")))
#define P(p,o) (*(void**)((unsigned char*)(p)+(o)))
#define I(p,o) (*(int32_t*)((unsigned char*)(p)+(o)))
#define F(p,o) (*(float*)((unsigned char*)(p)+(o)))
#define B(p,o) (*(unsigned char*)((unsigned char*)(p)+(o)))
#include "original_moves_rig.h"
#include "original_moves_channels.h"
#define OID 505541
#define NX 145
#define NC 75
extern H void *world_ptr;
extern H const unsigned char mv_murray_blob[],mv_murray_blob_end[];
extern H MS void *om_near_obj(void*,void*,int);
extern H MS void *om_new_obj(int,void*,void*,int,int);
extern H MS void *om_aseg_data(void*);
extern H MS void om_bis_ctor(void*),om_bis_open(void*,int,const void*),om_bis_dtor(void*);
extern H MS void om_load_aseg(void*,void*,void*);
extern H MS int game_log(const char*,...);

static int classid(void *p) {void*c=p?P(p,8):0;return c?I(c,0):-1;}
static int goodrig(void *root) {
    if(!root||I(root,0x40)<=0||classid(root)!=0x36)return 0;
    void **a=P(root,0x110),**z=P(root,0x118);
    if(!a||!z||(uintptr_t)z<(uintptr_t)a||z-a<NX||z-a>512)return 0;
    for(int i=0;i<NX;i++) {
        void*x=a[i];int parent=mv_murray_sig[i].parent;
        if(!x||I(x,0xe0)!=mv_murray_sig[i].kind||I(x,0xe4)!=mv_murray_sig[i].tag
           ||P(x,0xd8)!=(parent<0?0:a[parent]))return 0;
    }
    if(P(root,0x128)!=a[1]||P(root,0x130)!=a[2]||P(root,0x138)!=a[3])return 0;
    unsigned char *pairs=P(root,0x140),*end=P(root,0x148);
    if(!pairs||!end||end-pairs!=2*0xe8)return 0;
    int left=0,right=0;
    for(int i=0;i<2;i++) {
        void*q=pairs+0xe8*i;
        if(P(q,0)==a[33]&&P(q,8)==a[50]&&P(q,16)==a[51]&&P(q,24)==a[51]
            &&P(a[50],0x140)==q)left=1;
        if(P(q,0)==a[36]&&P(q,8)==a[52]&&P(q,16)==a[53]&&P(q,24)==a[53]
            &&P(a[52],0x140)==q)right=1;
    }
    return left&&right;
}
static int goodclip(void *clip,void *root,int actor_oid) {
    if(!clip||classid(clip)!=0x6d||I(clip,0x40)!=OID||P(clip,0x10)!=root||P(clip,0x60))return 0;
    unsigned char*d=om_aseg_data(clip);
    if(!d||d!=(unsigned char*)clip+0x110||F(d,0)!=.75f)return 0;
    unsigned char*a=P(d,8),*z=P(d,16);
    if(!a||!z||z-a!=NC*32)return 0;
    for(int i=0;i<NC;i++) {
        unsigned char*c=a+32*i;
        if(I(c,0)!=actor_oid||I(c,4)!=mv_murray_channels[i].sub||I(c,8)!=0
           ||I(c,12)!=mv_murray_channels[i].scalar)return 0;
        if(I(c,12)) {if(P(c,16)||!P(c,24))return 0;}
        else if(!P(c,16)||P(c,24))return 0;
    }
    for(int off=32;off<=104;off+=24)
        if(off!=80&&P(d,off)!=P(d,off+8))return 0;
    unsigned char *ev=P(d,80),*evend=P(d,88);
    if(!ev||!evend||evend-ev!=60||F(ev,0)!=35.0f*(1.0f/60.0f)||I(ev,4)!=6)return 0;
    /* Native RetractAsega only; no foreign message/sound/script arguments. */
    for(int off=8;off<60;off+=4)if(I(ev,off))return 0;
    return 1;
}
MS void *mv_original_murray_shake(void *root) {
    void *world=world_ptr;
    if(!world||!goodrig(root))return 0;
    /* Root membership excludes a character from a different retained world. */
    int actor_oid=I(root,0x40);
    if(om_near_obj(world,root,actor_oid)!=root)return 0;
    void *clip=om_near_obj(world,root,OID);
    if(clip)return goodclip(clip,root,actor_oid)?clip:0;
    size_t cb=(size_t)(mv_murray_blob_end-mv_murray_blob);
    if(cb<32||cb>65536)return 0;
    clip=om_new_obj(0x6d,world,root,OID,-1);
    if(!clip)return 0;
    _Alignas(16) unsigned char bis[64];
    om_bis_ctor(bis);om_bis_open(bis,(int)cb,mv_murray_blob);
    om_load_aseg(om_aseg_data(clip),clip,bis);
    size_t consumed=*(size_t*)(bis+0x18);
    om_bis_dtor(bis);
    /* A rejected object is still owned by this world's native lists. It is
     * never applied, repeatedly reloaded or manually freed while registered. */
    if(consumed!=cb||!goodclip(clip,root,9))return 0;
    /* The donor names the verified target as OID9. Bind only the freshly
     * loaded, validated, independently owned channel records to this actor.
     * This also supports a namespace that gives the same Murray rig a new OID. */
    unsigned char *channels=P(om_aseg_data(clip),8);
    for(int i=0;i<NC;i++)I(channels+32*i,0)=actor_oid;
    if(!goodclip(clip,root,actor_oid))return 0;
    game_log("Carmelita original Murray shake: imported Sly3 ASEG 541 as %d; 75 mapped channels.\n",OID);
    return clip;
}
