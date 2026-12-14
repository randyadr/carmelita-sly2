#include "rope_tracks.h"
static MRot product(MRot *a,const MRot *b){
 MRot r;for(int j=0;j<3;j++)r.col[j]=apply_rot(a,b->col[j]);return r;
}
static bool xf_basis(MRot *r,void *x){return x&&basis(r,(const unsigned char*)x+64);}
static bool rope_rotation(void *ctx,int n,MRot *mapped){
 void *rig=0,*actor=live_actor(&rig);
 if(!actor||!ctx||!P(ctx,0)||P(P(ctx,0),0)!=rig||I(actor,0x1410)!=7||
   (unsigned)(I(actor,0x3d8)-3)>1u||!B(mm_hybrid_pose,0x14)||
   P(mm_hybrid_pose,0)!=rig||P(mm_hybrid_pose,8)!=P(actor,8)||mm_aim()||mm_shooting())return false;
 int j,tag;const MRot *offset;
 switch(n){
 case 5:j=54;tag=3852;offset=&offset5;break;
 case 15:j=63;tag=4251;offset=&offset15;break;
 case 44:j=75;tag=320;offset=&offset44;break;
 case 94:j=20;tag=19;offset=&offset94;break;
 case 97:j=14;tag=18;offset=&offset97;break;
 default:return false;
 }
 void *s=P(actor,8);void **xf=P(s,0x110);
 uintptr_t bytes=(uintptr_t)P(s,0x118)-(uintptr_t)xf;
 if(!xf||bytes%8||bytes<8u*(j+1)||bytes>512*8||!xf[j]||
   I(xf[j],0xe0)!=6||I(xf[j],0xe4)!=tag)return false;
 MRot live;
 if(!xf_basis(&live,xf[j]))return false;
 *mapped=product(&live,offset);
 /* Retain heading and some balance lean. Limit donor pitch/roll for
  * the taller rig on a tightrope. Opposite bind X for pelvis and chest.
  * Rebuild orthogonal axes so no shear reaches the descendants. */
 if(I(actor,0x3d8)==3&&(n==5||n==15||n==44)&&!classic_rope(cv_motion_choice())){
  float sign=n==5?-1.f:1.f;
  MV3 x=mapped->col[0],z=mapped->col[2];
  if(sign*x.z>-.2f){
   if(use_live_balance()){
    float amount=n==44?.51f:n==5?.59f:.66f;
    x=add(mul(x,amount),(MV3){0,0,(1-amount)*sign});
   }else x=add(mul(x,.43f),(MV3){0,0,.57f*sign});
   if(normalize(&x)){
    MV3 y=cross(z,x);
    if(normalize(&y))*mapped=(MRot){{x,y,cross(x,y)}};
   }
  }
 }
 return true;
}
H MS void mm_rope_body(void *ctx,int n,const MRot *rot,const MV3 *point){
 MRot mapped;
 /* Root position and rope height remain owned by the game. The rest
  * offsets express Sly's world rotations in Carmelita's joint axes. */
 if((n==5||n==15||n==44)&&rope_rotation(ctx,n,&mapped))rot=&mapped;
 mm_set_bone(ctx,n,rot,point);
}
static bool leg_points(int n,MV3 *hip,MV3 *knee,MV3 *ankle){
 const unsigned char *leg=mm_hybrid_pose+(n==91?0x330:0x470);
 if(I(leg,0x70)!=n||I(leg,0x74)!=n+1||I(leg,0x78)!=(n==91?94:97)||
    !P(leg,0)||!P(leg,8)||!P(leg,16))return false;
 *hip=joint(P(leg,0));*knee=joint(P(leg,8));
 /* Sly's end record is the shin plus an offset, not the origin of
  * his foot control. The latter sits ahead of his ankle. */
 mm_sly_end(ankle,leg);
 return vec_ok(*hip)&&vec_ok(*knee)&&vec_ok(*ankle);
}
static bool sly_leg(MSolve *out,const MV3 *start,const MV3 *goal,int n,float thigh,float shin){
 MV3 a,b,c;
 if(!leg_points(n,&a,&b,&c))return false;
 MV3 u=sub(b,a),v=sub(c,b);
 if(!segment(&u)||!segment(&v))return false;
 MV3 knee=add(*start,mul(u,thigh)),end=add(knee,mul(v,shin));
 /* Keep the swing free. Only blend a low boot onto the existing
  * contact when the native goal is nearby and physically reachable. */
 MV3 h,k,f;
 if(leg_points(180-n,&h,&k,&f)){
  float plant=1.f-(c.z-f.z)/10.f;
  plant=plant<0?0:plant>1?1:plant;
  MV3 error=sub(*goal,end);
  float fade=1.f-dot(error,error)/((thigh+shin)*(thigh+shin)*.16f);
  if(fade>0&&plant>0){
   float w=plant*plant*(3-2*plant)*fade*fade*(3-2*fade);
   MV3 fixed=add(end,mul(error,w)),d=sub(fixed,*start);
   float distance=root(dot(d,d));
   if(distance>absf(thigh-shin)+.01f&&distance<thigh+shin-.01f){
    MV3 axis=mul(d,1.f/distance);
    MV3 plane=sub(u,mul(axis,dot(u,axis)));
    if(normalize(&plane)){
     float along=(distance*distance+thigh*thigh-shin*shin)/(2*distance);
     float square=thigh*thigh-along*along;
     if(square>0){knee=add(*start,add(mul(axis,along),mul(plane,root(square))));end=fixed;}
    }
   }
  }
 }
 out->elbow=knee;out->end=end;out->valid=true;
 return true;
}

/* Read the current source rig, including the local shin endpoint.
 * Only pass copied positions to the draw pass. */
H bool mm_wire_sample(void *rig,void *player,void *dst){
 if(!B(mm_hybrid_pose,0x14)||P(mm_hybrid_pose,0)!=rig||
    P(mm_hybrid_pose,8)!=player||P(mm_pup,0x60)!=player||
    !mm_world||U(mm_world,0)!=U(mm_pup,0x6c))return false;
 MV3 a,b,*foot=dst;
 return leg_points(91,&a,&b,foot)&&leg_points(89,&a,&b,foot+1);
}
