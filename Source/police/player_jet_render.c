/* Native tag-589 Hover Pack, copied into a private render-only ALO.
 * All mutable geometry is owned by that ALO. Native material/SAA pointers are
 * borrowed only while their Bentley donor world remains loaded. Neither the
 * original Bentley model nor the player's treasure attachment is changed. */
#include "player_jet.h"
#include "../hair/renderer_audit/lf_native.h"
extern H MS void *pj_bentley(void);
extern H MS void *native_factory(void **,const void *,uint64_t,int);
extern H MS void native_alo_delete(void *);
extern H MS bool mm_is_hybrid(const void *);
extern H MS bool pj_is_class(const void *,int);
extern H MS void *pj_part_aseg(void *,unsigned);
extern H MS void pj_sound_event(void *,void *);
extern H MS float pj_emitter_float(void *,bool,int);
extern H MS bool pj_emit(void *,int,const void *,const void *,const float *,const float *);
extern H MS void *pj_mat_lo(void *,void *);
extern H MS LFNativeXF *pj_find_xf(void *,int);
extern H unsigned char pj_emitters[];

typedef struct {LFNativeVec positions;int32_t count;uint8_t slots[4];LFNativeVec weights,edges;} PJSubcel;
typedef struct {uint32_t color;int16_t p[9];uint16_t pad;} PJFace;
_Static_assert(sizeof(PJSubcel)==80&&sizeof(PJFace)==24,"native clone records");
static const PJFace dummy={0x80000000,{0,0,0,1,0,0,0,1,0},0};
static const unsigned char nothrow_tag;
typedef struct {float x,y,z;} V;
static struct {void *alo,*world,*donor;uint32_t serial;bool visible;V contact;float mount[16];unsigned failure;} pj_pack;
static struct {uint64_t owner[16];void *actor;float last;unsigned state;} pj_sound;
static void z(void *p,size_t n){unsigned char *q=p;for(size_t i=0;i<n;i++)q[i]=0;}
static void cp(void *p,const void *s,size_t n){unsigned char *q=p;const unsigned char *r=s;for(size_t i=0;i<n;i++)q[i]=r[i];}
static size_t len(const LFNativeVec *v,size_t stride,size_t max){uintptr_t a=(uintptr_t)v->begin,b=(uintptr_t)v->end,c=(uintptr_t)v->capacity;if(!a)return b||c?SIZE_MAX:0;if(b<a||c<b||(b-a)%stride||(b-a)/stride>max)return SIZE_MAX;return (b-a)/stride;}
static void vec(LFNativeVec *v,void *p,size_t n){v->begin=p;v->end=v->capacity=p?(unsigned char*)p+n:0;}
static bool copyvec(LFNativeVec *v,const LFNativeVec *s,size_t stride,size_t max){size_t n=len(s,stride,max);z(v,sizeof(*v));if(n==SIZE_MAX)return false;if(!n)return true;void *p=native_new(n*stride,&nothrow_tag);if(!p)return false;cp(p,s->begin,n*stride);vec(v,p,n*stride);return true;}
static void release(LFNativeVec *v){if(v->begin)native_delete(v->begin,(uintptr_t)v->capacity-(uintptr_t)v->begin);z(v,sizeof(*v));}
static void drop(LFNativeGlob *g){PJSubcel *c=g->subcels.begin;size_t n=len(&g->subcels,sizeof(*c),1024);if(n!=SIZE_MAX)for(size_t i=0;i<n;i++){release(&c[i].positions);release(&c[i].weights);release(&c[i].edges);}release(&g->subcels);release(&g->bones);release(&g->vertices);release(&g->indices);release(&g->subglobs);}
static V v(float x,float y,float z_){return (V){x,y,z_};}
static V add(V a,V b){return v(a.x+b.x,a.y+b.y,a.z+b.z);}
static V sub(V a,V b){return v(a.x-b.x,a.y-b.y,a.z-b.z);}
static V scale(V a,float k){return v(a.x*k,a.y*k,a.z*k);}
static float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static V cross(V a,V b){return v(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);}
static bool finv(V a){float d=dot(a,a);return d>=0&&d<1e14f;}
static bool norm(V *a){float d=dot(*a,*a);if(!(d>.00001f&&d<1e8f))return false;float s;__asm__("sqrtss %1,%0":"=x"(s):"x"(d));*a=scale(*a,1.f/s);return true;}
static V col(const float *m,int k){return v(m[4*k],m[4*k+1],m[4*k+2]);}
static V point(const float *m,V p){return add(col(m,3),add(add(scale(col(m,0),p.x),scale(col(m,1),p.y)),scale(col(m,2),p.z)));}
static bool frame(V *f,V *s,V *up){if(!norm(up))return false;*f=sub(*f,scale(*up,dot(*f,*up)));if(!norm(f))return false;*s=cross(*up,*f);return norm(s);}
static LFNativeXF *xf(void *root,unsigned i){if(!root)return 0;LFNativeVec *a=(void*)((unsigned char*)root+0x110);size_t n=len(a,sizeof(void*),1024);return n!=SIZE_MAX&&i<n?((LFNativeXF**)a->begin)[i]:0;}
static LFNativeXF *rootxf(void *root){LFNativeXF *p=xf(root,2);return p?p:xf(root,0);}

/* Preserve the exact central-face fit from the former v0.38 pj_pack. Its
 * geometry, texture and cell outlines are original native assets. */
static bool contact(const LFNativeGlob *g,V *out){
 size_t n=len(&g->vertices,sizeof(LFNativeVertex),16000);if(n==SIZE_MAX||n<12||g->meshk!=0)return false;
 const LFNativeVertex *p=g->vertices.begin;V lo=v(1e6f,1e6f,1e6f),hi=v(-1e6f,-1e6f,-1e6f);
 for(size_t i=0;i<n;i++){V q=v(p[i].pos[0],p[i].pos[1],p[i].pos[2]);if(!finv(q)||dot(q,q)>250000.f)return false;if(q.x<lo.x)lo.x=q.x;if(q.y<lo.y)lo.y=q.y;if(q.z<lo.z)lo.z=q.z;if(q.x>hi.x)hi.x=q.x;if(q.y>hi.y)hi.y=q.y;if(q.z>hi.z)hi.z=q.z;}
 float w=hi.y-lo.y,h=hi.z-lo.z,d=hi.x-lo.x,cy=(hi.y+lo.y)*.5f;if(!(w>12&&w<250&&h>8&&h<200&&d>5&&d<220))return false;
 float face=-1e6f,zlo=1e6f,zhi=-1e6f;unsigned used=0;
 for(size_t i=0;i<n;i++){const float *q=p[i].pos;if(q[1]<cy-w*.18f||q[1]>cy+w*.18f)continue;if(q[0]>face)face=q[0];used++;}if(used<3)return false;
 for(size_t i=0;i<n;i++){const float *q=p[i].pos;if(q[1]<cy-w*.18f||q[1]>cy+w*.18f||q[0]<face-6)continue;if(q[2]<zlo)zlo=q[2];if(q[2]>zhi)zhi=q[2];}if(!(zhi>=zlo))return false;
 *out=v(face,cy,(zlo+zhi)*.5f);if(g->has_matrix)*out=point(g->matrix,*out);return finv(*out);
}
static bool clone(LFNativeGlob *g,const LFNativeGlob *s){
 /* This attachment is rigid. Do not silently strip skinning or unrelated
  * renderer features if a future donor changes the original pj_pack asset. */
 if(s->meshk<0||s->meshk>1||len(&s->bones,sizeof(LFNativeBone),128)!=0||s->warp[0]||len(&s->subfx,1,65536)!=0)return false;
 *g=*s;z(&g->bones,sizeof(g->bones));z(&g->vertices,sizeof(g->vertices));z(&g->indices,sizeof(g->indices));z(&g->subglobs,sizeof(g->subglobs));z(&g->subcels,sizeof(g->subcels));z(&g->subfx,sizeof(g->subfx));z(g->warp,sizeof(g->warp));z(g->index_table,sizeof(g->index_table));
 g->source_group=-1;g->bone_count=0;g->owner=-1;g->draw=1;g->hidden=0;g->group_flags&=~0x800u;g->template_index=-1;g->gpu=0;g->history=0;g->radius=300;g->mrd=100000;
 if(!copyvec(&g->vertices,&s->vertices,sizeof(LFNativeVertex),16000)||!copyvec(&g->indices,&s->indices,4,96000)||!copyvec(&g->subglobs,&s->subglobs,sizeof(LFNativeSubglob),512))return false;
 size_t nv=len(&g->vertices,72,16000),ni=len(&g->indices,4,96000),ns=len(&g->subglobs,56,512);uint32_t *ix=g->indices.begin;for(size_t i=0;i<ni;i++)if(ix[i]>=nv)return false;
 LFNativeSubglob *d=g->subglobs.begin;for(size_t i=0;i<ns;i++){d[i].gpu=0;if(d[i].first_vertex>nv||d[i].vertex_count>nv-d[i].first_vertex||d[i].first_index>ni||d[i].index_count>ni-d[i].first_index)return false;}
 size_t nc=len(&s->subcels,sizeof(PJSubcel),1024);if(nc==SIZE_MAX)return false;
 if(nc){void *p=native_new(nc*sizeof(PJSubcel),&nothrow_tag);if(!p)return false;z(p,nc*sizeof(PJSubcel));vec(&g->subcels,p,nc*sizeof(PJSubcel));PJSubcel *dst=p;const PJSubcel *src=s->subcels.begin;for(size_t i=0;i<nc;i++){dst[i].count=src[i].count;cp(dst[i].slots,src[i].slots,4);if(!copyvec(&dst[i].positions,&src[i].positions,12,32000)||!copyvec(&dst[i].weights,&src[i].weights,1,128000)||!copyvec(&dst[i].edges,&src[i].edges,1,128000))return false;}}
 return true;
}
static bool relative_owner(void *donor,const LFNativeGlob *source,LFNativeGlob *dest){
 LFNativeXF *base=xf(donor,20),*owner=source->owner>=0?pj_find_xf(donor,source->owner):xf(donor,0);if(!base||!owner)return false;
 V a=col(base->world,0),b=col(base->world,1),c=col(base->world,2);float det=dot(a,cross(b,c));if(!(det*det>.000001f&&det*det<1e6f))return false;V inv[3]={scale(cross(b,c),1.f/det),scale(cross(c,a),1.f/det),scale(cross(a,b),1.f/det)};
 for(int j=0;j<4;j++){
  V q=col(owner->world,j);
  if(source->has_matrix){V p=col(source->matrix,j);q=add(add(scale(col(owner->world,0),p.x),scale(col(owner->world,1),p.y)),scale(col(owner->world,2),p.z));if(j==3)q=add(q,col(owner->world,3));}
  if(j==3)q=sub(q,col(base->world,3));if(!finv(q))return false;
  for(int k=0;k<3;k++)dest->matrix[4*j+k]=dot(inv[k],q);dest->matrix[4*j+3]=j==3?1:0;
 }
 dest->has_matrix=1;return true;
}
static void stop_audio(void){if(pj_sound.state==1){unsigned char event[60]={0};I(event,4)=1;I(event,8)=-1;P(pj_sound.owner,0x10)=0;P(pj_sound.owner,0x18)=0;pj_sound_event(pj_sound.owner,event);}z(&pj_sound,sizeof(pj_sound));}
static void reset(void){stop_audio();if(pj_pack.alo)native_alo_delete(pj_pack.alo);z(&pj_pack,sizeof(pj_pack));}
static bool world_ok(void){return world_ptr&&pj_pack.world==world_ptr&&pj_pack.serial==U(world_ptr,0);}
bool pj_model_ready(void){
 if(!world_ptr){reset();return false;}if(pj_pack.world&&(pj_pack.world!=world_ptr||pj_pack.serial!=U(world_ptr,0)))reset();
 if(pj_pack.alo)return true;
 void *actor=pj_bentley(),*donor=actor?P(actor,8):0;LFNativeGlobset *gs=donor?P(donor,0x230):0;
 if(!gs||!xf(donor,20))return false;
 size_t n=len(&gs->globs,sizeof(LFNativeGlob),2048);if(n==SIZE_MAX||!n)return false;const LFNativeGlob *a=gs->globs.begin;unsigned count=0;V fit={0};bool have_contact=false;
 for(size_t i=0;i<n;i++)if(a[i].name==589){if(++count>12)return false;if(a[i].template_index>=0&&(unsigned)a[i].template_index>=n)return false;}
 if(!count)return false;
 LFNativeVec fresh={0};void *p=native_new(count*sizeof(LFNativeGlob),&nothrow_tag);if(!p)return false;z(p,count*sizeof(LFNativeGlob));vec(&fresh,p,count*sizeof(LFNativeGlob));LFNativeGlob *b=p;bool ok=true;unsigned j=0;
 for(size_t i=0;i<n;i++)if(a[i].name==589){const LFNativeGlob *s=a+i,*geo=s;if(s->template_index>=0)geo=a+s->template_index;if(!clone(b+j,geo)||!relative_owner(donor,s,b+j)){ok=false;break;}if(!have_contact&&contact(b+j,&fit))have_contact=true;j++;}if(!have_contact)ok=false;
 void *alo=0;if(ok)native_factory(&alo,&dummy,1,-147800);LFNativeGlobset *dst=alo?P(alo,0x230):0;
 if(!dst||!xf(alo,0)||len(&dst->globs,sizeof(LFNativeGlob),2)!=1){for(unsigned k=0;k<count;k++)drop(b+k);release(&fresh);if(alo)native_alo_delete(alo);if(!pj_pack.failure){game_log("Carmelita jetpack 1478: native tag-589 rigid pack could not be cloned.\n");pj_pack.failure=1;}return false;}
 drop(dst->globs.begin);release(&dst->globs);dst->globs=fresh;dst->flags|=1ull<<32;P(dst,0)=alo;F(dst,12)=F(dst,16)=0;F(dst,20)=20;F(dst,24)=300;B(dst,8)=0;F(alo,0x224)=0;B(alo,0x92)=0;
 pj_pack.alo=alo;pj_pack.world=world_ptr;pj_pack.serial=U(world_ptr,0);pj_pack.donor=donor;pj_pack.contact=fit;
 scene_rebuild=1; /* One insertion request for this new, persistent ALO. */
 game_log("Carmelita jetpack 1478: copied %u native tag-589 groups (original materials and outlines).\n",count);return true;
}
static bool mount(void *actor,float *m){
 void *source=P(actor,8),*visible=pj_visible_root(actor);if(!visible)return false;LFNativeXF *sr=rootxf(source);if(!sr)return false;
 V f=col(sr->world,0),s=col(sr->world,1),up=col(sr->world,2),anchor=col(sr->world,3);float back=.5f,height=19.5f;
 if(!frame(&f,&s,&up)||!finv(anchor))return false;
 if(mm_is_hybrid(source)){
  LFNativeXF *hip=xf(visible,5),*chest=xf(visible,15);if(!hip||!chest)return false;V h=col(hip->world,3),c=col(chest->world,3),spine=sub(c,h);float l2=dot(spine,spine);if(!(l2>36&&l2<40000))return false;
  /* Preserve the side axis when the airborne spine leans forward.
   * Projecting the source forward onto a nearly parallel spine can flip
   * the pack onto the front of the body. */
  up=spine;if(!norm(&up))return false;
  V projected=sub(s,scale(up,dot(s,up)));
  if(dot(projected,projected)>.04f){s=projected;if(!norm(&s))return false;f=cross(s,up);if(!norm(&f))return false;}
  else if(!frame(&f,&s,&up))return false;
  float length;__asm__("sqrtss %1,%0":"=x"(length):"x"(l2));anchor=add(h,scale(spine,.65f));back=-.35f*length;height=0;
 }else{
  LFNativeXF *chest=xf(source,63);if(chest){V cf=col(chest->world,2),cs=scale(col(chest->world,0),-1),cu=scale(col(chest->world,1),-1),c=col(chest->world,3),d=sub(c,anchor);float l2=dot(d,d);if(finv(c)&&l2>100&&l2<180.f*180.f&&frame(&cf,&cs,&cu)){f=cf;s=cs;up=cu;anchor=c;back=-8.5f;height=-37.5f;}}
 }
 V socket=add(add(anchor,scale(f,back)),scale(up,height));V t=sub(socket,scale(add(add(scale(f,pj_pack.contact.x),scale(s,pj_pack.contact.y)),scale(up,pj_pack.contact.z)),.85f));if(!finv(t))return false;
 z(m,64);V b[3]={f,s,up};for(int i=0;i<3;i++){m[4*i]=.85f*b[i].x;m[4*i+1]=.85f*b[i].y;m[4*i+2]=.85f*b[i].z;}m[12]=t.x;m[13]=t.y;m[14]=t.z;m[15]=1;return true;
}
static const void *sound_record(void *seg){
 const void *found=0;int id=0;void *seen[12]={0};
 for(int depth=0;seg&&depth<12;depth++){
  for(int j=0;j<depth;j++)if(seen[j]==seg)return 0;seen[depth]=seg;
  bool any=false;
  for(int list=0;list<3;list++){const LFNativeVec *events=(const void*)((const unsigned char*)seg+0x148+24*list);size_t n=len(events,60,512);if(n==SIZE_MAX)return 0;if(n)any=true;
   for(size_t i=0;i<n;i++){const unsigned char *e=(const unsigned char*)events->begin+i*60;if(I(e,4)!=0||I(e,8)<=0||!(F(e,0x20)>0&&F(e,0x20)<=4)||!(F(e,0x18)>=-24&&F(e,0x18)<=24))continue;
    if(!found){found=e;id=I(e,8);}else if(I(e,8)!=id)return 0;
   }
  }
  if(any)return found;seg=P(seg,0x60);
 }
 return found;
}
static bool descendant(void *lo,void *parent){for(int i=0;lo&&i<64;i++,lo=P(lo,0x10))if(lo==parent)return i>0;return false;}
static void effects(void *actor,bool flying){
 if(!flying){if(pj_sound.state)stop_audio();return;}
 if(pj_sound.state&&pj_sound.actor!=actor)stop_audio();
 if(!pj_sound.state){
  pj_sound.last=-1.f;
  void *seg=pj_part_aseg(pj_pack.donor,0x488);const void *record=seg?sound_record(seg):0;pj_sound.actor=actor;
  if(record){unsigned char event[60];cp(event,record,60);I(event,0xc)=-1;P(pj_sound.owner,0x10)=seg;P(pj_sound.owner,0x18)=pj_pack.alo;F(pj_sound.owner,0x4c)=1;pj_sound.state=1;pj_sound_event(pj_sound.owner,event);game_log("Carmelita jetpack 1478: native Bentley hover sound %d.\n",I(event,8));}
  else{pj_sound.state=2;game_log("Carmelita jetpack 1478: hover clip has no unique native sound start; sound left silent.\n");}
 }
 float now=F(clock_state,0);if(!(now>=0&&now<1e8f)||(now>=pj_sound.last&&now-pj_sound.last<.039f))return;pj_sound.last=now;
 LFNativeXF *bt=xf(pj_pack.donor,20);if(!bt)return;V bx=col(bt->world,0),by=col(bt->world,1),bz=col(bt->world,2);float det=dot(bx,cross(by,bz));if(!(det*det>.000001f&&det*det<1e6f))return;V inverse[3]={scale(cross(by,bz),1.f/det),scale(cross(bz,bx),1.f/det),scale(cross(bx,by),1.f/det)};
 size_t n=len((const LFNativeVec*)pj_emitters,sizeof(void*),8192);if(n==SIZE_MAX)return;void **a=P(pj_emitters,0),*used[4]={0};unsigned emitted=0;
 for(size_t i=0;i<n&&emitted<4;i++){
  void *em=a[i],*lo=em?P(em,0):0;if(!lo||!descendant(lo,pj_pack.donor)||!pj_is_class(lo,3))continue;void *parent=P(lo,0x110);bool attached=false;for(int j=18;j<=20;j++)if(parent&&parent==xf(pj_pack.donor,j))attached=true;if(!attached)continue;
  bool duplicate=false;for(unsigned j=0;j<emitted;j++)if(used[j]==lo)duplicate=true;if(duplicate)continue;
  float life=pj_emitter_float(lo,true,0x8c);if(!(life>.015f&&life<2))continue;float emat[16];pj_mat_lo(emat,lo);V d=sub(col(emat,3),col(bt->world,3));if(!finv(d)||dot(d,d)>150.f*150.f)continue;V local=v(dot(inverse[0],d),dot(inverse[1],d),dot(inverse[2],d));
  V nozzle=point(pj_pack.mount,local),up=col(pj_pack.mount,2),side=col(pj_pack.mount,1);if(!finv(nozzle)||!norm(&up)||!norm(&side))continue;
  V pos[2]={nozzle,add(nozzle,scale(side,1.5f))},vel[2]={scale(up,-160),add(scale(up,-135),scale(side,-5))};if(life>.26f)life=.26f;float t0[2]={now,now},t1[2]={now+life,now+life};
  if(pj_emit(lo,2,pos,vel,t0,t1))used[emitted++]=lo;
 }
}
void pj_model_hide(void){effects(0,false);pj_pack.visible=false;if(pj_pack.alo){F(pj_pack.alo,0x224)=0;B(pj_pack.alo,0x92)=0;}}
void pj_model_update(void *actor,bool enabled){
 if(!world_ok()&&pj_pack.world)reset();
 if(!enabled||!actor||!pj_model_ready()||!mount(actor,pj_pack.mount)){pj_model_hide();return;}
 LFNativeXF *root=xf(pj_pack.alo,0);if(!root){pj_model_hide();return;}cp(root->mat,pj_pack.mount,64);cp(root->world,pj_pack.mount,64);F(pj_pack.alo,0x224)=1;B(pj_pack.alo,0x92)=1;pj_pack.visible=true;
 effects(actor,P(actor,0xd0)==actor&&I(actor,0xd8)==17&&I(actor,0xf4)==22&&!native_debug_menu()&&!native_gadgets()&&!native_shop());
}
void pj_model_append(void *vec_){if(world_ok()&&pj_pack.alo)native_emplace(vec_,&pj_pack.alo);}
bool pj_owns(const void *p){return p&&p==pj_pack.alo;}
bool pj_visible(const void *p){return p==pj_pack.alo&&pj_pack.visible&&world_ok();}
