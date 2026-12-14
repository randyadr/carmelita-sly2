/* Skateboard gadget for the Sly controller. The deck is one private
 * render object. No player, inventory or mesh pointers are replaced. */
#include "officers.h"
#include "player_jet.h"
#include "lf_native.h"
extern H const unsigned char board_blob[];
extern H MS void *native_factory(void **,const void *,uint64_t,int);
extern H MS void native_alo_delete(void *),native_set_bindings(const void *,const void *);
extern H MS void board_native_accel(void*,const OBVec3*),board_native_feet(void*);
extern H MS OBVec3 *guide_velocity(OBVec3*,void*);
extern H MS unsigned tri_ability_mask(void*,int);
extern H MS OBVector *dress_bindings(void*);
extern H int tri_paused;
typedef struct {unsigned material,nv,ni,vertices,indices;float origin[3];} BoardMesh;
#include "board_data.h"
#include "kh2_board.h"
extern H const unsigned char kh2_blob[];
#include "slide_mode.h"
static unsigned active_board;
static const BoardMesh*parts(void){return active_board?kh2_meshes:meshes;}
typedef struct {uint32_t color;int16_t p[9];uint16_t pad;} SFFace;
typedef struct {LFNativeVec positions;int32_t count;uint8_t slots[4];LFNativeVec weights,edges;} SFSubcel;
static const unsigned char sf_nothrow;
static const SFFace sf_dummy={0x80000000,{0,0,0,1,0,0,0,1,0},0};
static void zero(void*p,size_t n){unsigned char*d=p;for(size_t i=0;i<n;i++)d[i]=0;}
static void copy(void*p,const void*q,size_t n){unsigned char*d=p;const unsigned char*s=q;for(size_t i=0;i<n;i++)d[i]=s[i];}
static bool finite_(float x){union{float f;uint32_t u;}v={x};return(v.u&0x7f800000u)!=0x7f800000u;}
static float sqrt_(float x){float y;__asm__("sqrtss %1,%0":"=x"(y):"x"(x));return y;}
static float clamp(float v,float a,float b){return v<a?a:v>b?b:v;}
static void ident(float*m){for(int i=0;i<16;i++)m[i]=i%5==0?1.f:0.f;}
static void mul(float*r,const float*a,const float*b){float t[16];for(int c=0;c<4;c++)for(int i=0;i<4;i++){float v=0;for(int k=0;k<4;k++)v+=a[k*4+i]*b[c*4+k];t[c*4+i]=v;}copy(r,t,64);}
static void transform(float*r,const float*m,const float*p,bool pos){for(int i=0;i<3;i++)r[i]=(pos?m[12+i]:0)+m[i]*p[0]+m[4+i]*p[1]+m[8+i]*p[2];}
static void cross(float*r,const float*a,const float*b){float t[3]={a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};copy(r,t,12);}
static float norm(float*p){float n=p[0]*p[0]+p[1]*p[1]+p[2]*p[2];if(!(n>1e-10f&&n<1e20f))return 0;n=sqrt_(n);for(int j=0;j<3;j++)p[j]/=n;return n;}
static void vector(LFNativeVec*v,void*p,size_t n){v->begin=p;v->end=v->capacity=p?(unsigned char*)p+n:0;}
static size_t count(const LFNativeVec*v,size_t s){uintptr_t a=(uintptr_t)v->begin,z=(uintptr_t)v->end,c=(uintptr_t)v->capacity;return a&&z>=a&&c>=z&&(z-a)%s==0&&(z-a)/s<16384?(z-a)/s:0;}
static bool allocate(LFNativeVec*v,size_t n,const void*src){if(!n){zero(v,sizeof(*v));return true;}void*p=native_new(n,&sf_nothrow);if(!p)return false;if(src)copy(p,src,n);else zero(p,n);vector(v,p,n);return true;}
static void release(LFNativeVec*v){if(v->begin)native_delete(v->begin,(uintptr_t)v->capacity-(uintptr_t)v->begin);zero(v,sizeof(*v));}
static LFNativeXF* object_xf(void*p){LFNativeVec*v=p?(void*)((char*)p+0x110):0;return v&&count(v,8)?((LFNativeXF**)v->begin)[0]:0;}
static void drop_glob(LFNativeGlob*g){SFSubcel*c=g->subcels.begin;for(size_t i=0;i<count(&g->subcels,sizeof(*c));i++){release(&c[i].positions);release(&c[i].weights);release(&c[i].edges);}release(&g->subcels);release(&g->vertices);release(&g->indices);release(&g->subglobs);release(&g->bones);}
static void glob_base(LFNativeGlob*g){zero(g,sizeof(*g));g->source_group=-1;g->rtck=-1;g->owner=-1;g->draw=1;g->radius=1200;g->mrd=100000;g->spec=-1;g->template_index=-1;ident(g->matrix);}
static void sincos_(float rad,float*s,float*c){
 /* Unchanged CalculateSinCos scalar evaluation from the native engine. */
 const float pi=3.14159274f,half=1.57079637f;float g=(rad+half)*.31830987334251404f;int n=(int)g;if(g<0)n--;
 float x=rad-(float)n*pi;if(n&1)x=-x;float x2=x*x,p=x*x2,y=x;
 y+=p*-.16666656732559204f;p*=x2;y+=p*.0083330255001783371f;p*=x2;y+=p*-.00019807413627859205f;p*=x2;y+=p*.0000026018869903055020f;
 y=clamp(y,-1,1);*s=y;*c=sqrt_(1-y*y);if(n&1)*c=-*c;
}
static LFNativeShader shaders[6];
static LFNativePass passes[6];
static LFNativeTexture textures[6];
static LFNativeBitmap bmp[6],*bp[6];
static LFNativeVec pixels[6];
static struct {
 void *alo,*world;unsigned serial;bool visible,requested;
 LFNativeXF xf[8]; LFNativeBind bind[8]; LFNativeVec inner[8],outer;
} boards[2];
#define prop boards[active_board]

static bool mesh(LFNativeGlob*g,int i){
 const BoardMesh*d=parts()+i;
 const unsigned char*blob=active_board?kh2_blob:board_blob;
 glob_base(g);g->rp=5;g->mesh_flags=1;g->bone_count=1;g->radius=145;g->name=151010+i+active_board*100;
 if(!allocate(&g->bones,sizeof(LFNativeBone),0)||
    !allocate(&g->vertices,d->nv*72,blob+d->vertices)||
    !allocate(&g->indices,d->ni*4,blob+d->indices)||
    !allocate(&g->subglobs,sizeof(LFNativeSubglob),0))return false;
 LFNativeBone*b=g->bones.begin;b->oid=-151010-100*(int)active_board;b->bone=0;
 LFNativeSubglob*s=g->subglobs.begin;s->shader=shaders+d->material;
 s->vertex_count=d->nv;s->index_count=d->ni;
 ident(prop.xf[i].mat);ident(prop.xf[i].world);ident(prop.xf[i].load);
 prop.bind[i].xf=prop.xf+i;ident(prop.bind[i].bind);
 vector(prop.inner+i,prop.bind+i,sizeof(LFNativeBind));
 return true;
}
static bool create(void){
 if(prop.alo)return true;
 for(int i=active_board?5:0;i<(active_board?6:5);i++){
  LFNativeShader*s=shaders+i;LFNativePass*p=passes+i;
  LFNativeTexture*t=textures+i;LFNativeBitmap*b=bmp+i;
  s->id=-151020-i;s->flags=2;s->b6=1;s->b16=2;s->rgba[0]=s->rgba[1]=0xffffffff;
  s->pass_count=s->frame_count=1;
  p->textured=p->blend=1;p->test=0x717eb;p->alpha=0x44;vector(&s->passes,p,sizeof(*p));
  b->id=-151030-i;b->texture_kind=3;b->width=i==5?256:board_textures[i][0];b->height=i==5?128:board_textures[i][1];
  b->tbw=(b->width+63)/64;b->bytes=b->width*b->height*4;
  vector(pixels+i,(void*)(i==5?kh2_blob:board_blob+board_textures[i][2]),b->bytes);b->pixels=pixels+i;
  bp[i]=b;t->id=-151040-i;t->shader=s;vector(&t->bitmaps,bp+i,8);vector(&s->textures,t,sizeof(*t));
 }
 LFNativeVec fresh={0};if(!allocate(&fresh,8*sizeof(LFNativeGlob),0))return false;
 LFNativeGlob*g=fresh.begin;void*p=0;int i=0;
 for(;i<8&&mesh(g+i,i);i++){}
 if(i==8)native_factory(&p,&sf_dummy,1,-151010-100*(int)active_board);
 LFNativeGlobset*gs=p?P(p,0x230):0;
 if(!gs||!object_xf(p)||count(&gs->globs,sizeof(*g))!=1){
  for(int j=0;j<8;j++)drop_glob(g+j);
  release(&fresh);if(p)native_alo_delete(p);return false;
 }
 drop_glob(gs->globs.begin);release(&gs->globs);gs->globs=fresh;gs->flags|=1ull<<32;
 P(gs,0)=p;F(gs,12)=F(gs,16)=F(gs,20)=0;F(gs,24)=240;B(gs,8)=0;
 prop.alo=p;F(p,0x224)=0;B(p,0x92)=0;
 vector(&prop.outer,prop.inner,sizeof(prop.inner));
 return true;
}
/* Retain separate native resources and texture IDs. A scene may still
 * refer to the previous board while the first frame of the next one loads. */
void board_append(void*list){
 for(int i=0;i<2;i++)if(boards[i].alo)native_emplace(list,&boards[i].alo);
}
int board_draw(const void *lo){if(lo)for(int i=0;i<2;i++)if(lo==boards[i].alo)return !slide_mode()&&i==active_board&&boards[i].visible;
 return -1;}
typedef OBVec3 V;
static V v(float x,float y,float z){return (V){x,y,z};}
static V add(V a,V b){return v(a.x+b.x,a.y+b.y,a.z+b.z);}
static V sub(V a,V b){return v(a.x-b.x,a.y-b.y,a.z-b.z);}
static V scale(V a,float k){return v(a.x*k,a.y*k,a.z*k);}
static V mix(V a,V b,float t){return add(a,scale(sub(b,a),t));}
static float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static V perp(V a,V b){return v(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);}
static V unit(V a){float d=dot(a,a);return d>.0001f&&d<1e8f?scale(a,1/sqrt_(d)):v(0,0,0);}
static V col(const float*m,int i){return v(m[4*i],m[4*i+1],m[4*i+2]);}
static void put(float*m,int i,V a){copy(m+4*i,&a,12);}
static float ease(float x){x=clamp(x,0,1);return x*x*(3-2*x);}
static struct {
 void *player,*root,*world;unsigned serial;bool fox,tracking;
 bool mounted,right,carry,air,rail,edge,sq,flipped;
 float takeSpeed,landWait,dropTime,flipTime,catchTime,roll,pitch,tuck,bonus,sidePull,edgeOffset,edgeSign,cruise;
 V line,deckCenter,deckX,deckZ;
 bool down,pending;float sample,stroke,pushUntil;
 V approach;
 bool contact;float height;V normal;
 float phase,last,spin,turn,pose,hop,lead,trail;
 float grasp,armLift,armCast;bool fitted;V palmX,palmY,palmZ,railX,railY,railZ,wrist;
 V prev,forward,side,up,ground,front,rear,railHand,forearm;
} ride;
enum { SLIDE=24,BOARD=25 };
static void hide(void){
 prop.visible=false;if(prop.alo)F(prop.alo,0x224)=0;
 zero(&ride,sizeof(ride));
}
/* PosAloCenter is the middle of the collision volume, not a contact.
 * Sample in the actor update, never from a draw callback. Use Sly's
 * controller boots even when the visible actor wears a different rig.
 * The visible boots will be placed on the grip tape separately. */
static void support(void *lo){
 void *center=P(lo,0x138);if(!center)return;
 const float*m=(const float*)((const char*)center+64);
 V p=col(m,3),f=unit(v(m[0],m[1],0)),side=v(-f.y,f.x,0);
 if(!(dot(p,p)<1e16f&&dot(f,f)>.9f))return;
 LFNativeVec*rig=(void*)((char*)lo+0x110);
 void **xf=rig->begin;
 float expected=ride.contact?ride.height:75.f;
 bool boot=false;
 if(count(rig,8)>20&&xf[14]&&xf[20]&&I(xf[14],0xe4)==18&&I(xf[20],0xe4)==19){
  float a=F(xf[14],0x78),b=F(xf[20],0x78);
  float h=p.z-(a<b?a:b)+5.1f;
  if(h>=-10&&h<=136){expected=h;boot=true;}
 }
 /* A bridge, nearby guard or lower street must not pull the deck off
  * the rider. Restrict the search to a short band around the sole. */
 V q=p;q.z-=expected;
 if(!native_drop(&q,36,-40,false)||!finite_(q.z)||__builtin_fabsf(p.z-q.z-expected)>35.f){
  if(!ride.contact&&boot){ride.height=expected;ride.contact=true;ride.normal=v(0,0,1);}
  return;
 }
 float z=q.z,heights[4];int mask=0;
 for(int i=0;i<4;i++){
  /* The turned KH II model keeps its four original wheel indices.
   * Sort samples rear-to-front and left-to-right for the slope fit. */
  unsigned wheel=active_board?(i^3):i;
  const float*axle=parts()[4+((wheel&1)<<1)+(wheel>>1)].origin;
  V r=add(q,add(scale(f,active_board?axle[0]:((i&1)?38.6f:-38.6f)),scale(side,active_board?axle[1]:((i&2)?15.f:-15.f))));
  if(native_drop(&r,32,-32,false)&&finite_(r.z)&&__builtin_fabsf(r.z-z)<=29.f){
   heights[i]=r.z-z;mask|=1<<i;
  }
 }
 /* Fit a plane only when all four wheels agree. Never tip over an edge
  * because one wheel found a step below the landing. */
 float dx=0,dy=0;
 if(mask==15){
  float a=heights[0],b=heights[1],c=heights[2],d=heights[3];
  float gx=((b-a)+(d-c))/(active_board?188.032f:154.4f);
  float gy=((c-a)+(d-b))/(active_board?60.919f:60.f);
  if(__builtin_fabsf(a+d-b-c)<7.f&&__builtin_fabsf(a+b+c+d)<13.f&&gx*gx+gy*gy<.49f){
   dx=gx;dy=gy;
  }
 }
 ride.normal=unit(sub(v(0,0,1),add(scale(f,dx),scale(side,dy))));
 ride.height=p.z-z;ride.contact=true;
}
/* Native pad bits are shared by controller and keyboard. Sample during the
 * slide update only. Keep one buffered stroke across mount or recovery. */
extern H MS void *tri_player_data(void *);
extern H MS void tri_forget_press(void *,unsigned);
static void push_input(void *lo){
 float now=F(clock_state,0),dt=now-ride.sample;
 ride.sample=now;
 if(!finite_(now)||dt<0||dt>.75f){
  ride.stroke=0;ride.pending=ride.down=false;dt=0;
  if(!finite_(now))return;
 }
 if(tri_paused||native_gadgets()||native_debug_menu()||native_shop()||
    native_cutscene()||native_replay()||in_safehouse)return;
 void *data=tri_player_data(lo),*pad=data?P(data,0):0;
 bool down=pad&&(U(pad,0x28)&0x80);
 if(down){
  if(!ride.down)ride.pending=true;
  tri_forget_press(pad,0x80);
 }
 ride.down=down;
 if(ride.stroke>0){
  ride.stroke+=dt;
  if(ride.stroke>=.60f){
   if(down||ride.pending){ride.stroke-=.60f;ride.pending=false;}
   else ride.stroke=0;
  }
 }
 if(ride.stroke<=0&&ride.phase>=.99f&&(down||ride.pending)){
  ride.stroke=.0001f;ride.pending=false;
 }
}
/* Native slide animation bursts (event 17) can target a shared scene
 * effect. Filter by the originating player before the target lookup.
 * Other actors, gadget-off use and non-slide states keep the native path. */
extern H MS void *board_find(void*,int,bool);
extern H MS void board_emit(void*,int);
static bool skating(void *src){
 if(slide_mode()||!src||!world_ptr||in_safehouse)return false;
 void *a=pj_actor();
 return a&&P(a,8)==src&&I(a,0x1410)==SLIDE&&tri_ability_mask(a,BOARD);
}
MS void *board_burst(void *src,int oid,bool nearest){
 if(!slide_mode()&&world_ptr&&src&&src==native_player(world_ptr)&&skating(src))return 0;
 return board_find(src,oid,nearest);
}
/* Recurring smoke is generated separately by UpdateEmitter. Let the
 * emitter clock, particle ageing and cleanup run normally. Only reject
 * new births owned by this rider. A non-foot socket takes priority. */
static bool rider_stream(void *em){
 if(slide_mode()||!ride.player||!em||ride.world!=world_ptr||!world_ptr||ride.serial!=U(world_ptr,0))return false;
 void *lo=P(em,0);if(!lo)return false;
 void *owner=P(lo,0x10);
 for(int i=0;owner&&i<8;i++,owner=P(owner,0x10)){
  if(owner!=ride.player&&owner!=ride.root)continue;
  if(!skating(ride.player))return false;
  void *socket=P(lo,0x110);
  if(!socket)return true;
  LFNativeVec *rig=(void*)((char*)owner+0x110);size_t n=count(rig,8);
  if(n>512)return false;
  void **x=rig->begin;
  for(size_t j=0;j<n;j++)if(x[j]==socket)
   return j<=2||socket==P(owner,0x138)||(owner==ride.player?(j>=12&&j<=23):(j>=93&&j<=97));
  /* Some streams use an intermediate LO for the socket. */
  return true;
 }
 return false;
}
MS void board_stream(void *em,int n){if(!rider_stream(em))board_emit(em,n);}
MS void board_flash(void *em,int n){if(!rider_stream(em))board_emit(em,n);}
static bool select_board(void){
 unsigned old=active_board;
 active_board=board_choice==DECK_KH2;
 if(!create()){active_board=old;return prop.alo!=0;}
 if(old!=active_board){
  boards[old].visible=false;
  if(boards[old].alo)F(boards[old].alo,0x224)=0;
  prop.requested=false;
 }
 return true;
}
static void bind_board(void){
 if(prop.world!=world_ptr||prop.serial!=ride.serial){
  native_set_bindings(prop.alo,&prop.outer);prop.world=world_ptr;prop.serial=ride.serial;
  prop.requested=false;
 }
 if(!prop.requested){ob_request_scene();prop.requested=true;}
}
static bool start_board(void*actor){
 void*lo=P(actor,8),*root=pj_visible_root(actor);
 if(!root)return false;
 if(ride.world!=world_ptr||ride.serial!=U(world_ptr,0)||ride.player!=lo||ride.root!=root){
  hide();ride.world=world_ptr;ride.serial=U(world_ptr,0);ride.player=lo;
  ride.root=root;ride.fox=root!=lo;ride.sample=ride.last=F(clock_state,0)-.01667f;
 }

 if(!select_board()){hide();return false;}
 bind_board();
 LFNativeVec *rig=(void*)((char*)root+0x110);
 if(ride.fox&&count(rig,8)>=98){
  void *x=((void**)rig->begin)[23];
  ride.right=x&&I(x,0xe4)==4258;
 }
 return true;
}
static void clear_skate(void);
#include "skate.inc"
MS void board_feet(void*actor){
 board_native_feet(actor);
 if(slide_mode())return;
 if(!actor||!world_ptr||I(actor,0x1410)!=SLIDE||actor!=pj_actor()||
    !tri_ability_mask(actor,BOARD))return;
 if(!start_board(actor))return;
 ride.carry=false;
 push_input(ride.player);
 if(!tri_paused){support(ride.player);edge_check(actor);}
}
/* The game's normal slide applies drag and steering before collision
 * integration. Preserve steering. One initial launch, then coast between
 * ground strokes. Never replace velocity or write vertical forces. */
MS void board_accel(void *lo,const V *a){
 if(!slide_mode()&&lo&&lo==ride.player&&ride.world==world_ptr&&world_ptr&&ride.serial==U(world_ptr,0)
    &&ride.phase>.54f&&a&&!tri_paused&&!native_gadgets()&&P(lo,0x138)){
  void*actor=pj_actor();
  if(actor&&P(actor,8)==lo&&I(actor,0x1410)==SLIDE&&tri_ability_mask(actor,BOARD)){
   V f=col((float*)((char*)P(lo,0x138)+64),0),vel;
   f.z=0;f=unit(f);guide_velocity(&vel,lo);
   float speed=dot(f,vel);
   /* Controlled mount, then a bell-shaped force only while the rear
    * shoe is on the road. The taper limits added speed, never downhill
    * momentum. The original slide owns drag, steering and impacts. */
   float push=clamp((770-speed)*1.6f,0,610)*ease((ride.phase-.54f)*5)*(1-ease((ride.phase-.85f)/.15f));
   float t=clamp((ride.stroke-.17f)/.24f,0,1);
   push+=4*t*(1-t)*clamp((1120-speed)*5.f,0,1240);
   float elapsed=F(clock_state,0)-ride.catchTime;
   if(ride.bonus>0&&elapsed>=0&&elapsed<.24f)
    push+=ride.bonus*clamp((1210-speed)*4,0,680)*(1-ease(elapsed/.24f));
   if(ride.edge)push+=clamp((980-speed)*1.8f,0,740);
   if(!(push>0)&&!ride.edge){board_native_accel(lo,a);return;}
   V acc=add(*a,scale(f,push));
   if(ride.edge)acc=add(acc,scale(v(-f.y,f.x,0),ride.sidePull));
   float d=acc.x*acc.x+acc.y*acc.y;
   if(d>4500.f*4500.f){float k=4500.f/sqrt_(d);acc.x*=k;acc.y*=k;}
   if(finite_(acc.x)&&finite_(acc.y)){board_native_accel(lo,&acc);return;}
  }
 }
 board_native_accel(lo,a);
}
static V local(float x,float y,float z){
 return add(scale(ride.forward,x),add(scale(ride.side,y),scale(ride.up,z)));
}
static V position(void *xf){return col((float*)((char*)xf+64),3);}
#include "skate_pose.inc"
static void publish(const float *base,float alpha){
 LFNativeXF*x=object_xf(prop.alo);if(!x){hide();return;}
 copy(x->mat,base,64);copy(x->world,base,64);
 float s,c;sincos_(ride.spin,&s,&c);
 for(int i=0;i<8;i++){
  float*m=prop.xf[i].world;copy(m,base,64);
  if(i>=4){
   V f=col(base,0),up=col(base,2);
   transform(m+12,base,parts()[i].origin,true);
   put(m,0,sub(scale(f,c),scale(up,s)));
   put(m,2,add(scale(f,s),scale(up,c)));
  }
  copy(prop.xf[i].mat,m,64);
 }
 F(prop.alo,0x224)=alpha;B(prop.alo,0x92)=0;prop.visible=alpha>.001f;
}
/* Called by serial scene preparation, once per rendered frame.
 * Holding, laying down and stepping aboard share one reversible timeline.
 * Advance by game time so pause and repeated draw queries do not move it. */
static void clear_skate(void){
 if(ride.player||prop.visible)hide();
}
void board_tick(void){
 if(slide_mode()){clear_skate();return;}
 if(!ride.player)return;
 if(!world_ptr||ride.world!=world_ptr||ride.serial!=U(world_ptr,0)||in_safehouse||
    native_player(world_ptr)!=ride.player){hide();return;}
 void*actor=pj_actor();
 if(!actor||pj_visible_root(actor)!=ride.root||!P(ride.player,0x138)){hide();return;}
 LFNativeVec*rig=(void*)((char*)ride.root+0x110);size_t n=count(rig,8);
 if(n<(ride.fox?98u:70u)||n>512){hide();return;}
 if(active_board!=(board_choice==DECK_KH2)&&!native_debug_menu()){
  if(!select_board()){hide();return;}
  bind_board();
 }
 void**xf=rig->begin;
 void *hand=xf[ride.right?23:ride.fox?37:29],*front=xf[ride.fox?94:20],*rear=xf[ride.fox?97:14];
 if(!hand||!front||!rear){hide();return;}
 float now=F(clock_state,0),dt=now-ride.last;ride.last=now;
 if(!(dt>=0&&dt<.75f)){hide();return;}
 if(tri_paused||native_gadgets())dt=0;
 int state=I(actor,0x1410);
 bool touchdown=skate_walk(state)&&(ride.air||ride.rail)&&ride.phase>.9f;
 bool flying=(ride.air&&state==SK_AIR)||touchdown,grind=ride.rail&&is_rope(actor);
 ride.mounted=state==SLIDE;
 bool carried=ride.carry&&ride.right&&skate_walk(state);
 bool on=(state==SLIDE||flying||grind)&&tri_ability_mask(actor,BOARD);
 if(ride.right&&(mm_aim()||mm_shooting())){hide();return;}
 if(flying||grind||ride.edge){ride.stroke=0;ride.pending=false;}
 if(!on){ride.down=ride.pending=false;ride.stroke=0;}
 if(!on&&state!=0&&state!=1&&state!=2&&state!=12&&state!=SLIDE){hide();return;}
 if(dt>0)ride.phase=clamp(ride.phase+dt*(on?1.78f:state==2?-4.7f:-2.10f),0,1);
 if(ride.phase<=0&&!on&&!carried){hide();return;}
 float t=ride.phase;
 float*m=(float*)((char*)P(ride.player,0x138)+64);
 V p=col(m,3),f=unit(col(m,0)),u=unit(col(m,2)),y=unit(perp(u,f));
 if(!(dot(p,p)<1e16f&&u.z>.28f&&dot(y,y)>.9f)){hide();return;}
 u=perp(f,y);
 if(flying||grind){
  p.z-=ride.contact?ride.height:75;
  u=v(0,0,1);
  if(grind){
   f=ride.line;y=unit(perp(u,f));u=unit(perp(f,y));p=sub(p,scale(u,5));
  }else{f=unit(v(f.x,f.y,0));y=perp(u,f);}
 }else if(ride.contact){
  p.z-=ride.height;
  u=ride.normal;
  V flat=unit(v(f.x,f.y,0));
  if(dot(flat,flat)<.9f||!(u.z>.8f)){hide();return;}
  f=unit(v(flat.x,flat.y,-dot(flat,u)/u.z));y=unit(perp(u,f));
 }
 V step=sub(p,ride.prev);float ds=dot(f,step);
 if(ride.tracking&&dt>0&&dot(step,step)<22500.f){
  float yaw=dot(ride.forward,y)/dt;
  ride.turn+=(clamp(yaw*.18f,-1,1)-ride.turn)*clamp(dt*9,0,1);
  /* DS / r about each truck's transverse axis. Do not keep spinning at
   * rest, while held, on teleports, or after a paused camera move. */
  if(!flying&&!grind&&!ride.edge)ride.spin+=ds/(active_board?7.387f:6.2775f)*ease((t-.48f)/.16f);
  if(ride.spin>3.141593f||ride.spin< -3.141593f)
   ride.spin-=(int)(ride.spin/6.2831853f+(ride.spin<0?-.5f:.5f))*6.2831853f;
 }
 ride.tracking=true;ride.prev=ride.ground=p;ride.forward=f;ride.up=u;ride.side=y;
 ride.front=position(front);ride.rear=position(rear);
 V grip=position(hand);
 if(!(dot(sub(grip,p),sub(grip,p))<360.f*360.f&&
      dot(sub(ride.front,p),sub(ride.front,p))<300.f*300.f&&
      dot(sub(ride.rear,p),sub(ride.rear,p))<300.f*300.f)){hide();return;}
 float drop=ease((t-.26f)/.39f);
 ride.lead=ease((t-.51f)/.30f);ride.trail=ease((t-.65f)/.35f);
 ride.pose=ease((t-.35f)/.65f);ride.hop=4*ride.pose*(1-ride.pose);
 float age=now-ride.dropTime;
 float flip=flying&&ride.flipped?clamp((now-ride.flipTime)/.36f,0,1):0;
 ride.roll=6.2831853f*ease(flip);
 /* Pop from the tail, then draw the back truck up under the rider.
  * Settle the pitch before a normal touchdown, including short hops. */
 ride.tuck=flying&&!touchdown?ease((age-.035f)/.225f)*(1-ease((age-.40f)/.33f)):0;
 ride.pitch=flying&&!touchdown?.49f*ease(age/.115f)*(1-ease((age-.115f)/.205f))
  -.065f*ease((age-.32f)/.13f)*(1-ease((age-.48f)/.19f)):0;
 float s,c;sincos_((1-drop)*(ride.right?.10f:1.37f)+ride.pitch,&s,&c);
 V nose=add(scale(f,c),scale(u,s)),top=sub(scale(u,c),scale(f,s));
 /* Keep the axles square to the floor. Lean the rider through turns. */
 V width=y;
 ride.deckX=nose;ride.deckZ=top;
 if(ride.right||flying){
  float rs,rc;sincos_(ride.roll-(ride.right?(1-drop)*1.57079633f:0),&rs,&rc);
  width=sub(scale(y,rc),scale(top,-rs));top=perp(nose,width);
 }
 /* Grab the free-side rail, keeping the trucks outside the wrist.
  * Clear the ground throughout the downstroke, then set all wheels down. */
 /* Start with a raised forearm. Extend the hand ahead of the hip to
  * release the rail. On dismount, reverse the reach into a catch.
  * Carmelita carries the rail at her right hip. */
 float liftHand=ease(t/.145f)*(1-ease((t-.18f)/.17f));
 float cast=ease((t-.105f)/.235f)*(1-ease((t-.34f)/.39f));
 float balance=ride.pose*ride.turn;
 ride.railHand=local(8*liftHand+15*cast,4*liftHand+6*cast+3*ride.pose,
                     10*liftHand-17*cast+5*balance);
 ride.forearm=add(scale(ride.railHand,.55f),local(-4*liftHand,3*cast,0));
 if(ride.right){
  V elbow=local(-3*liftHand,-3*cast,0);
  float horizontal=dot(sub(grip,p),y);
  float clearSide=clamp(horizontal+58,0,24);
  ride.railHand=local(7*liftHand+16*cast,-clearSide*(1-drop)-7*cast-4*ride.pose,
                     10*liftHand-15*cast-4*balance);
  ride.forearm=add(scale(ride.railHand,.53f),elbow);
 }
 if(grind||ride.edge)ride.railHand=add(ride.railHand,local(0,ride.right?-12:12,10+8*ride.turn));
 grip=add(grip,ride.railHand);
 V held=sub(grip,add(scale(nose,5),add(scale(width,-18),scale(top,18))));
 ride.grasp=0;ride.fitted=false;
 if(ride.right&&drop<1){
  /* The rim is 19 units from the centre line. Lower the rail into
   * the palm, between the long fingers and the opposing thumb. */
  held=add(grip,add(scale(width,31.0f),scale(top,-20.5f)));
  if(xf[25]&&xf[27]&&xf[29]&&I(xf[25],0xe4)==12969&&I(xf[27],0xe4)==7173&&I(xf[29],0xe4)==7175){
   V a=position(xf[25]),b=position(xf[27]),w=position(hand);
   V y0=sub(mix(a,b,.5f),w),x0=sub(b,a);
   V py=unit(y0),pz=unit(perp(x0,py)),px=unit(perp(py,pz));
   if(dot(y0,y0)>64&&dot(y0,y0)<2401&&dot(px,px)>.9f&&dot(x0,x0)<625){
    ride.wrist=w;ride.palmX=px;ride.palmY=py;ride.palmZ=pz;
    ride.railX=nose;ride.railY=width;ride.railZ=top;
    ride.grasp=1-ease((t-.19f)/.155f);
    Limb l;
    if(carry_fit(&l,xf,w,liftHand,cast,ride.grasp)){
     ride.armLift=liftHand;ride.armCast=cast;ride.fitted=true;
     /* After the deck turns, the narrow grip is on the positive X side. */
     V handle=active_board?add(scale(nose,-19),add(scale(width,38.f),scale(top,-11.3f))):
       add(scale(width,38.5f),scale(top,-11.7f));
     held=mix(held,add(l.end.dst,handle),ride.grasp);
    }
   }
  }
 }
 V center=mix(held,p,drop);center=add(center,local(28*drop*(1-drop),(ride.right?-96:92)*drop*(1-drop),0));
 float lift=dot(sub(center,p),u),clear=48*s;
 /* With the deck in hand the wrist sets its height. Before the first
  * ride there is no sampled floor and p is still the actor center. */
 if(lift<clear&&(!ride.right||drop>0))center=add(center,scale(u,clear-lift));
 if(flying){
  /* Rotate through the deck, not through the ground under the wheels. */
  center=add(center,add(scale(u,22*ride.tuck+4*clamp(s,0,1)),scale(sub(ride.deckZ,top),18)));
 }
 if(ride.edge&&on)center=add(center,local(0,ride.edgeOffset,0));
 ride.deckCenter=add(center,scale(sub(top,ride.deckZ),18));
 float base[16];ident(base);put(base,0,nose);put(base,1,width);put(base,2,top);put(base,3,center);
 publish(base,ride.right&&(carried||on)?1.f:ease(t/.11f));
}
/* Map the glove into the carrying frame in the render palette only.
 * The thumb stays inside the deck, the two fingers hook around its
 * outside rail. Rotate each distal joint around its own knuckle. */
static V glove_axis(V d,float sn,float cs){
 float x=dot(d,ride.palmX),y=dot(d,ride.palmY),z=dot(d,ride.palmZ);
 return add(scale(ride.railX,x),add(scale(ride.railY,cs*y-sn*z),scale(ride.railZ,sn*y+cs*z)));
}
static void glove(float*q,void**xf,void*x){
 int k=0;
 for(int j=24;j<=29;j++)if(xf[j]==x)k=j;
 bool thumb=k>=28;float sn,cs;
 sincos_(k?(thumb?-.75f:.86f):-.21f,&sn,&cs);
 V old=k?position(xf[k|1]):ride.wrist;
 V target=ride.wrist;
 if(k){
  V d=sub(old,ride.wrist);
  if(!(dot(d,d)<2500))return;
  target=add(target,add(scale(ride.railX,clamp(dot(d,ride.palmX),-11,11)),
    add(scale(ride.railY,thumb?16:21),scale(ride.railZ,thumb?7:-3))));
 }
 for(int i=0;i<4;i++){
  V a=col(q,i);
  V b=i==3?add(target,glove_axis(sub(a,old),sn,cs)):glove_axis(a,sn,cs);
  put(q,i,mix(a,b,ride.grasp));
 }
}
/* Per-joint deltas are applied to the fresh draw palette, after the dress
 * solver. Gameplay feet, muzzle position and collision stay in game space. */
void board_pose(void*root,void*scene){
 if(slide_mode()||!prop.visible||!scene||!root||ride.root!=root||!world_ptr||
   ride.world!=world_ptr||ride.serial!=U(world_ptr,0)||(ride.phase<=0&&!ride.carry))return;
 LFNativeGlobset*gs=P(root,0x230);if(!gs)return;
 LFNativeVec*skin=(void*)((char*)scene+0x78),*bind=(void*)dress_bindings(root);
 size_t n=count(&gs->globs,400);
 if(!n||n>2048||count(skin,24)<n||!bind||count(bind,24)<n)return;
 LFNativeVec*rig=(void*)((char*)root+0x110);void**xf=rig->begin;
 bool fox=ride.fox;if(count(rig,8)<(fox?98u:70u))return;
 float w=ride.pose,bank=ride.turn*w;
 V body=local(2*w,7*bank,15*w+16*ride.hop);
 /* Lift the trailing shoe over the outer rail, swing it forward,
  * sweep back on the road, then lift and plant. Keep the front boot
  * locked. Weight, the free arm and the knee follow the same beat. */
 float t=ride.stroke;
 float out=ease(t/.11f)*(1-ease((t-.48f)/.12f));
 float drive=ease((t-.17f)/.24f),contact=ease((t-.11f)/.06f)*(1-ease((t-.41f)/.07f));
 float reach=out*((fox?46.f:38.f)-(fox?61.f:56.f)*drive);
 float lift=10.f*4*out*(1-out)-19.f*contact;
 body=add(body,local(6*out,4*out,-9*out-4*contact));
 float leave=F(clock_state,0)-ride.catchTime;
 float settle=ride.catchTime>0&&leave>=0&&leave<.22f?4*(leave/.22f)*(1-leave/.22f):0;
 float liftFeet=4*ease(ride.roll/6.2831853f)*(1-ease(ride.roll/6.2831853f));
 body=add(body,local(4*ride.tuck,ride.edge?ride.edgeSign*4:0,5*ride.tuck-12*settle-(ride.rail||ride.edge?6:0)));
 Stance stance;zero(&stance,sizeof(stance));
 if(fox&&ride.phase>=.999f&&!ride.carry&&(ride.rail||ride.edge||ride.air||ride.mounted))
  skate_stance(&stance,xf,&body,out,reach,lift,contact,liftFeet,settle);
 else if(fox&&ride.fitted&&carry_fit(&stance.arm[0],xf,ride.wrist,ride.armLift,ride.armCast,ride.grasp))
  hold_rail(&stance,xf);
 V boots[2];
 for(int side=0;side<2;side++){
  float a=side?ride.trail:ride.lead;
  V shoe=side?ride.rear:ride.front;
  float h=(fox?31.5f:24.1f)+4*a*(1-a)*(side?22:16);
  V dest=add(ride.ground,local((side?-1:1)*(fox?29:26)+(fox?-3:3),side?-4:4,h));
  if(ride.air||ride.rail||ride.edge){
   float x=(side?-1:1)*(fox?29:26)+(fox?-3:3);
   dest=add(ride.deckCenter,add(scale(ride.deckX,x),add(scale(ride.side,side?-4:4),scale(ride.deckZ,h+28*liftFeet))));
  }
  if(side)dest=add(dest,local(reach,-29*out,lift));
  boots[side]=mix(scale(body,.46f),sub(dest,shoe),a);
 }
 for(size_t j=0;j<n;j++){
  LFNativeVec*b=(LFNativeVec*)bind->begin+j,*s=(LFNativeVec*)skin->begin+j;
  size_t bones=count(b,72);if(!bones||bones>256||count(s,64)!=bones)continue;
  for(size_t i=0;i<bones;i++){
   void*x=((LFNativeBind*)b->begin)[i].xf;if(!x)continue;
   V shift=body;
   int hand=ride.right?23:fox?37:29,elbow=ride.right?19:fox?33:69;
   bool palm=x==xf[hand]||x==xf[hand-1];
   if(!fox)for(int j=26;j<=33;j++)palm|=x==xf[j];
   if(fox)for(int j=hand+1;j<=(ride.right?29:40);j++)palm|=x==xf[j];
   if(palm)shift=add(add(body,ride.railHand),local(-.34f*reach,7*out,4*out));
   else if(x==xf[elbow]||(fox&&(x==xf[elbow+1]||x==xf[elbow+2])))shift=add(add(body,ride.forearm),local(-.18f*reach,4*out,2*out));
   for(int k=0;k<2;k++){
    int foot=fox?(k?97:94):(k?14:20),knee=fox?(k?90:92):(k?56:58);
    if(x==xf[foot]||x==xf[foot-1]||(!fox&&(x==xf[foot-2]||x==xf[foot+1]||x==xf[foot+2]||x==xf[foot+3]))||
       (fox&&k&&x==xf[95])){shift=boots[k];break;}
    if(x==xf[knee]){shift=add(mix(body,boots[k],.50f),local(7*w+(k?6*out:4*out),k?-6*w:6*w,k?4*out:0));break;}
    if(x==xf[knee-1]){shift=mix(body,boots[k],.15f);break;}
   }
   float*q=(float*)s->begin+i*16;
   if(fox&&posed_skin(&stance,xf,x,q,body))continue;
   if(palm&&ride.grasp>0)glove(q,xf,x);
   put(q,3,add(col(q,3),shift));
  }
 }
}

/* Projected light under a shot. RenderPass routes shader kind 3 to
 * DrawProjVolume. Mask only the instance's projection, never its shared
 * material, billboard, ribbon, or ordinary character shadow. */
extern H MS void *shot_owner(const void*);
extern H LFNativeVec shot_list;
extern H unsigned shot_serial;
static bool floor_panel(const LFNativeGlob*g){
 size_t n=count(&g->vertices,sizeof(LFNativeVertex));
 if(n<4||n>6)return false;
 LFNativeVertex*v0=g->vertices.begin;
 float lo[3],hi[3];
 for(int j=0;j<3;j++)lo[j]=hi[j]=v0->pos[j];
 for(size_t i=0;i<n;i++)for(int j=0;j<3;j++){
  float a=v0[i].pos[j];if(!finite_(a))return false;
  if(a<lo[j])lo[j]=a;
  if(a>hi[j])hi[j]=a;
 }
 float x=hi[0]-lo[0],y=hi[1]-lo[1];
 return x>=24&&y>=24&&x<2*y&&y<2*x&&hi[2]-lo[2]<1.f;
}
void shot_scene(void *root,void *scene){
 if(!root||!scene||!world_ptr||U(world_ptr,0)!=shot_serial||!P(native_pup,0x60)||
    shot_list.begin==shot_list.end)return;
 LFNativeGlobset *gs=P(scene,0x18);
 if(!gs||P(root,0x230)!=gs)return;
 LFNativeVec *mask=(void*)((char*)scene+0x60);
 size_t n=count(&gs->globs,sizeof(LFNativeGlob));
 if(!n||n>256||count(mask,1)!=n)return;
 void *lo=root;
 for(int depth=0;depth<6&&lo;depth++){
  if(shot_owner(lo)){
   LFNativeGlob*globs=gs->globs.begin;
   for(size_t i=0;i<n;i++){
    LFNativeGlob*g=globs+i;
    size_t b=count(&g->subglobs,sizeof(LFNativeSubglob));
    if(!b||b>64||!B(mask->begin,i))continue;
    LFNativeSubglob*parts=g->subglobs.begin;
    bool projected=true;
    for(size_t j=0;j<b;j++){
     LFNativeShader*mat=parts[j].shader;
     if(!mat){projected=false;break;}
     if(mat->kind==3)continue;
     unsigned col=mat->rgba[0],r=col&255,green=(col>>8)&255,blue=(col>>16)&255;
     if(mat->textures.begin==mat->textures.end&&green>r+18&&blue>r+22&&floor_panel(g))continue;
     projected=false;break;
    }
    if(projected)B(mask->begin,i)=0;
   }
   return;
  }
  lo=P(lo,0x10);
 }
}

#include "hook_grip.inc"
#include "glide_pose.inc"
#include "wire_stride.inc"
void swing_pose(void *root,void *scene){
 if(!root||!scene||root!=P(native_pup,0x10))return;
 void *a=travel_actor(P(native_pup,0x60));
 if(!a)return;
 int st=I(a,0x1410);
 bool line=is_rope(a),glide=st==2&&((unsigned)(I(a,0xf4)-19)<2||(I(a,0xf4)==4&&folding()));
 if(!line)stride.actor=0;
 if(!line&&!glide&&!hanging(a)&&st!=3&&st!=22&&!(st==2&&P(a,0x13c8)&&I(a,0xf4)!=19&&I(a,0xf4)!=20&&travel_hook()))return;
 LFNativeVec *rig=(void*)((char*)root+0x110);
 if(count(rig,8)<98)return;
 void **xf=rig->begin;
 if(!xf[15]||!xf[18]||!xf[21]||!xf[23]||!xf[25]||!xf[27]||!xf[29]||I(xf[23],0xe4)!=4258)return;
 Stance pose;zero(&pose,sizeof(pose));
 if(glide){if(!straps(&pose,xf,a))return;}
 else if(hanging(a)){if(!lip_pose(&pose,xf,root,a))return;}
 else if(!line&&!attach_arm(&pose,xf,a))return;
 LFNativeVec *skins=(void*)((char*)scene+0x78),*bind=(void*)dress_bindings(root);
 if(!bind)return;
 size_t n=count(bind,24);
 if(!n||n>2048||count(skins,24)<n)return;
 if(line&&!wire_pose(&pose,xf,root,a))return;
 if(line)line_rigid(scene,&pose,xf);
 for(size_t i=0;i<n;i++){
  LFNativeVec *b=(LFNativeVec*)bind->begin+i,*s=(LFNativeVec*)skins->begin+i;
  size_t m=count(b,72);
  if(!m||m>128||m!=count(s,64))continue;
  for(size_t j=0;j<m;j++){
   void *x=P(b->begin,72*j);
   /* Carry secondary Tango panels with the shins after the dress pass. */
   if((line||hanging(a))&&m==10&&P(b->begin,0)==xf[5]&&P(b->begin,144)==xf[92]&&P(b->begin,432)==xf[90]){
    if(j==3||j==4)x=xf[92];
    if(j==7||j==8)x=xf[90];
   }
   if(x)posed_skin(&pose,xf,x,(float*)s->begin+16*j,v(0,0,0));
  }
 }
}

/* Mark the ballroom body's textured draws. A negative value leaves the
 * wardrobe and cloth branches off. Do not edit the shared texture. */
extern H MS float *tango_original(float*,void*,int,const LFNativeGlob*,const LFNativeSubglob*);
MS float *tango_material(float *out,void *root,int id,const LFNativeGlob *group,const LFNativeSubglob *sub){
 tango_original(out,root,id,group,sub);
 if(root&&root==P(native_pup,16)&&I(native_pup,0)==2&&group&&group->name==8610&&
    group->owner==2&&group->meshk==0&&out[2]==0)out[2]=-1;
 return out;
}
