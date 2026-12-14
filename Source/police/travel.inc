/* Use the Sly 3 held stance and the launch from her super jump.
 * Keep the original chase jump as the fallback for mismatched rigs. */
extern H MS bool binoc_owner(void),mm_aim(void),mm_shooting(void);
extern H MS void *travel_find(int);
extern H MS void travel_play(void*,bool,bool,float),travel_voice(void*,float);
#include "highjump.inc"
extern H MS bool travel_hook(void);
extern H unsigned char travel_high;
static void *sampling;
static void *player_pad(void *lo){
 void *d=tri_player_data(lo);
 return d?P(d,0):0;
}
void *travel_actor(void *lo){
 if(!lo||lo!=P(native_pup,0x60)||!world_ptr||!P(native_pup,0x10)||
    U(world_ptr,0)!=U(native_pup,0x6c)||(unsigned)mm_outfit>2||
    I(native_pup,0)!=mm_outfit||native_player(world_ptr)!=lo||
    in_safehouse||!pj_is_class(lo,0x35))return 0;
 void *a=native_actor(lo);
 return a&&P(a,8)==lo?a:0;
}
/* Scoped to the voice call inside PlayPuppetAnim. Set the native
 * pose-only flag before clip events and leave the normal launch audible. */
MS void travel_audio(void *clip,float t){
 if(clip&&clip==sampling){B(native_pup,0x59)=1;return;}
 travel_voice(clip,t);
}
MS void travel_ground(void *clip,bool loop,bool restart,float t){
 void *lo=P(native_pup,0x60);
 if(loop&&!restart&&lo&&P(native_pup,8)&&!in_safehouse){
  void *pad=player_pad(lo);
  if(pad&&(U(pad,0x28)&0x20)){
   void *a=travel_actor(lo);
   int st=a?I(a,0x1410):-1;
   if((st==0||st==1||st==10||st==12)&&tri_playable()&&!mm_aim()&&!mm_shooting()){
    void *leap=jump_clip(false);
    if(!leap)leap=travel_find(13167);
    if(leap){
     if(P(native_pup,0x50)==leap&&P(native_pup,0x48)&&B(native_pup,0x59))return;
     sampling=leap;
     travel_play(leap,false,true,0);
     sampling=0;
     if(P(native_pup,0x48))return;
    }
   }
  }
 }
 travel_play(clip,loop,restart,t);
}
MS void travel_launch(void *clip,bool loop,bool restart,float t){
 if(clip&&travel_high&&t==0.f&&!B(native_pup,0x180)&&travel_actor(P(native_pup,0x60))){
  void *leap=jump_clip(true);
  if(leap){
   void *cur=P(native_pup,0x50);
   bool held=cur&&I(cur,0x40)==HOLD_ID&&B(native_pup,0x59);
   travel_play(leap,false,true,held?6.f/60.f:0.f);
   return;
  }
 }
 void *track=P(native_pup,0x48);
 if(track&&clip&&B(native_pup,0x59)&&travel_high&&t==0.f&&P(native_pup,0x50)==clip){
  float elapsed=F(track,0x20);
  if(elapsed>0.f&&elapsed<=.201f)t=elapsed;
 }
 travel_play(clip,loop,restart,t);
}
/* On the normal walk and run lookup sites, choose the same Sly 3
 * importer shipped in 0.153.7 or the unmodified port's PasegOf.
 * Both paths keep the animation owned by the appropriate world. */
extern H unsigned cv_motion_choice(void);
extern H MS void *travel_sly3(int);
MS void *travel_choice(int oid){
 if((oid==416||oid==13187)&&(unsigned)mm_outfit<=2&&
    I(native_pup,0)==mm_outfit&&!(cv_motion_choice()&(oid==416?1u:2u)))
  return travel_find(oid);
 return travel_sly3(oid);
}
