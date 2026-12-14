/* Original Sly3 cane particles, charge overlays and matrix-history trails.
 * Native ASEGA events own activation, fade and cancellation. The source PE
 * class is new in Sly3, so its exact data feed bounded native render meshes,
 * as with the existing Interpol PE adapter. No foreign world OID is fired.
 */
#include "officers.h"
#include "lf_native.h"
#include "sly_fx.h"
#include "sly_fx_data.h"
#include "sly_audio.h"
extern H const unsigned char sly_fx_blob[];
extern H MS void *native_factory(void **,const void *,uint64_t,int);
extern H MS void native_alo_delete(void *),native_set_bindings(const void *,const void *);
extern H MS void fx_update_vertices(const LFNativeGlob *);
extern H MS void fx_set_bounds(const LFNativeGlob *,const OBVec3 *,float);
extern H MS void *os_near_obj(void *,void *,int);
extern H MS void sly_fx_native_event(void *,void *);
extern H bool mv_sly_effect_time(void *,void *,float *);
extern H float fx_camera[9];
#define SF_CAPACITY 64
#define SF_HISTORY 32
#define SF_PI 3.14159265358979323846f
typedef struct {uint32_t color;int16_t p[9];uint16_t pad;} SFFace;
typedef struct {LFNativeVec positions;int32_t count;uint8_t slots[4];LFNativeVec weights,edges;} SFSubcel;
typedef struct {void *alo;LFNativeXF xf;LFNativeBind bind;LFNativeVec inner[8],outer;bool visible,bound;void *world;uint32_t serial;} SFProp;
typedef struct {float matrix[16],time,gain;} SFHistory;
typedef struct {bool on,initialized;float gain,rate,sample_time;unsigned next,idle;SFHistory samples[SF_HISTORY];} SFState;
typedef struct {float p[3],v[3],age,spin,roll;bool live;} SFParticle;
typedef struct {SFParticle particles[SF_CAPACITY];float rate,credit;unsigned born;bool initialized;} SFParticles;
static SFProp sf_props[SF_MODEL_COUNT+1];
static SFState sf_state[SF_EFFECT_COUNT];
static SFParticles sf_particles[SF_STREAM_COUNT];
static bool sf_stream_dirty[SF_STREAM_COUNT];
static LFNativeShader sf_shaders[SF_TEXTURE_COUNT];
static LFNativePass sf_passes[SF_TEXTURE_COUNT];
static LFNativeTexture sf_tex[SF_TEXTURE_COUNT];
static LFNativeBitmap sf_bmp[SF_TEXTURE_COUNT],*sf_bp[SF_TEXTURE_COUNT];
static LFNativeVec sf_pixels[SF_TEXTURE_COUNT];
static struct {void *world,*root,*source;uint32_t serial;int oid,frame,source_oid;float last;bool valid;} sf_owner;
/* These counters are also read by the native fixture: real events and real
 * uploaded nonzero geometry, not a mock phase-selection acknowledgement. */
static struct {unsigned events,starts,stops,vertices,live,uploads,rejected;int last_effect;} sf_stats;
static int sf_stream_group[SF_STREAM_COUNT],sf_particle_groups;
static bool sf_materials_ready;
static bool sf_scene_requested;
static int sf_asset_state;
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
static bool range(unsigned at,size_t n){return at<=SF_BLOB_BYTES&&n<=SF_BLOB_BYTES-at;}
static const void *blob(unsigned at){return sly_fx_blob+at;}
static bool validate(void){
 for(int i=0;i<SF_TEXTURE_COUNT;i++){const SFTexture*t=sf_textures+i;if(t->width<1||t->height<1||t->width>1024||t->height>1024||t->bytes!=t->width*t->height*4||!range(t->offset,t->bytes))return false;}
 for(int i=0;i<SF_GROUP_COUNT;i++){const SFGroup*g=sf_groups+i;if(g->kind<0||g->kind>1||g->first_draw<0||g->draw_count<0||g->first_draw+g->draw_count>SF_DRAW_COUNT||g->first_cel<0||g->cel_count<0||g->first_cel+g->cel_count>SF_CEL_COUNT||g->first_vertex<0||g->vertex_count<0||g->vertex_count>4096||g->first_index<0||g->index_count<0||g->index_count>16384||!range(SF_VERTICES_OFFSET+g->first_vertex*72,g->vertex_count*72u)||!range(SF_INDICES_OFFSET+g->first_index*4,g->index_count*4u)||!finite_(g->radius)||g->radius<0)return false;const uint32_t*ix=blob(SF_INDICES_OFFSET+g->first_index*4);for(int j=0;j<g->index_count;j++)if(ix[j]>=(unsigned)g->vertex_count)return false;const LFNativeVertex*v=blob(SF_VERTICES_OFFSET+g->first_vertex*72);for(int j=0;j<g->vertex_count;j++)for(int k=0;k<3;k++)if(!finite_(v[j].pos[k]))return false;
  for(int j=0;j<g->draw_count;j++){const SFDraw*d=sf_draws+g->first_draw+j;if(d->texture<0||(d->texture_count!=1&&d->texture_count!=2)||d->texture+d->texture_count>SF_TEXTURE_COUNT||d->animation < -1||d->animation>0||(d->animation==0&&d->texture_count!=2)||d->first_vertex<0||d->vertex_count<0||d->first_vertex+d->vertex_count>g->vertex_count||d->first_index<0||d->index_count<0||d->first_index+d->index_count>g->index_count)return false;}
 }
 for(int i=0;i<SF_CEL_COUNT;i++){const SFCel*c=sf_cels+i;if(c->first_position<0||c->position_count<1||c->position_count>256||c->edge_offset<0||c->edge_count<0||c->edge_count%4||!range(SF_CEL_POSITIONS_OFFSET+c->first_position*12,c->position_count*12u)||!range(SF_CEL_EDGES_OFFSET+c->edge_offset,c->edge_count))return false;const unsigned char*e=blob(SF_CEL_EDGES_OFFSET+c->edge_offset);for(int j=0;j<c->edge_count;j++)if(e[j]>=c->position_count)return false;const float*v=blob(SF_CEL_POSITIONS_OFFSET+c->first_position*12);for(int j=0;j<c->position_count*3;j++)if(!finite_(v[j]))return false;}
 for(int i=0;i<SF_MODEL_COUNT;i++){const SFModel*m=sf_models+i;if(m->first_group<0||m->group_count<1||m->group_count>8||m->first_group+m->group_count>SF_GROUP_COUNT||m->history_count<0||m->history_count>SF_HISTORY)return false;}
 for(int i=0;i<SF_STREAM_COUNT;i++){const SFStream*s=sf_streams+i;if(s->effect<0||s->effect>=SF_EFFECT_COUNT||s->first_texture<0||(s->texture_count!=1&&s->texture_count!=2&&s->texture_count!=4)||s->first_texture+s->texture_count>SF_TEXTURE_COUNT||!(s->life>0&&s->life<4)||s->rate[0]<0||s->rate[1]<s->rate[0]||s->rate[1]*s->life>SF_CAPACITY-2||s->draw_kind<0||s->draw_kind>2||s->frame_vel<0||s->frame_vel>2||(s->shared&&s->frame_vel!=0)||s->position_kind<0||s->position_kind>3||s->ring<1||s->ring>200||s->alpha_one)return false;
  const float*first=s->rate,*end=&s->jitter+1;for(const float*f=first;f<end;f++)if(!finite_(*f))return false;
  if(s->first_emitpos<0||s->emitpos_count<0||s->emitpos_count>1024||s->first_emittri<0||s->emittri_count<0||s->emittri_count>4096||!range(SF_EMIT_POSITIONS_OFFSET+s->first_emitpos*12,s->emitpos_count*12u)||!range(SF_EMIT_TRIANGLES_OFFSET+s->first_emittri*16,s->emittri_count*16u)||(s->position_kind==3&&(!s->emitpos_count||!s->emittri_count)))return false;
  const float*p=blob(SF_EMIT_POSITIONS_OFFSET+s->first_emitpos*12);for(int j=0;j<s->emitpos_count*3;j++)if(!finite_(p[j]))return false;
  const unsigned char*t=blob(SF_EMIT_TRIANGLES_OFFSET+s->first_emittri*16);float area=0;for(int j=0;j<s->emittri_count;j++,t+=16){for(int k=0;k<3;k++)if(U(t,k*4)>=(unsigned)s->emitpos_count)return false;float a=F(t,12);if(!finite_(a)||a<0)return false;area+=a;}if(s->position_kind==3&&!(area>0&&finite_(area)))return false;
  for(const float*f=s->normal;f<s->local+16;f++)if(!finite_(*f))return false;
 }
 for(int i=0;i<SF_EFFECT_COUNT;i++){const SFEffect*e=sf_effects+i;if(e->model < -1||e->model>=SF_MODEL_COUNT||e->anchor < -1||e->anchor>=139||e->first_stream<0||e->stream_count<0||e->first_stream+e->stream_count>SF_STREAM_COUNT||e->first_transform<0||e->transform_count<1||e->transform_count>8||e->first_transform+e->transform_count>SF_TRANSFORM_COUNT)return false;for(int j=0;j<16;j++)if(!finite_(e->matrix[j]))return false;for(int j=e->first_stream;j<e->first_stream+e->stream_count;j++)if(sf_streams[j].effect!=i)return false;}
 for(int i=0;i<SF_TRANSFORM_COUNT;i++){const SFTransform*t=sf_transforms+i;if(t->kind!=1&&t->kind!=6&&t->kind!=12&&t->kind!=13)return false;for(int j=0;j<16;j++)if(!finite_(t->matrix[j]))return false;}
 for(int i=0;i<SF_TRACK_COUNT;i++){const SFTrack*t=sf_tracks+i;if(t->clip<8226||t->clip>8250||(t->clip&1)||t->transform<0||t->transform>=SF_TRANSFORM_COUNT||t->first_key<0||t->key_count<1||t->first_key+t->key_count>SF_KEY_COUNT)return false;for(int j=0;j<t->key_count;j++){const SFKey*k=sf_keys+t->first_key+j;for(const float*f=&k->frame;f<k->out+3;f++)if(!finite_(*f))return false;if(j&&k->frame<=(k-1)->frame)return false;}}
 return true;
}
static void materials(void){
 if(sf_materials_ready)return;
 for(int i=0;i<SF_TEXTURE_COUNT;i++){
  const SFTexture*d=sf_textures+i;LFNativeShader*s=sf_shaders+i;LFNativePass*p=sf_passes+i;LFNativeTexture*t=sf_tex+i;LFNativeBitmap*b=sf_bmp+i;
  s->id=-148510-i;s->kind=0;s->flags=2|d->additive;s->b6=1;s->b16=d->b16;s->rgba[0]=s->rgba[1]=0xffffffff;s->pass_count=s->frame_count=1;
  p->textured=p->blend=1;p->test=d->particle?0x7180b:0x717eb;p->alpha=d->additive?0x48:0x44;vector(&s->passes,p,sizeof(*p));
  b->id=-148610-i;b->texture_kind=3;b->width=d->width;b->height=d->height;b->psm=0;b->tbw=(d->width+63)/64;b->bytes=d->bytes;
  vector(sf_pixels+i,(void*)blob(d->offset),d->bytes);b->pixels=sf_pixels+i;sf_bp[i]=b;t->id=-148710-i;t->shader=s;vector(&t->bitmaps,sf_bp+i,8);vector(&s->textures,t,sizeof(*t));
 }sf_materials_ready=true;
}
static void drop_glob(LFNativeGlob*g){SFSubcel*c=g->subcels.begin;for(size_t i=0;i<count(&g->subcels,sizeof(*c));i++){release(&c[i].positions);release(&c[i].weights);release(&c[i].edges);}release(&g->subcels);release(&g->vertices);release(&g->indices);release(&g->subglobs);release(&g->bones);}
static void glob_base(LFNativeGlob*g){zero(g,sizeof(*g));g->source_group=-1;g->rtck=-1;g->owner=-1;g->draw=1;g->radius=1200;g->mrd=100000;g->spec=-1;g->template_index=-1;ident(g->matrix);}
static bool model_glob(LFNativeGlob*g,const SFGroup*d){
 glob_base(g);g->meshk=d->kind;g->rp=d->rp;g->mesh_flags=d->mesh_flags&~8;g->bone_count=1;g->u14=d->cel_color;copy(g->center,d->center,12);g->radius=d->radius;
 if(!allocate(&g->bones,sizeof(LFNativeBone),0))return false;LFNativeBone*b=g->bones.begin;b->oid=-148810;b->bone=0;
 if(!allocate(&g->vertices,d->vertex_count*72u,blob(SF_VERTICES_OFFSET+d->first_vertex*72))||!allocate(&g->indices,d->index_count*4u,blob(SF_INDICES_OFFSET+d->first_index*4))||!allocate(&g->subglobs,d->draw_count*sizeof(LFNativeSubglob),0)||!allocate(&g->subcels,d->cel_count*sizeof(SFSubcel),0))return false;
 LFNativeSubglob*s=g->subglobs.begin;for(int i=0;i<d->draw_count;i++){const SFDraw*q=sf_draws+d->first_draw+i;s[i].shader=sf_shaders+q->texture;s[i].flags=q->flags;s[i].batch=q->batch;s[i].first_vertex=q->first_vertex;s[i].vertex_count=q->vertex_count;s[i].first_index=q->first_index;s[i].index_count=q->index_count;}
 SFSubcel*c=g->subcels.begin;for(int i=0;i<d->cel_count;i++){const SFCel*q=sf_cels+d->first_cel+i;c[i].count=1;if(!allocate(&c[i].positions,q->position_count*12u,blob(SF_CEL_POSITIONS_OFFSET+q->first_position*12))||!allocate(&c[i].weights,q->position_count,0)||!allocate(&c[i].edges,q->edge_count,blob(SF_CEL_EDGES_OFFSET+q->edge_offset)))return false;unsigned char*w=c[i].weights.begin;for(int j=0;j<q->position_count;j++)w[j]=255;}
 return true;
}
static bool particle_glob(LFNativeGlob*g,int texture){
 glob_base(g);g->meshk=0;g->rp=10;g->mesh_flags=16;
 if(!allocate(&g->vertices,SF_CAPACITY*4*sizeof(LFNativeVertex),0)||!allocate(&g->indices,SF_CAPACITY*6*4,0)||!allocate(&g->subglobs,sizeof(LFNativeSubglob),0))return false;
 LFNativeSubglob*s=g->subglobs.begin;s->shader=sf_shaders+texture;s->flags=1;s->vertex_count=SF_CAPACITY*4;s->index_count=SF_CAPACITY*6;
 LFNativeVertex*v=g->vertices.begin;uint32_t*ix=g->indices.begin;static const unsigned char order[6]={0,1,2,2,1,3};
 for(unsigned k=0;k<SF_CAPACITY;k++){for(unsigned j=0;j<4;j++){LFNativeVertex*q=v+k*4+j;q->normal[2]=1;q->uv[0]=(j&1)?1:0;q->uv[1]=j<2?1:0;q->weight[0]=255;q->rgbaSrc=q->rgbaA=0x00808080;}for(unsigned j=0;j<6;j++)ix[k*6+j]=k*4+order[j];}return true;
}
static bool make_prop(int index){
 SFProp*r=sf_props+index;if(r->alo)return true;bool particle=index==SF_MODEL_COUNT;int n=particle?sf_particle_groups:sf_models[index].group_count;
 LFNativeVec fresh={0};if(!allocate(&fresh,n*sizeof(LFNativeGlob),0))return false;LFNativeGlob*g=fresh.begin;bool ok=true;
 if(particle){for(int i=0;i<SF_STREAM_COUNT&&ok;i++)for(int j=0;j<sf_streams[i].texture_count;j++)if(!particle_glob(g+sf_stream_group[i]+j,sf_streams[i].first_texture+j)){ok=false;break;}}
 else for(int k=0;k<n;k++)if(!model_glob(g+k,sf_groups+sf_models[index].first_group+k)){ok=false;break;}
 void*p=0;if(ok)native_factory(&p,&sf_dummy,1,-148810-index);LFNativeGlobset*gs=p?P(p,0x230):0;
 if(!gs||!object_xf(p)||count(&gs->globs,sizeof(*g))!=1){for(int k=0;k<n;k++)drop_glob(g+k);release(&fresh);if(p)native_alo_delete(p);return false;}
 drop_glob(gs->globs.begin);release(&gs->globs);gs->globs=fresh;P(gs,0)=p;F(gs,12)=F(gs,16)=F(gs,20)=0;F(gs,24)=1200;B(gs,8)=0;r->alo=p;F(p,0x224)=0;B(p,0x92)=0;
 if(!particle){gs->flags|=1ull<<32;ident(r->xf.mat);ident(r->xf.world);ident(r->xf.load);r->bind.xf=&r->xf;ident(r->bind.bind);for(int k=0;k<n;k++)vector(r->inner+k,&r->bind,sizeof(r->bind));vector(&r->outer,r->inner,n*sizeof(LFNativeVec));}
 return true;
}
static bool ready(void){
 if(!sf_asset_state){sf_asset_state=validate()?1:-1;if(sf_asset_state<0)game_log("Carmelita Sly effects: source data rejected.\n");for(int i=0;i<SF_STREAM_COUNT;i++){sf_stream_group[i]=sf_particle_groups;sf_particle_groups+=sf_streams[i].texture_count;}}
 if(sf_asset_state<0)return false;materials();for(int i=0;i<=SF_MODEL_COUNT;i++){if(!make_prop(i))return false;SFProp*r=sf_props+i;if(i<SF_MODEL_COUNT&&(!r->bound||r->world!=world_ptr||r->serial!=U(world_ptr,0))){native_set_bindings(r->alo,&r->outer);r->bound=true;r->world=world_ptr;r->serial=U(world_ptr,0);}}
 if(!sf_scene_requested){ob_request_scene();sf_scene_requested=true;}return true;
}
static bool owner_ok(void){
 if(!sf_owner.valid||!world_ptr||scene_rebuild||sf_owner.world!=world_ptr||sf_owner.serial!=U(world_ptr,0))return false;
 void*r=os_near_obj(world_ptr,0,sf_owner.oid);return r&&r==sf_owner.root&&native_player(world_ptr)==r;
}
static LFNativeXF*cane_xf(void *root){
 void*c=os_near_obj(world_ptr,root,316);if(!c||P(c,0x10)!=root)return 0;
 LFNativeVec*v=(void*)((char*)c+0x110),*rv=(void*)((char*)root+0x110);if(count(v,8)!=2||count(rv,8)!=139)return 0;LFNativeXF**x=v->begin,**rx=rv->begin;
 if(!x[0]||!x[1]||I(x[0],0xe0)!=1||I(x[0],0xe4)!=316||P(x[0],0xd8)!=rx[36]||I(x[1],0xe0)!=6||I(x[1],0xe4)!=316||P(x[1],0xd8)!=x[0])return 0;return x[1];
}
static void sincos_(float rad,float*s,float*c){
 /* Unchanged CalculateSinCos scalar evaluation from the native engine. */
 const float pi=3.14159274f,half=1.57079637f;float g=(rad+half)*.31830987334251404f;int n=(int)g;if(g<0)n--;
 float x=rad-(float)n*pi;if(n&1)x=-x;float x2=x*x,p=x*x2,y=x;
 y+=p*-.16666656732559204f;p*=x2;y+=p*.0083330255001783371f;p*=x2;y+=p*-.00019807413627859205f;p*=x2;y+=p*.0000026018869903055020f;
 y=clamp(y,-1,1);*s=y;*c=sqrt_(1-y*y);if(n&1)*c=-*c;
}
static void posed_matrix(float*m,const SFTransform*x,const float*v){
 copy(m,x->matrix,64);
 if(x->kind==1){copy(m+12,v,12);return;}
 if(x->kind==12){m[0]=v[0];m[5]=v[1];m[10]=v[2];return;}
 if(x->kind==6){float sx,cx,sy,cy,sz,cz;sincos_(v[0],&sx,&cx);sincos_(v[1],&sy,&cy);sincos_(v[2],&sz,&cz);float a=sx*sy,b=cx*sy;
  m[0]=cy*cz;m[1]=cy*sz;m[2]=-sy;m[4]=a*cz-cx*sz;m[5]=a*sz+cx*cz;m[6]=sx*cy;m[8]=b*cz+sx*sz;m[9]=b*sz-sx*cz;m[10]=cx*cy;m[15]=1;
 }
}
static void eval_track(float v[3],const SFTrack*t,float frame){
 const SFKey*k=sf_keys+t->first_key;
 if(t->key_count==1){copy(v,k->value,12);return;}
 int b=1;while(b+1<t->key_count&&frame>=k[b].frame)b++;const SFKey*a=k+b-1,*z=k+b;
 float span=z->frame-a->frame,u=clamp((frame-a->frame)/span,0,1),u2=u*u,u3=u2*u,dt=span*(1.f/60.f);
 float h0=2*u3-3*u2+1,h1=(u3-2*u2+u)*dt,h2=-2*u3+3*u2,h3=(u3-u2)*dt;
 for(int j=0;j<3;j++)v[j]=h0*a->value[j]+h1*a->out[j]+h2*z->value[j]+h3*z->in[j];
}
/* A deterministic source-data evaluator, also exercised directly by the
 * independent unchanged-engine quarter-frame matrix oracle. */
H MS bool sly_fx_local_matrix(float*out,int oid,int effect,float at){
 if(!out||effect<0||effect>=SF_EFFECT_COUNT||oid<8226||oid>8250||(oid&1)||!finite_(at)||at<0||at>10)return false;
 const SFEffect*d=sf_effects+effect;ident(out);float frame=at*60;
 for(int j=d->first_transform;j<d->first_transform+d->transform_count;j++){const SFTransform*t=sf_transforms+j;float local[16];copy(local,t->matrix,64);for(int k=0;k<SF_TRACK_COUNT;k++)if(sf_tracks[k].clip==oid&&sf_tracks[k].transform==j){float value[3];eval_track(value,sf_tracks+k,frame);posed_matrix(local,t,value);break;}mul(out,out,local);}
 return true;
}
static bool mounts(float out[SF_EFFECT_COUNT][16]){
 LFNativeVec*v=(void*)((char*)sf_owner.root+0x110);if(count(v,8)!=139)return false;LFNativeXF**x=v->begin,*c=cane_xf(sf_owner.root);if(!c)return false;
 float at=0;if(!mv_sly_effect_time(sf_owner.root,sf_owner.source,&at)||!finite_(at)||at<0)return false;
 for(int i=0;i<SF_EFFECT_COUNT;i++){const SFEffect*d=sf_effects+i;LFNativeXF*p=d->anchor<0?c:x[d->anchor];float local[16];if(!p||!sly_fx_local_matrix(local,sf_owner.source_oid,i,at))return false;mul(out[i],p->world,local);
  for(int j=0;j<16;j++)if(!finite_(out[i][j]))return false;
 }return true;
}
void sly_fx_hide(void){
 if(!sf_owner.valid)return;
 zero(sf_state,sizeof(sf_state));zero(sf_particles,sizeof(sf_particles));sf_owner.valid=false;sf_owner.root=sf_owner.source=0;sf_owner.last=-1;
 for(int i=0;i<SF_STREAM_COUNT;i++)sf_stream_dirty[i]=true;
 for(int i=0;i<=SF_MODEL_COUNT;i++){SFProp*r=sf_props+i;r->visible=false;if(r->alo)F(r->alo,0x224)=0;}sf_stats.live=sf_stats.vertices=0;
}
void sly_fx_bind(void*root,void*source){
 if(!root||!source||!world_ptr||scene_rebuild){sly_audio_release(0);sly_fx_hide();return;}
 if(!sf_owner.valid||sf_owner.world!=world_ptr||sf_owner.serial!=U(world_ptr,0)||sf_owner.root!=root){sly_fx_hide();sf_owner.last=-1;sf_owner.frame=native_frame-1;}
 int id=I(source,0x40);if(id<506000||id>=506013){sly_audio_release(0);sly_fx_hide();return;}
 sf_owner.root=root;sf_owner.source=source;sf_owner.world=world_ptr;sf_owner.serial=U(world_ptr,0);sf_owner.oid=I(root,0x40);sf_owner.source_oid=8226+2*(id-506000);sf_owner.valid=true;
 sly_audio_bind(root,source);
}
void sly_fx_release(void*root){if(!root||root==sf_owner.root)sly_fx_hide();}
MS void sly_fx_event(void*anim,void*event){
 if(sly_audio_event(anim,event))return;
 void*source=anim?P(anim,0x10):0;int id=source?I(source,0x40):0;int k=event?I(event,4):0;
 if(source&&id>=506000&&id<506013&&(k==7||k==8)){
  int oid=I(event,8),i;for(i=0;i<SF_EFFECT_COUNT;i++)if(sf_effects[i].oid==oid)break;
  /* All owned kind7/8 events are quarantined even after a load/owner loss.
   * A source asset number must never activate an unrelated target object. */
  if(i==SF_EFFECT_COUNT||!owner_ok()||source!=sf_owner.source||P(source,0x10)!=sf_owner.root||P(anim,0x18)!=sf_owner.root){sf_stats.rejected++;return;}
  float duration=F(event,24);if(!finite_(duration)||duration<0||duration>1){sf_stats.rejected++;return;}
  bool on=(k==7)!=(F(anim,0x4c)<0);SFState*s=sf_state+i;sf_stats.events++;sf_stats.last_effect=oid;
  if(on){sf_stats.starts++;if(!s->on){s->initialized=false;s->gain=duration>0?0:1;s->next=s->idle=0;s->sample_time=0;for(int j=sf_effects[i].first_stream;j<sf_effects[i].first_stream+sf_effects[i].stream_count;j++)zero(sf_particles+j,sizeof(*sf_particles));}s->on=true;s->rate=duration>0?1.f/duration:0;if(duration==0)s->gain=1;}
  else{sf_stats.stops++;if(duration>0&&sf_effects[i].model>=0)s->rate=-1.f/duration;else{s->on=false;s->gain=s->rate=0;for(int j=sf_effects[i].first_stream;j<sf_effects[i].first_stream+sf_effects[i].stream_count;j++)if(!sf_streams[j].drain){zero(sf_particles+j,sizeof(*sf_particles));sf_stream_dirty[j]=true;}}}
  return;
 }
 sly_fx_native_event(anim,event);
}
static uint32_t sf_rng=0x67529d31u;
static float random_(float a,float b){uint32_t x=sf_rng;x^=x<<13;x^=x>>17;x^=x<<5;sf_rng=x?x:1;return a+(b-a)*(x>>8)*(1.f/16777216.f);}
static float curve(const float*c,float u){return c[0]+u*(c[1]+u*c[2]);}
static void spawn_batch(int index,int n,bool prewarm,const float*m){
 SFParticles*s=sf_particles+index;const SFStream*d=sf_streams+index;if(n<1)return;
 float pan=random_(0,2*SF_PI),dpan=2*SF_PI/n,dtilt=d->tilt[1]-d->tilt[0];
 for(int k=0;k<n;k++,pan+=dpan){SFParticle*p=0;for(int j=0;j<SF_CAPACITY;j++)if(!s->particles[j].live){p=s->particles+j;break;}if(!p)break;zero(p,sizeof(*p));p->live=true;s->born++;
  if(d->position_kind==3){
   typedef struct {unsigned i[3];float area;} Tri;const Tri*t=blob(SF_EMIT_TRIANGLES_OFFSET+d->first_emittri*16);const float(*v)[3]=blob(SF_EMIT_POSITIONS_OFFSET+d->first_emitpos*12);float total=0;for(int j=0;j<d->emittri_count;j++)total+=t[j].area;float pick=random_(0,total);int j=0;for(;j+1<d->emittri_count;j++)if((pick-=t[j].area)<=0)break;float a=random_(0,1),b=random_(0,1-a);for(int q=0;q<3;q++)p->p[q]=v[t[j].i[0]][q]*a+v[t[j].i[1]][q]*b+v[t[j].i[2]][q]*(1-a-b);
  }else for(int j=0;j<3;j++)p->p[j]=random_(d->lo[j],d->hi[j]);
  float pa=pan+d->jitter*random_(-.5f,.5f)*dpan,ti=d->tilt[0]+.5f*dtilt+SF_PI*.5f+d->jitter*random_(-.5f,.5f)*dtilt,sp=random_(d->speed[0],d->speed[1]);float side=native_cos(ti)*sp;
  float vx=native_cos(pa)*side,vy=native_sin(pa)*side,vz=native_sin(ti)*sp;
  for(int j=0;j<3;j++)p->v[j]=d->across[j]*vx+d->up[j]*vy+d->normal[j]*vz;
  p->age=random_(d->age[0],d->age[1]);if(prewarm){float head=random_(0,d->life);p->age+=head;for(int j=0;j<3;j++)p->p[j]+=p->v[j]*head;}
  if(!d->shared){float pos[3],vel[3];transform(pos,m,p->p,true);copy(p->p,pos,12);if(d->frame_vel!=2){transform(vel,m,p->v,false);copy(p->v,vel,12);}}
  if(d->draw_kind==2){p->spin=random_(d->spin[0],d->spin[1]);if(!d->spin_fixed&&(fx_camera[3]*p->v[0]+fx_camera[4]*p->v[1]+fx_camera[5]*p->v[2])>0)p->spin=-p->spin;p->roll=d->roll?random_(-SF_PI,SF_PI):0;}
 }
}
static void advance_particles(int i,float dt,const float*m,bool emit){
 SFParticles*s=sf_particles+i;const SFStream*d=sf_streams+i;
 if(!s->initialized){if(!emit)return;s->rate=random_(d->rate[0],d->rate[1]);s->initialized=true;if(d->prewarm)spawn_batch(i,(int)(s->rate*d->life),true,m);}
 for(int j=0;j<SF_CAPACITY;j++){SFParticle*p=s->particles+j;if(!p->live)continue;p->age+=dt;if(p->age>=d->life){p->live=false;continue;}for(int k=0;k<3;k++){p->v[k]+=dt*(d->drag*p->v[k]+d->accel[k]);p->p[k]+=dt*p->v[k];}p->roll+=p->spin*dt;}
 if(emit){s->credit+=s->rate*dt;int n=(int)s->credit;s->credit-=n;spawn_batch(i,n,false,m);}
}
static void place(SFProp*r,const float*m,float alpha){LFNativeXF*x=object_xf(r->alo);if(!x)return;copy(x->mat,m,64);copy(x->world,m,64);F(r->alo,0x224)=alpha;B(r->alo,0x92)=0;r->visible=alpha>.001f;}
static void trail(int effect,float now,float dt,const float*m,const float origin[3],bool advance){
 SFState*s=sf_state+effect;const SFModel*d=sf_models+sf_effects[effect].model;SFProp*r=sf_props+sf_effects[effect].model;int n=d->history_count;
 if(!s->initialized){for(int j=0;j<n;j++){copy(s->samples[j].matrix,m,64);s->samples[j].gain=0;s->samples[j].time=now-(n-j)*(1.f/60.f);}s->next=s->idle=0;s->sample_time=0;s->initialized=true;}
 if(advance){s->sample_time+=dt;if(s->sample_time>=1.f/60.f){s->sample_time=0;SFHistory*h=s->samples+s->next;s->next=(s->next+1)%n;h->time=now;h->gain=s->gain;copy(h->matrix,m,64);s->idle=s->gain<=0?s->idle+1:0;}}
 if(s->gain<=0&&s->idle>=(unsigned)n){s->on=false;r->visible=false;F(r->alo,0x224)=0;return;}
 LFNativeGlobset*gs=P(r->alo,0x230);LFNativeGlob*g=gs->globs.begin;float low=1e20f,high=-1e20f;
 for(int i=0;i<d->group_count;i++){const SFGroup*a=sf_groups+d->first_group+i;const LFNativeVertex*v=blob(SF_VERTICES_OFFSET+a->first_vertex*72);for(int j=0;j<a->vertex_count;j++){if(v[j].pos[0]<low)low=v[j].pos[0];if(v[j].pos[0]>high)high=v[j].pos[0];}}
 if(!(high>low))return;
 for(int i=0;i<d->group_count;i++){const SFGroup*a=sf_groups+d->first_group+i;const LFNativeVertex*src=blob(SF_VERTICES_OFFSET+a->first_vertex*72);LFNativeVertex*v=g[i].vertices.begin;
  for(int j=0;j<a->vertex_count;j++){float fraction=(src[j].pos[0]-low)/(high-low),f=fraction*(n-2);int k=(int)f;float alpha=f-k;int ia=((int)s->next+n-k-1)%n,ib=(ia+n-1)%n;SFHistory*ha=s->samples+ia,*hb=s->samples+ib;float p[3]={0,src[j].pos[1],src[j].pos[2]},pa[3],pb[3];transform(pa,ha->matrix,p,true);transform(pb,hb->matrix,p,true);for(int q=0;q<3;q++)v[j].pos[q]=pa[q]*(1-alpha)+pb[q]*alpha-origin[q];float fade=clamp(1-(now-ha->time)/d->history_seconds,0,1);unsigned gain=(unsigned)(ha->gain*fade*(src[j].rgbaA>>24));v[j].rgbaA=(src[j].rgbaA&0xffffff)|(gain<<24);v[j].rgbaSrc=(src[j].rgbaSrc&0xffffff)|((gain>127?255:gain*2)<<24);if(gain)sf_stats.vertices++;}
  fx_update_vertices(g+i);const OBVec3 center={0,0,0};fx_set_bounds(g+i,&center,1200);sf_stats.uploads++;
 }
 float world[16];ident(world);copy(world+12,origin,12);copy(r->xf.world,world,64);place(r,world,1);
}
static void draw_particles(int i,const float*m,const float origin[3],const float left[3],const float up[3],const float forward[3],float dt){
 const SFStream*d=sf_streams+i;SFParticles*s=sf_particles+i;SFProp*r=sf_props+SF_MODEL_COUNT;LFNativeGlobset*gs=P(r->alo,0x230);LFNativeGlob*g=(LFNativeGlob*)gs->globs.begin+sf_stream_group[i];
 bool any=false;if(sf_state[d->effect].on||d->drain)for(int k=0;k<SF_CAPACITY;k++)any|=s->particles[k].live;
 if(!any&&!sf_stream_dirty[i])return;
 sf_stream_dirty[i]=any;
 for(int frame=0;frame<d->texture_count;frame++){
  LFNativeVertex*v=g[frame].vertices.begin;
  for(int k=0;k<SF_CAPACITY;k++){SFParticle*p=s->particles+k;float pos[3]={0},size=0,alpha=0,roll=0,u=0;bool live=p->live&&(sf_state[d->effect].on||d->drain);
   if(live){u=clamp(p->age/d->life,0,1);int f=((int)(d->texture_count*u))&(d->texture_count-1);live=f==frame;}
   if(!live){for(int n=0;n<4;n++){LFNativeVertex*q=v+k*4+n;q->rgbaA=q->rgbaSrc=0;q->rgbaB=0;}continue;}
   if(live){if(d->shared)transform(pos,m,p->p,true);else copy(pos,p->p,12);for(int j=0;j<3;j++)pos[j]-=origin[j];size=curve(d->scale,u);alpha=clamp(curve(d->alpha,u),0,1);roll=p->roll;sf_stats.live++;}
   uint32_t color=0;for(int j=0;j<4;j++){float a=(float)(((d->colors[0]>>(8*j))&255)+1)*.5f,b=(float)(((d->colors[1]>>(8*j))&255)+1)*.5f;float value=d->color_pairs?a+(b-a)*u:a;if(j==3)value*=alpha;color|=(uint32_t)clamp(value,0,255)<<(8*j);}
   float cs=1,sn=0,motion[3]={0},across[3]={0};if(d->draw_kind==2){cs=native_cos(roll);sn=native_sin(roll);}if(d->draw_kind==1){if(d->shared)transform(motion,m,p->v,false);else copy(motion,p->v,12);for(int j=0;j<3;j++)motion[j]*=d->flying*dt;float l2=motion[0]*motion[0]+motion[1]*motion[1]+motion[2]*motion[2],diameter=size*2;if(l2*l2<diameter*diameter){norm(motion);for(int j=0;j<3;j++)motion[j]*=diameter;}cross(across,motion,forward);norm(across);for(int j=0;j<3;j++)across[j]*=size;}
   for(int n=0;n<4;n++){LFNativeVertex*q=v+k*4+n;float x=(n&1)?size:-size,y=n<2?-size:size,a=cs*x-sn*y,b=sn*x+cs*y;
    for(int j=0;j<3;j++)q->pos[j]=d->draw_kind==1?pos[j]+(n<2?motion[j]:0)+(n&1?-across[j]:across[j]):pos[j]-left[j]*a-up[j]*b;
    q->rgbaA=q->rgbaSrc=color;q->rgbaB=0;if((color>>24)>0)sf_stats.vertices++;
   }
  }fx_update_vertices(g+frame);sf_stats.uploads++;
 }
}
void sly_fx_update(void){
 if(!sf_owner.valid)return;
 if(!owner_ok()){sly_fx_hide();return;}float now=F(clock_state,0);if(!finite_(now)){sly_fx_hide();return;}
 /* Static scratch prevents large render stack frames; no nested re-entry. */
 static float mount[SF_EFFECT_COUNT][16];if(!mounts(mount)||!ready()){sly_fx_hide();return;}
 bool advance=sf_owner.frame!=native_frame;float dt=sf_owner.last<0?0:now-sf_owner.last;
 if(!finite_(dt)||dt<0){sly_fx_hide();return;}
 /* Missing a draw is not a lost animation owner. Native simulation can
  * advance the same valid attack while rendering is delayed; discarding its
  * owner here permanently suppresses every later source event in that clip.
  * The world/player/source checks above still cancel genuine owner losses.
  * Limit only the visual catch-up step so a delayed draw cannot produce a
  * giant particle burst or spring forward an entire stale trail. */
 if(!advance)dt=0;else{sf_owner.frame=native_frame;sf_owner.last=now;if(dt>.25f)dt=1.f/60.f;}
 /* Sly's record zero stays at the rig's reference origin. Native locomotion
  * moves apxfRef[2], which PosLoWorld reads. Anchoring the render-only object
  * to record zero left its culling sphere at the map origin while its live
  * particle vertices followed Sly, particularly obvious on other elevations. */
 OBVec3 position;native_position(&position,sf_owner.root);
 if(!finite_(position.x)||!finite_(position.y)||!finite_(position.z)){sly_fx_hide();return;}
 float origin[3]={position.x,position.y,position.z};float left[3],up[3],forward[3];copy(forward,fx_camera,12);copy(left,fx_camera+3,12);copy(up,fx_camera+6,12);if(!norm(left)||!norm(up)||!norm(forward))return;
 sf_stats.live=sf_stats.vertices=0;
 for(int i=0;i<SF_EFFECT_COUNT;i++){const SFEffect*d=sf_effects+i;SFState*s=sf_state+i;if(!s->on){if(d->model>=0){sf_props[d->model].visible=false;F(sf_props[d->model].alo,0x224)=0;}continue;}
  if(advance)s->gain=clamp(s->gain+s->rate*dt,0,1);if((s->rate>0&&s->gain==1)||(s->rate<0&&s->gain==0))s->rate=0;
  if(d->model>=0){SFProp*r=sf_props+d->model;if(sf_models[d->model].trail)trail(i,now,dt,mount[i],origin,advance);else{copy(r->xf.world,mount[i],64);place(r,mount[i],s->gain);const SFModel*model=sf_models+d->model;LFNativeGlobset*gs=P(r->alo,0x230);LFNativeGlob*g=gs->globs.begin;for(int k=0;k<model->group_count;k++){const SFGroup*gr=sf_groups+model->first_group+k;LFNativeSubglob*sg=g[k].subglobs.begin;for(int q=0;q<gr->draw_count;q++){const SFDraw*draw=sf_draws+gr->first_draw+q;int frame=draw->animation==0?((int)(now*9.99999985098839f)&1):0;sg[q].shader=sf_shaders+draw->texture+frame;}sf_stats.vertices+=gr->vertex_count;}} }
 }
 for(int j=0;j<SF_STREAM_COUNT;j++){const SFStream*d=sf_streams+j;float sm[16];mul(sm,mount[d->effect],d->local);bool emit=sf_state[d->effect].on;if((emit||d->drain)&&(advance||!sf_particles[j].initialized))advance_particles(j,dt,sm,emit);draw_particles(j,sm,origin,left,up,forward,F(clock_state,0x40));}
 float pm[16];ident(pm);copy(pm+12,origin,12);place(sf_props+SF_MODEL_COUNT,pm,sf_stats.live?1:0);
}
void sly_fx_append(void*vector_){if(!world_ptr)return;for(int i=0;i<=SF_MODEL_COUNT;i++)if(sf_props[i].alo)native_emplace(vector_,&sf_props[i].alo);}
bool sly_fx_owns(const void*p){if(!p)return false;for(int i=0;i<=SF_MODEL_COUNT;i++)if(sf_props[i].alo==p)return true;return false;}
bool sly_fx_visible(const void*p){if(!p||!sf_owner.valid||!world_ptr||sf_owner.world!=world_ptr||sf_owner.serial!=U(world_ptr,0))return false;for(int i=0;i<=SF_MODEL_COUNT;i++)if(sf_props[i].alo==p)return sf_props[i].visible;return false;}
