/* Verified 1470 native contact adaptation for the imported Sly3 motions.
 * The existing root SOE332/id2 remains the physical sensor and native damage
 * source. During a combo only, its geometry is a bounded box around the real
 * target cane316 mesh (+8 units) and its XF is that cane's actual hand-driven
 * XF1. No guard search, distance hit, forced reaction or invented damage.
 * Native ASEG kind15/16 events own the exact activation and cleanup times.
 */
#include "officers.h"
#include "sly_collision_geometry.h"
extern H MS void *sc_near_obj(void *,void *,int);
extern H MS void sc_soe_off(void *,void *),sc_soe_world(void *);

enum {SC_SOE_SIZE=0x148,SC_SURF_SIZE=48};
/* Canonical original geometry is admitted only after an exact comparison.
 * Original plane bytes were produced by the frozen native ReadGeom function,
 * rather than recomputed with different rounding. A fresh returning-world
 * lookup can therefore restore its shape without retaining any old pointers
 * or exhausting a finite snapshot table. Only this live-frame action's opaque
 * identity is retained; it is never dereferenced before a new native lookup.
 */
static struct {void *root,*world,*soe;unsigned serial;int oid;float time;} sc_active;
static unsigned char sc_source_identity[7]; /* original SOE tags8289..8301 */

static bool sc_finite(float x) {union{float f;unsigned u;}v={x};return (v.u&0x7f800000u)!=0x7f800000u;}
static void sc_copy(void *d,const void *s,size_t n) {unsigned char *a=d;const unsigned char *b=s;for(size_t i=0;i<n;i++)a[i]=b[i];}
static bool sc_equal(const void *a,const void *b,size_t n) {const unsigned char *p=a,*q=b;for(size_t i=0;i<n;i++)if(p[i]!=q[i])return false;return true;}
static int sc_cid(void *p) {void *c=p?P(p,8):0;return c?I(c,0):-1;}
static size_t sc_count(void *o,int off,size_t stride) {
    uintptr_t a=(uintptr_t)P(o,off),z=(uintptr_t)P(o,off+8),cap=(uintptr_t)P(o,off+16);
    if(!a||z<a||cap<z||(z-a)%stride||(z-a)>0x40000)return SIZE_MAX;
    return (z-a)/stride;
}
typedef struct {void *root,*cane,*xf,*native_xf,*soe,*positions,*surfaces;} SCResolved;
static bool sc_resolve(void *root,SCResolved *r) {
    void *world=world_ptr;
    if(!root||!world||scene_rebuild||sc_cid(root)!=0x35||I(root,0x40)<=0
       ||sc_near_obj(world,root,I(root,0x40))!=root||sc_count(root,0x110,8)!=139)return false;
    void **rx=P(root,0x110);void *cane=sc_near_obj(world,root,316);
    if(!cane||sc_cid(cane)!=0x30||P(cane,0x10)!=root||sc_count(cane,0x110,8)!=2)return false;
    void **cx=P(cane,0x110);
    if(!rx[36]||!rx[130]||!rx[131]||!cx[0]||!cx[1]
       ||I(rx[131],0xe0)!=6||I(rx[131],0xe4)!=332||P(rx[131],0xd8)!=rx[130]
       ||I(rx[130],0xe0)!=1||I(rx[130],0xe4)!=332||P(rx[130],0xd8)!=rx[2]
       ||I(cx[0],0xe0)!=1||I(cx[0],0xe4)!=316||P(cx[0],0xd8)!=rx[36]
       ||I(cx[1],0xe0)!=6||I(cx[1],0xe4)!=316||P(cx[1],0xd8)!=cx[0])return false;
    /* Twenty entries are serialized, but native PostLoadStepPhys appends
     * Sly's tag199 floor/probe mesh. Admit bounded runtime additions while
     * still finding and validating the unique original attack332 below. */
    size_t count=sc_count(root,0x190,SC_SOE_SIZE);if(count<20||count>64)return false;
    unsigned char *a=P(root,0x190);void *soe=0;
    for(size_t i=0;i<count;i++)if(I(a+i*SC_SOE_SIZE,8)==332) {
        if(soe)return false;
        soe=a+i*SC_SOE_SIZE;
    }
    if(!soe||P(soe,0xd8)!=root||U(soe,0xd0)!=2||*(int16_t*)((char*)soe+0xd4)!=-10
       ||*(int16_t*)((char*)soe+0xd6)!=8||!B(soe,0xc)||B(soe,0xd)
       ||P(soe,0xe8)||sc_count(soe,0x18,12)!=8||sc_count(soe,0x30,SC_SURF_SIZE)!=6
       ||sc_count(soe,0x60,12)!=8||sc_count(soe,0x78,SC_SURF_SIZE)!=6)return false;
    *r=(SCResolved){root,cane,cx[1],rx[131],soe,P(soe,0x18),P(soe,0x30)};
    return true;
}
static bool sc_original(const SCResolved *r) {
    if(P(r->soe,0)!=r->native_xf||F(r->soe,0x10)!=SC_ORIGINAL_RADIUS
       ||!sc_equal(r->positions,sc_original_pos,sizeof(sc_original_pos)))return false;
    for(int i=0;i<6;i++)if(!sc_equal((char*)r->surfaces+i*SC_SURF_SIZE,sc_original_plane[i],16))return false;
    return true;
}
static bool sc_bound(const SCResolved *r) {
    if(P(r->soe,0)!=r->xf||F(r->soe,0x10)!=SC_RADIUS
       ||!sc_equal(r->positions,sc_adapted_pos,sizeof(sc_adapted_pos)))return false;
    for(int i=0;i<6;i++)if(!sc_equal((char*)r->surfaces+i*SC_SURF_SIZE,sc_adapted_plane[i],16))return false;
    return true;
}
static int sc_source_tag(int oid,float at) {
    if(!sc_finite(at)||at<0)return 0;
    if(oid>=8226&&oid<=8230&&!(oid&1))return at>=5.f*(1.f/60.f)&&at<12.f*(1.f/60.f)?8289+(oid-8226):0;
    if(oid>=8232&&oid<=8236&&!(oid&1))return at>=5.f*(1.f/60.f)&&at<15.f*(1.f/60.f)?8295:0;
    if(oid==8238) {
        if(at<7.f*(1.f/60.f)||at>=178.f*(1.f/60.f))return 0;
        return at<50.f*(1.f/60.f)?8301:at<130.f*(1.f/60.f)?8299:8297;
    }
    if(oid==8240||oid==8242) {
        if(at>=7.f*(1.f/60.f)&&at<25.f*(1.f/60.f))return 8301;
        if(at>=25.f*(1.f/60.f)&&at<45.f*(1.f/60.f))return 8299;
        if(at>=45.f*(1.f/60.f)&&at<58.f*(1.f/60.f))return 8297;
        if(oid==8240&&at>=65.f*(1.f/60.f)&&at<78.f*(1.f/60.f))return 8297;
    }
    return 0;
}
static bool sc_attack(int oid) {return oid>=8226&&oid<=8242&&!(oid&1);}

MS bool mv_sly_collision_ready(void *root) {
    SCResolved r;if(!sc_resolve(root,&r))return false;
    return sc_original(&r)||sc_bound(&r);
}
MS void mv_sly_collision_tick(void *root,int source_oid,float source_time) {
    SCResolved r;if(!sc_resolve(root,&r)) {sc_active.root=0;return;}
    if(!sc_attack(source_oid)||!sc_finite(source_time)||source_time<0.f) {
        if(sc_bound(&r)) {
            sc_soe_off(root,r.soe);
            sc_copy(r.positions,sc_original_pos,sizeof(sc_original_pos));
            for(int i=0;i<6;i++)sc_copy((char*)r.surfaces+i*SC_SURF_SIZE,sc_original_plane[i],16);
            P(r.soe,0)=r.native_xf;F(r.soe,0x10)=SC_ORIGINAL_RADIUS;
            I(r.soe,0x138)=-1;sc_soe_world(r.soe);
        }
        sc_active.root=0;
        return;
    }
    if(!sc_bound(&r)) {
        if(!sc_original(&r)) {sc_active.root=0;return;}
        sc_soe_off(root,r.soe);
        sc_copy(r.positions,sc_adapted_pos,sizeof(sc_adapted_pos));
        for(int i=0;i<6;i++)sc_copy((char*)r.surfaces+i*SC_SURF_SIZE,sc_adapted_plane[i],16);
        P(r.soe,0)=r.xf;F(r.soe,0x10)=SC_RADIUS;
        I(r.soe,0x138)=-1;sc_soe_world(r.soe);
    }
    sc_active.root=root;sc_active.world=world_ptr;sc_active.serial=U(world_ptr,0);sc_active.soe=r.soe;
    sc_active.oid=source_oid;sc_active.time=source_time;
}
/* Only an actual sensor-generated332 contact takes a source SOE identity.
 * The caller saves/restores hit->other around the unchanged native acceptor.
 * The native recent-contact cache retains the identity, exactly as if the
 * source's distinct SOE objects had emitted the physical contact. Source
 * tag8297 is deliberately reused at8240's fourth sweep, matching the donor.
 */
MS void mv_sly_collision_contact(OBContact *hit) {
    if(!hit||!sc_active.root||!world_ptr||sc_active.world!=world_ptr||sc_active.serial!=U(world_ptr,0)
       ||hit->sender!=sc_active.root||hit->other!=sc_active.soe||hit->filter!=2)return;
    SCResolved r;if(!sc_resolve(hit->sender,&r)||!sc_bound(&r)||B(r.soe,0xe))return;
    int tag=sc_source_tag(sc_active.oid,sc_active.time);
    if(tag)hit->other=&sc_source_identity[(tag-8289)/2];
}
