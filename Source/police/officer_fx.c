/* Interpol's original PE data adapted to native Sly2 draw geometry.
 * Four authored streams per nozzle: rolling smoke, drifting glow, two local
 * booster glows. Original textures, curves, rates, speeds and attachments are
 * retained. The Sly3 PE class is not registered in Sly2's object tables.
 * Two persistent, non-targetable draw objects, 8 x 32 slots each. Native
 * allocator ownership and the normal scene uploader keep the buffers bounded.
 */
#include "officer_fx.h"
#include "../hair/renderer_audit/lf_native.h"
#include "officer_fx_data.h"
#include "officer_fx_attachments.h"
extern H const unsigned char officer_fx_blob[];
extern H float fx_camera[9];
extern H MS void *native_factory(void **,const void *,uint64_t,int);
extern H MS void native_alo_delete(void *);
extern H MS void fx_update_vertices(const LFNativeGlob *);
extern H MS void fx_set_bounds(const LFNativeGlob *,const OBVec3 *,float);

#define FX_STREAMS 8
#define FX_CAPACITY 32
#define FX_PI 3.14159265358979323846f
typedef struct {uint32_t color;int16_t p[9];uint16_t pad;} FXFace;
typedef struct {float p[3],v[3],age,roll,spin;bool live;} FXParticle;
typedef struct {FXParticle p[FX_CAPACITY];float credit,rate;unsigned born;} FXStream;
typedef struct {
 void *alo;FXStream stream[FX_STREAMS];float nozzle[2][16],previous[2][3],last;
 uint32_t serial,rng;bool prepared,emitting,visible;unsigned live;
} FXRig;
static FXRig fx_rigs[2];
static LFNativeShader fx_shaders[4];
static LFNativePass fx_passes[4];
static LFNativeTexture fx_textures[4];
static LFNativeBitmap fx_bitmaps[4],*fx_bitmap_ptrs[4];
static LFNativeVec fx_pixels[4];
static bool fx_materials_ready;
static const unsigned char fx_nothrow;
static const FXFace fx_dummy={0x80000000,{0,0,0,1,0,0,0,1,0},0};
static void fx_zero(void *p,size_t n){unsigned char*d=p;for(size_t i=0;i<n;i++)d[i]=0;}
static void fx_copy(void *p,const void *q,size_t n){unsigned char*d=p;const unsigned char*s=q;for(size_t i=0;i<n;i++)d[i]=s[i];}
static bool fx_finite(float x){union{float f;uint32_t u;}v={x};return (v.u&0x7f800000u)!=0x7f800000u;}
static float fx_sqrt(float x){float y;__asm__("sqrtss %1,%0":"=x"(y):"x"(x));return y;}
static void fx_identity(float *m){for(int i=0;i<16;i++)m[i]=i%5==0?1.f:0.f;}
static void fx_multiply(float *out,const float *a,const float *b){float t[16];for(int c=0;c<4;c++)for(int r=0;r<4;r++){float v=0;for(int k=0;k<4;k++)v+=a[k*4+r]*b[c*4+k];t[c*4+r]=v;}fx_copy(out,t,64);}
static void fx_transform(float out[3],const float *m,const float p[3],bool position){for(int i=0;i<3;i++)out[i]=(position?m[12+i]:0)+m[i]*p[0]+m[4+i]*p[1]+m[8+i]*p[2];}
static void fx_vector(LFNativeVec*v,void*p,size_t n){v->begin=p;v->end=v->capacity=p?(unsigned char*)p+n:0;}
static size_t fx_count(const LFNativeVec*v,size_t n){uintptr_t b=(uintptr_t)v->begin,e=(uintptr_t)v->end,c=(uintptr_t)v->capacity;return b&&e>=b&&c>=e&&(e-b)%n==0?(e-b)/n:0;}
static bool fx_allocate(LFNativeVec*v,size_t n){void*p=native_new(n,&fx_nothrow);if(!p)return false;fx_zero(p,n);fx_vector(v,p,n);return true;}
static void fx_release(LFNativeVec*v){if(v->begin)native_delete(v->begin,(uintptr_t)v->capacity-(uintptr_t)v->begin);fx_zero(v,sizeof(*v));}
static LFNativeXF *fx_root(void*p){if(!p)return 0;LFNativeVec*v=(void*)((unsigned char*)p+0x110);return fx_count(v,sizeof(void*))?((LFNativeXF**)v->begin)[0]:0;}
static void fx_drop_glob(LFNativeGlob*g){fx_release(&g->vertices);fx_release(&g->indices);fx_release(&g->subglobs);}
static float fx_random(FXRig*r){uint32_t x=r->rng;x^=x<<13;x^=x>>17;x^=x<<5;r->rng=x?x:0x7ba49e31;return (x>>8)*(1.f/16777216.f);}
static float fx_range(FXRig*r,float a,float b){return a+(b-a)*fx_random(r);}
static float fx_curve(const float c[3],float u){return c[0]+u*(c[1]+u*c[2]);}

static void fx_materials(void){
 if(fx_materials_ready)return;
 for(int i=0;i<4;i++){
  const OBEffectDef*d=ob_effects+i;LFNativeShader*s=fx_shaders+i;LFNativePass*p=fx_passes+i;LFNativeTexture*t=fx_textures+i;LFNativeBitmap*b=fx_bitmaps+i;
  s->id=-147810-i;s->kind=0;s->flags=2|d->additive;s->b6=1;s->b16=9;s->rgba[0]=s->rgba[1]=0xffffffff;s->pass_count=s->frame_count=1;
  p->textured=p->blend=1;p->test=0x7180b;p->alpha=d->additive?0x48:0x44;fx_vector(&s->passes,p,sizeof(*p));
  b->id=-147820-i;b->texture_kind=3;b->width=d->width;b->height=d->height;b->psm=0;b->tbw=(d->width+63)/64;b->bytes=d->width*d->height*4;
  fx_vector(fx_pixels+i,(void*)(officer_fx_blob+d->offset),b->bytes);b->pixels=fx_pixels+i;fx_bitmap_ptrs[i]=b;
  t->id=-147830-i;t->shader=s;fx_vector(&t->bitmaps,fx_bitmap_ptrs+i,sizeof(void*));fx_vector(&s->textures,t,sizeof(*t));
 }
 fx_materials_ready=true;
}
static bool fx_glob(LFNativeGlob*g,int stream){
 fx_zero(g,sizeof(*g));g->source_group=-1;g->meshk=0;g->rp=10;g->mesh_flags=16;g->rtck=-1;g->owner=-1;g->draw=1;g->radius=1900;g->mrd=100000;g->spec=-1;g->template_index=-1;fx_identity(g->matrix);
 if(!fx_allocate(&g->vertices,FX_CAPACITY*4*sizeof(LFNativeVertex))||!fx_allocate(&g->indices,FX_CAPACITY*6*sizeof(uint32_t))||!fx_allocate(&g->subglobs,sizeof(LFNativeSubglob)))return false;
 LFNativeSubglob*s=g->subglobs.begin;s->shader=fx_shaders+stream%4;s->flags=1;s->vertex_count=FX_CAPACITY*4;s->index_count=FX_CAPACITY*6;
 LFNativeVertex*v=g->vertices.begin;uint32_t*ix=g->indices.begin;
 for(unsigned k=0;k<FX_CAPACITY;k++){
  static const unsigned char order[6]={0,1,2,2,1,3};
  for(unsigned j=0;j<4;j++){LFNativeVertex*q=v+k*4+j;q->normal[2]=1;q->uv[0]=(j&1)?1:0;q->uv[1]=j<2?1:0;q->weight[0]=255;q->rgbaSrc=q->rgbaA=0x00808080;}
  for(unsigned j=0;j<6;j++)ix[k*6+j]=k*4+order[j];
 }
 return true;
}
static bool fx_make(FXRig*r,int index){
 if(r->alo)return true;
 LFNativeVec fresh={0};if(!fx_allocate(&fresh,FX_STREAMS*sizeof(LFNativeGlob)))return false;
 LFNativeGlob*g=fresh.begin;bool ok=true;for(int i=0;i<FX_STREAMS;i++)if(!fx_glob(g+i,i)){ok=false;break;}
 void*p=0;if(ok)native_factory(&p,&fx_dummy,1,-147840-index);LFNativeGlobset*gs=p?P(p,0x230):0;
 if(!gs||!fx_root(p)||fx_count(&gs->globs,sizeof(*g))!=1){for(int i=0;i<FX_STREAMS;i++)fx_drop_glob(g+i);fx_release(&fresh);if(p)native_alo_delete(p);return false;}
 fx_drop_glob(gs->globs.begin);fx_release(&gs->globs);gs->globs=fresh;P(gs,0)=p;F(gs,12)=F(gs,16)=F(gs,20)=0;F(gs,24)=1900;B(gs,8)=0;
 F(p,0x224)=0;B(p,0x92)=0;r->alo=p;r->last=-1;r->rng=0x4e41cd63u+0x2148a3u*index;
 return true;
}
bool ob_fx_create(void){fx_materials();return fx_make(fx_rigs,0)&&fx_make(fx_rigs+1,1);}
static void fx_clear(FXRig*r){
 fx_zero(r->stream,sizeof(r->stream));r->prepared=false;r->emitting=false;r->visible=false;r->live=0;r->last=-1;
 if(r->alo){F(r->alo,0x224)=0;B(r->alo,0x92)=0;}
}
static bool fx_axes(float left[3],float up[3]){
 float l=0,u=0;for(int j=0;j<3;j++){left[j]=fx_camera[3+j];up[j]=fx_camera[6+j];if(!fx_finite(left[j])||!fx_finite(up[j]))return false;l+=left[j]*left[j];u+=up[j]*up[j];}
 if(l<.25f||l>4||u<.25f||u>4)return false;l=1/fx_sqrt(l);u=1/fx_sqrt(u);for(int j=0;j<3;j++){left[j]*=l;up[j]*=u;}return true;
}
static void fx_spawn(FXRig*r,FXStream*s,const OBEffectDef*d,const float*m,const float velocity[3],float lag){
 FXParticle*q=0;for(unsigned i=0;i<FX_CAPACITY;i++)if(!s->p[i].live){q=s->p+i;break;}if(!q)return;
 fx_zero(q,sizeof(*q));q->live=true;q->age=lag;s->born++;
 float p[3],v[3];for(int j=0;j<3;j++)p[j]=fx_range(r,-5,5);
 float pan=fx_range(r,-FX_PI,FX_PI),tilt=fx_range(r,d->tilt[0],d->tilt[1])+FX_PI*.5f,sp=fx_range(r,d->speed[0],d->speed[1]);
 float lateral=native_cos(tilt)*sp;
 /* Normal (0,0,1): native BuildOrthonormalVectors gives -Y then +X. */
 v[0]=native_sin(pan)*lateral;v[1]=-native_cos(pan)*lateral;v[2]=native_sin(tilt)*sp;
 if(d->shared){fx_copy(q->p,p,sizeof(p));fx_copy(q->v,v,sizeof(v));}
 else {fx_transform(q->p,m,p,true);fx_transform(q->v,m,v,false);for(int j=0;j<3;j++){q->p[j]-=velocity[j]*lag;q->v[j]+=velocity[j];}}
 for(int j=0;j<3;j++)q->p[j]+=q->v[j]*lag;
 if(d->draw==2){q->spin=fx_range(r,d->spin[0],d->spin[1]);q->roll=fx_range(r,-FX_PI,FX_PI)+q->spin*lag;}
}
static void fx_draw_stream(FXRig*r,int i,const float origin[3],const float left[3],const float up[3]){
 FXStream*s=r->stream+i;const OBEffectDef*d=ob_effects+i%4;LFNativeGlobset*gs=P(r->alo,0x230);LFNativeGlob*g=(LFNativeGlob*)gs->globs.begin+i;LFNativeVertex*v=g->vertices.begin;
 for(unsigned k=0;k<FX_CAPACITY;k++){
  const FXParticle*q=s->p+k;float p[3]={0,0,0},size=0,alpha=0,cs=1,sn=0;
  if(q->live){
   if(d->shared)fx_transform(p,r->nozzle[i/4],q->p,true);else fx_copy(p,q->p,sizeof(p));
   for(int j=0;j<3;j++)p[j]-=origin[j];float u=q->age/d->life;size=fx_curve(d->scale,u);alpha=fx_curve(d->alpha,u);if(alpha<0)alpha=0;if(alpha>1)alpha=1;
   if(d->draw==2){cs=native_cos(q->roll);sn=native_sin(q->roll);}
  }
  uint32_t rgba=0x00808080u|((uint32_t)(alpha*128.f)<<24);
  for(unsigned n=0;n<4;n++){
   float x=(n&1)?size:-size,y=n<2?-size:size;float a=cs*x-sn*y,b=sn*x+cs*y;
   LFNativeVertex*o=v+k*4+n;for(int j=0;j<3;j++)o->pos[j]=p[j]-left[j]*a-up[j]*b;
   o->rgbaA=o->rgbaSrc=rgba;o->rgbaB=0;
  }
 }
 fx_update_vertices(g);const OBVec3 center={0,0,0};fx_set_bounds(g,&center,1900);
}
void ob_fx_pose(int index,const float world[16],const float skin[98][16],int clip,float fade){
 if((unsigned)index>=2)return;FXRig*r=fx_rigs+index;if(!r->alo)return;
 const float now=F(clock_state,0);if(!world_ptr||!fx_finite(now)||!fx_finite(fade)||fade<=.001f){fx_clear(r);return;}
 uint32_t serial=U(world_ptr,0);if(r->serial!=serial){fx_clear(r);r->serial=serial;}
 float dt=r->last<0?0:now-r->last;if(!fx_finite(dt)||dt<0||dt>.25f){fx_clear(r);dt=0;}r->last=now;
 for(int k=0;k<2;k++){float m[16];fx_multiply(m,skin[ob_nozzle_bones[k]],ob_nozzle_rest[k]);fx_multiply(r->nozzle[k],world,m);for(int j=0;j<16;j++)if(!fx_finite(r->nozzle[k][j])){fx_clear(r);return;}}
 float vel[2][3]={{0}};bool moved=false;
 for(int k=0;k<2;k++){float len2=0;for(int j=0;j<3;j++){float delta=r->nozzle[k][12+j]-r->previous[k][j];len2+=delta*delta;if(r->prepared&&dt>0)vel[k][j]=delta/dt;}if(r->prepared&&len2>1000000.f)moved=true;}
 if(moved){fx_clear(r);r->last=now;dt=0;fx_zero(vel,sizeof(vel));}
 bool on=clip==5;
 if(on&&!r->emitting){for(int i=0;i<FX_STREAMS;i++){const OBEffectDef*d=ob_effects+i%4;r->stream[i].rate=fx_range(r,d->rate[0],d->rate[1]);r->stream[i].credit=0;}}
 r->emitting=on;r->live=0;
 for(int i=0;i<FX_STREAMS;i++){
  FXStream*s=r->stream+i;const OBEffectDef*d=ob_effects+i%4;
  for(unsigned k=0;k<FX_CAPACITY;k++){FXParticle*q=s->p+k;if(!q->live)continue;q->age+=dt;if(q->age>=d->life){q->live=false;continue;}for(int j=0;j<3;j++)q->p[j]+=q->v[j]*dt;q->roll+=q->spin*dt;}
  if(on&&dt>0){s->credit+=s->rate*dt;unsigned count=(unsigned)s->credit;if(count>FX_CAPACITY)count=FX_CAPACITY;s->credit-=count;for(unsigned k=0;k<count;k++){float lag=(s->credit+(count-k-1))/s->rate;if(lag>d->life)continue;fx_spawn(r,s,d,r->nozzle[i/4],vel[i/4],lag);}}
  for(unsigned k=0;k<FX_CAPACITY;k++)r->live+=s->p[k].live;
 }
 for(int k=0;k<2;k++)for(int j=0;j<3;j++)r->previous[k][j]=r->nozzle[k][12+j];r->prepared=true;
 r->visible=r->live>0;F(r->alo,0x224)=r->visible?(fade>1?1:fade):0;B(r->alo,0x92)=0;
 if(!r->visible)return;
 float left[3],up[3];if(!fx_axes(left,up)){r->visible=false;F(r->alo,0x224)=0;return;}
 LFNativeXF*x=fx_root(r->alo);if(!x){fx_clear(r);return;}fx_identity(x->world);for(int j=0;j<3;j++)x->world[12+j]=world[12+j];fx_copy(x->mat,x->world,64);
 for(int i=0;i<FX_STREAMS;i++)fx_draw_stream(r,i,world+12,left,up);
}
void ob_fx_hide(void){for(int i=0;i<2;i++)fx_clear(fx_rigs+i);}
void ob_fx_append(void*vector){for(int i=0;i<2;i++)if(fx_rigs[i].alo)native_emplace(vector,&fx_rigs[i].alo);}
bool ob_fx_owns(const void*p){return p&&(p==fx_rigs[0].alo||p==fx_rigs[1].alo);}
bool ob_fx_visible(const void*p){for(int i=0;i<2;i++)if(p==fx_rigs[i].alo)return p&&fx_rigs[i].visible;return false;}
