/* Converted Sly 3 player channels. Only the kept world owns these
 * clips. Use the same load scope as the original walk/run importer. */
#include "highjump.h"
extern H const unsigned char jump_data[];
extern H MS void *os_near_obj(void*,void*,int),*os_new_obj(int,void*,void*,int,int),*os_aseg_data(void*);
extern H MS void os_bis_ctor(void*),os_bis_open(void*,int,const void*),os_bis_dtor(void*);
extern H MS void os_load_aseg(void*,void*,void*),native_recovery(void*,float);
enum { HOLD_ID=509812, LEAP_ID=509696 };
static bool jump_rig(void *root){
 if(!root||I(root,0x40)!=12712||!P(root,8)||I(P(root,8),0)!=0x3f)return false;
 void **xf=P(root,0x110);
 if(!xf||(uintptr_t)P(root,0x118)-(uintptr_t)xf<98*8||
    (uintptr_t)P(root,0x118)-(uintptr_t)xf>512*8)return false;
 return xf[23]&&I(xf[23],0xe4)==4258&&xf[95]&&I(xf[95],0xe4)==16&&
   xf[93]&&I(xf[93],0xe4)==17&&xf[3]&&I(xf[3],0xe4)==11;
}
static bool jumping(void){
 void *clip=P(native_pup,0x50);
 return clip&&I(clip,0x40)==LEAP_ID&&P(clip,16)==P(native_pup,16)&&P(native_pup,0x48);
}
static void *jump_clip(bool leap){
 void *kept=P(native_pup,8),*root=P(native_pup,16),*live=world_ptr;
 if(!live||!kept||kept==live||!jump_rig(root))return 0;
 int oid=leap?LEAP_ID:HOLD_ID;
 void *clip=os_near_obj(kept,root,oid);
 if(!clip){
  world_ptr=kept;
  clip=os_new_obj(0x6d,kept,root,oid,-1);
  if(clip){
   _Alignas(16) unsigned char stream[64];
   unsigned size=leap?LEAP_BYTES:HOLD_BYTES;
   os_bis_ctor(stream);os_bis_open(stream,size,jump_data+(leap?HOLD_BYTES:0));
   os_load_aseg(os_aseg_data(clip),clip,stream);
   size_t used=*(size_t*)(stream+24);os_bis_dtor(stream);
   if(used!=size)clip=0;
  }
  world_ptr=live;
 }
 if(!clip||!P(clip,8)||I(P(clip,8),0)!=0x6d||P(clip,16)!=root||I(clip,0x40)!=oid)return 0;
 void *d=os_aseg_data(clip);
 if(!d||F(d,0)!=(leap?1.5f:.5f)||!P(d,8)||
   (uintptr_t)P(d,16)-(uintptr_t)P(d,8)!=JUMP_CHANNELS*32)return 0;
 return clip;
}
MS void travel_descent(void *clip,bool loop,bool restart,float t){
 /* Let 696 play its own turn and descent. Normal jumps still use
  * the port's held dive. */
 if(!jumping())travel_play(clip,loop,restart,t);
}
MS void travel_touchdown(void *clip,bool loop,bool restart,float t){
 if(jumping()){
  void *leap=P(native_pup,0x50);
  travel_play(leap,false,true,75.f/60.f);
 }else travel_play(clip,loop,restart,t);
}
MS void travel_recovery(void *root,float left){
 if(root!=P(native_pup,16)||!jumping())native_recovery(root,left);
}
