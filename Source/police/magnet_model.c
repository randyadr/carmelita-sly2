/* Custom spinning rod and tip, donor 621 line and 622 magnet.
 * Native render ABI reused from the shipped Interpol importer. Parent rig
 * supplies a fitted hand mount on standing Bentley; no wheelchair or mission
 * object is registered. Immutable original data stay pointer-free in the PE.
 */
#include "officers.h"
#include "lf_native.h"
#include "magnet_model.h"
#include "magnet_data.h"
extern H const unsigned char magnet_asset_blob[];
extern H MS void *native_factory(void **,const void*,uint64_t,int);
extern H MS void native_alo_delete(void*);
extern H MS void native_set_bindings(const void*,const void*);
extern H void ob_request_scene(void);
extern H float fx_camera[9];
extern H bool mg_rig_mount(void *root,float out[16]);

typedef struct {LFNativeVec positions;int32_t count;uint8_t slots[4];LFNativeVec weights,edges;} MGSubcel;
_Static_assert(sizeof(MGSubcel)==80,"native cel packet");
typedef struct {uint32_t color;int16_t p[9];uint16_t pad;} MGFace;
_Static_assert(sizeof(MGFace)==24,"native procedural factory input");
static const MGFace dummy={0x80000000,{0,0,0,1,0,0,0,1,0},0};
typedef struct {
 void *alo,*world;bool bound,visible;uint32_t serial;
 LFNativeXF xf[21];LFNativeBind binds[21];LFNativeVec inner[MG_GROUP_COUNT],outer;
} MGRenderProp;
static MGRenderProp props[3];
static struct {void *world,*owner;uint32_t serial;int frame;bool valid;float tip[3],velocity[3];} last_tip;
static LFNativeShader shaders[MG_MATERIAL_COUNT];
static LFNativePass passes[MG_MATERIAL_COUNT][3];
static LFNativeTexture textures[MG_TEXTURESET_COUNT];
static LFNativeBitmap bitmaps[MG_BMP_COUNT];
static LFNativeClut cluts[MG_CLUT_COUNT];
static LFNativeVec pixel_vectors[MG_BMP_COUNT],color_vectors[MG_CLUT_COUNT];
static LFNativeBitmap *bitmap_ptrs[sizeof(mg_bmp_refs)/sizeof(mg_bmp_refs[0])];
static LFNativeClut *clut_ptrs[sizeof(mg_clut_refs)/sizeof(mg_clut_refs[0])];
static int asset_state;static bool materials_ready,scene_requested;static const unsigned char nothrow_tag;
static void z(void*p,size_t n){unsigned char*d=p;for(size_t i=0;i<n;i++)d[i]=0;}
static void cp(void*d,const void*s,size_t n){unsigned char*a=d;const unsigned char*b=s;for(size_t i=0;i<n;i++)a[i]=b[i];}
static bool fin(float x){union{float f;uint32_t u;}v={x};return (v.u&0x7f800000u)!=0x7f800000u;}
static bool fin3(const float*x){return fin(x[0])&&fin(x[1])&&fin(x[2]);}
static float sqrt_(float x){float y;__asm__("sqrtss %1,%0":"=x"(y):"x"(x));return y;}
static void ident(float*m){for(int i=0;i<16;i++)m[i]=i%5==0?1.f:0.f;}
static void mul(float*r,const float*a,const float*b){float t[16];for(int c=0;c<4;c++)for(int i=0;i<4;i++){float v=0;for(int k=0;k<4;k++)v+=a[k*4+i]*b[c*4+k];t[c*4+i]=v;}cp(r,t,sizeof(t));}
static void point(float*r,const float*m,const float*p){for(int j=0;j<3;j++)r[j]=m[12+j]+m[j]*p[0]+m[4+j]*p[1]+m[8+j]*p[2];}
static void cross(float*r,const float*a,const float*b){float t[3]={a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};cp(r,t,12);}
static float norm(float*x){float n=x[0]*x[0]+x[1]*x[1]+x[2]*x[2];if(!(n>1e-10f&&n<1e16f))return 0;n=sqrt_(n);for(int j=0;j<3;j++)x[j]/=n;return n;}
static void vec(LFNativeVec*v,void*p,size_t n){v->begin=p;v->end=v->capacity=p?(unsigned char*)p+n:0;}
static size_t nvec(const LFNativeVec*v,size_t stride){uintptr_t b=(uintptr_t)v->begin,e=(uintptr_t)v->end,c=(uintptr_t)v->capacity;if(!b)return e||c?SIZE_MAX:0;if(e<b||c<e||(e-b)%stride||(e-b)/stride>8192)return SIZE_MAX;return(e-b)/stride;}
static bool alloc(LFNativeVec*v,size_t n,const void*data){if(!n){z(v,sizeof(*v));return true;}void*p=native_new(n,&nothrow_tag);if(!p)return false;if(data)cp(p,data,n);else z(p,n);vec(v,p,n);return true;}
static void release(LFNativeVec*v){if(v->begin)native_delete(v->begin,(uintptr_t)v->capacity-(uintptr_t)v->begin);z(v,sizeof(*v));}
static LFNativeXF *root_xf(void*p){if(!p)return 0;LFNativeVec*v=(void*)((unsigned char*)p+0x110);size_t n=nvec(v,sizeof(void*));return n&&n!=SIZE_MAX?((LFNativeXF**)v->begin)[0]:0;}
static bool owner_ok(void *root){if(!root||!world_ptr)return false;LFNativeVec*v=(void*)((unsigned char*)root+0x110);return nvec(v,sizeof(void*))==76&&((LFNativeXF**)v->begin)[36]!=0;}
static bool range(uint32_t offset,size_t bytes){return offset<=MG_ASSET_BYTES&&bytes<=MG_ASSET_BYTES-offset;}
static const void *blob(uint32_t offset){return magnet_asset_blob+offset;}
static void drop_glob(LFNativeGlob*g){MGSubcel*c=g->subcels.begin;size_t n=nvec(&g->subcels,sizeof(*c));if(n!=SIZE_MAX)for(size_t j=0;j<n;j++){release(&c[j].positions);release(&c[j].weights);release(&c[j].edges);}release(&g->subcels);release(&g->bones);release(&g->vertices);release(&g->indices);release(&g->subglobs);}
static bool validate(void){
 if(MG_PROP_COUNT!=3||MG_BONES21!=21)return false;
 for(unsigned p=0;p<MG_PROP_COUNT;p++){const MGAssetProp*x=mg_props+p;if(!x->bones||x->bones>21||x->first_group+x->group_count>MG_GROUP_COUNT)return false;
 for(unsigned i=x->first_group;i<x->first_group+x->group_count;i++){
  const MGAssetGroup*g=mg_groups+i;if(g->kind>1||g->first_draw+g->draw_count>MG_DRAW_COUNT||g->first_cel+g->cel_count>MG_CEL_COUNT||!range(MG_VERTICES_OFFSET+g->first_vertex*72,(size_t)g->vertex_count*72)||!range(MG_INDICES_OFFSET+g->first_index*4,(size_t)g->index_count*4))return false;
  const LFNativeVertex*v=blob(MG_VERTICES_OFFSET+g->first_vertex*72);const uint32_t*ix=blob(MG_INDICES_OFFSET+g->first_index*4);
  for(unsigned j=0;j<g->vertex_count;j++){unsigned sum=0;for(int k=0;k<4;k++){if(v[j].bone[k]>=x->bones)return false;sum+=v[j].weight[k];}if(sum!=255)return false;for(int k=0;k<3;k++)if(!fin(v[j].pos[k])||!fin(v[j].normal[k]))return false;}
  for(unsigned j=0;j<g->index_count;j++)if(ix[j]>=g->vertex_count)return false;
  for(unsigned j=0;j<g->draw_count;j++){const MGAssetDraw*d=mg_draws+g->first_draw+j;if(d->material>=MG_MATERIAL_COUNT||d->first_vertex+d->vertex_count>g->vertex_count||d->first_index+d->index_count>g->index_count||d->index_count%3)return false;}
 }}
 for(unsigned i=0;i<MG_CEL_COUNT;i++){const MGAssetCel*c=mg_cels+i;if(c->slot_count<1||c->slot_count>4||c->weight_count!=c->position_count*c->slot_count||c->edge_count%4||!range(MG_CEL_POSITIONS_OFFSET+c->first_position*12,c->position_count*12)||!range(MG_CEL_WEIGHTS_OFFSET+c->weight_offset,c->weight_count)||!range(MG_CEL_EDGES_OFFSET+c->edge_offset,c->edge_count))return false;for(unsigned j=0;j<c->slot_count;j++)if(c->slots[j]>=21)return false;}
 for(unsigned i=0;i<MG_CLIP_COUNT;i++){const MGAssetClip*c=mg_clips+i;if(!(c->duration>0)||c->frames<2||!range(c->skin_offset,(size_t)c->frames*21*64)||!range(c->tip_offset,(size_t)c->frames*12))return false;const float*p=blob(c->skin_offset);for(size_t j=0;j<(size_t)c->frames*21*16;j++)if(!fin(p[j]))return false;}
 for(unsigned i=0;i<MG_BMP_COUNT;i++){const MGAssetBmp*b=mg_bmps+i;if(!b->width||!b->height||!range(b->offset,b->bytes)||(b->psm!=19&&b->psm!=20))return false;}
 for(unsigned i=0;i<MG_CLUT_COUNT;i++){const MGAssetClut*c=mg_cluts+i;if(!c->count||c->count>256||c->bytes!=c->count*4||!range(c->offset,c->bytes))return false;}
 for(unsigned i=0;i<sizeof(mg_bmp_refs)/sizeof(*mg_bmp_refs);i++)if(mg_bmp_refs[i]>=MG_BMP_COUNT)return false;
 for(unsigned i=0;i<sizeof(mg_clut_refs)/sizeof(*mg_clut_refs);i++)if(mg_clut_refs[i]>=MG_CLUT_COUNT)return false;
 return true;
}
static void init_materials(void){
 if(materials_ready)return;
 for(unsigned i=0;i<MG_BMP_COUNT;i++){const MGAssetBmp*s=mg_bmps+i;LFNativeBitmap*b=bitmaps+i;b->id=-(148410+(int)i);b->texture_kind=3;b->width=s->width;b->height=s->height;b->psm=s->psm;b->tbw=s->tbw;b->gs_bits=s->gsbit;b->bytes=s->bytes;vec(pixel_vectors+i,(void*)blob(s->offset),s->bytes);b->pixels=pixel_vectors+i;}
 for(unsigned i=0;i<MG_CLUT_COUNT;i++){const MGAssetClut*s=mg_cluts+i;LFNativeClut*c=cluts+i;c->id=-(148440+(int)i);c->texture_kind=3;c->color_count=s->count;c->gs_bits=(s->flags>>16)&65535;vec(color_vectors+i,(void*)blob(s->offset),s->bytes);c->colors=color_vectors+i;}
 for(unsigned i=0;i<sizeof(mg_bmp_refs)/sizeof(*mg_bmp_refs);i++)bitmap_ptrs[i]=bitmaps+mg_bmp_refs[i];
 for(unsigned i=0;i<sizeof(mg_clut_refs)/sizeof(*mg_clut_refs);i++)clut_ptrs[i]=cluts+mg_clut_refs[i];
 for(unsigned i=0;i<MG_TEXTURESET_COUNT;i++){const MGAssetTextureSet*s=mg_texture_sets+i;LFNativeTexture*t=textures+i;t->id=s->id;t->flags=s->flags;t->shader=shaders+s->material;vec(&t->bitmaps,bitmap_ptrs+s->first_bmp,s->bmp_count*sizeof(void*));vec(&t->cluts,clut_ptrs+s->first_clut,s->clut_count*sizeof(void*));vec(&shaders[s->material].textures,t,sizeof(*t));shaders[s->material].frame_count=s->bmp_count;}
 for(unsigned i=0;i<MG_MATERIAL_COUNT;i++){
  const MGAssetMaterial*m=mg_materials+i;LFNativeShader*s=shaders+i;s->id=-(148470+(int)i);s->kind=m->kind;s->flags=m->flags;s->b6=m->b6;s->b7=m->b7;s->illumination=m->illumination;s->b16=m->b16;cp(s->rgba,m->colors,12);LFNativePass*p=passes[i];p[0].textured=p[0].blend=1;uint64_t alpha=((m->flags&1)?2u:1u)*4u|0x40u;
  if(m->kind==1){p[0].texture_pass=1;p[0].test=(m->flags&128)?0x77000:(m->flags&4)?0x737eb:0x717eb;p[0].alpha=(m->flags&128)?0x54:alpha;p[1]=p[0];p[1].texture_pass=0;p[1].color=1;p[1].test=(m->flags&128)?0x57000:0x51001;p[1].alpha=(m->flags&128)?0x58:0x48;p[1].fog_black=1;s->pass_count=2;}
  else if(m->kind==2||m->kind==3)s->pass_count=0;
  else{p[0].test=(((m->kind==0)?0x7eb:0x7e1)|((m->flags&4)?0x13000:0x11000)|((m->kind==0)?0x60000:0x20000));p[0].alpha=alpha;s->pass_count=1;}
  vec(&s->passes,p,(size_t)s->pass_count*sizeof(*p));
 }materials_ready=true;
}
static bool make_glob(LFNativeGlob*g,const MGAssetGroup*s,unsigned bones){
 z(g,sizeof(*g));g->source_group=-1;g->meshk=s->kind;g->rp=s->rp;g->bone_count=bones;g->mesh_flags=s->mesh_flags;g->rtck=-1;g->name=s->tag;g->hidden=s->hidden;g->group_flags=s->hidden?0x800:0;g->owner=-1;g->draw=1;g->radius=700;g->mrd=100000;g->spec=-1;g->template_index=-1;g->u14=s->cel_color;cp(g->center,s->center,12);ident(g->matrix);
 if(!alloc(&g->bones,bones*sizeof(LFNativeBone),0))return false;LFNativeBone*b=g->bones.begin;for(unsigned i=0;i<bones;i++){b[i].oid=-148480;b[i].bone=i;}
 if(!alloc(&g->vertices,(size_t)s->vertex_count*72,blob(MG_VERTICES_OFFSET+s->first_vertex*72))||!alloc(&g->indices,(size_t)s->index_count*4,blob(MG_INDICES_OFFSET+s->first_index*4))||!alloc(&g->subglobs,(size_t)s->draw_count*sizeof(LFNativeSubglob),0)||!alloc(&g->subcels,(size_t)s->cel_count*sizeof(MGSubcel),0))return false;
 LFNativeSubglob*sub=g->subglobs.begin;for(unsigned i=0;i<s->draw_count;i++){const MGAssetDraw*d=mg_draws+s->first_draw+i;sub[i].shader=shaders+d->material;sub[i].flags=d->flags;sub[i].batch=d->batch;sub[i].first_vertex=d->first_vertex;sub[i].vertex_count=d->vertex_count;sub[i].first_index=d->first_index;sub[i].index_count=d->index_count;}
 MGSubcel*c=g->subcels.begin;for(unsigned i=0;i<s->cel_count;i++){const MGAssetCel*d=mg_cels+s->first_cel+i;c[i].count=d->slot_count;cp(c[i].slots,d->slots,4);if(!alloc(&c[i].positions,(size_t)d->position_count*12,blob(MG_CEL_POSITIONS_OFFSET+d->first_position*12))||!alloc(&c[i].weights,d->weight_count,blob(MG_CEL_WEIGHTS_OFFSET+d->weight_offset))||!alloc(&c[i].edges,d->edge_count,blob(MG_CEL_EDGES_OFFSET+d->edge_offset)))return false;}return true;
}
static bool make_prop(unsigned index){
 MGRenderProp*r=props+index;if(r->alo)return true;const MGAssetProp*s=mg_props+index;
 LFNativeVec fresh={0};if(!alloc(&fresh,s->group_count*sizeof(LFNativeGlob),0))return false;LFNativeGlob*g=fresh.begin;bool ok=true;for(unsigned k=0;k<s->group_count;k++)if(!make_glob(g+k,mg_groups+s->first_group+k,s->bones)){ok=false;break;}
 void*p=0;if(ok)native_factory(&p,&dummy,1,-148480-index);LFNativeGlobset*gs=p?P(p,0x230):0;LFNativeXF*x=root_xf(p);
 if(!gs||!x||nvec(&gs->globs,sizeof(*g))!=1){for(unsigned k=0;k<s->group_count;k++)drop_glob(g+k);release(&fresh);if(p)native_alo_delete(p);return false;}
 drop_glob(gs->globs.begin);release(&gs->globs);gs->globs=fresh;gs->flags|=1ull<<32;P(gs,0)=p;F(gs,12)=F(gs,16)=F(gs,20)=0;F(gs,24)=1200;B(gs,8)=0;r->alo=p;F(p,0x224)=0;B(p,0x92)=0;
 for(unsigned k=0;k<s->bones;k++){ident(r->xf[k].mat);ident(r->xf[k].world);ident(r->xf[k].load);r->binds[k].xf=r->xf+k;ident(r->binds[k].bind);}
 for(unsigned k=0;k<s->group_count;k++)vec(r->inner+k,r->binds,s->bones*sizeof(LFNativeBind));vec(&r->outer,r->inner,s->group_count*sizeof(LFNativeVec));return true;
}
bool mg_model_ready(void*root){
 if(!owner_ok(root))return false;if(!asset_state){asset_state=validate()?1:-1;if(asset_state<0)game_log("Carmelita magnet: original pole data rejected; gadget stays unequipped.\n");}if(asset_state<0)return false;init_materials();
 for(unsigned i=0;i<3;i++){if(!make_prop(i)){mg_model_hide();return false;}MGRenderProp*r=props+i;uint32_t serial=U(world_ptr,0);if(!r->bound||r->world!=world_ptr||r->serial!=serial){native_set_bindings(r->alo,&r->outer);r->world=world_ptr;r->serial=serial;r->bound=true;}}
 /* These persistent render-only ALOs never grow the native world's class
  * lists. Queue their first scene insertion only after all three are ready.
  * The shared simulation-start consumer handles it without setting the
  * immediate character-change flag during this input/render callback. */
 if(!scene_requested){scene_requested=true;ob_request_scene();}
 return true;
}
static const MGAssetClip *clip_def(int oid){for(unsigned i=0;i<MG_CLIP_COUNT;i++)if((int)mg_clips[i].oid==oid)return mg_clips+i;return 0;}
static bool sample(int oid,float age,float pal[21][16],float tip[3]){
 const MGAssetClip*c=clip_def(oid);if(!c||!fin(age)||age<0||age>86400)return false;if(c->loop)age-=((int)(age/c->duration))*c->duration;else if(age>c->duration)age=c->duration;
 float f=age*60;unsigned a=(unsigned)f;if(a>=c->frames)a=c->frames-1;unsigned b=a+1<c->frames?a+1:a;float w=b==a?0:f-a;
 const float*x=blob(c->skin_offset+(size_t)a*21*64),*y=blob(c->skin_offset+(size_t)b*21*64);if(pal)for(int k=0;k<21;k++)for(int j=0;j<16;j++)pal[k][j]=x[k*16+j]+w*(y[k*16+j]-x[k*16+j]);
 x=blob(c->tip_offset+a*12);y=blob(c->tip_offset+b*12);for(int j=0;j<3;j++)tip[j]=x[j]+w*(y[j]-x[j]);return true;
}
static bool mount(void *root,float out[16]){if(!owner_ok(root)||!mg_rig_mount(root,out))return false;for(int j=0;j<16;j++)if(!fin(out[j]))return false;return true;}
bool mg_model_tip(void *root,int clip,float age,float dt,float tip[3],float velocity[3]){
 if(!tip||!velocity)return false;float m[16],local[3];if(!mount(root,m)||!sample(clip,age,0,local))return false;point(tip,m,local);if(!fin3(tip))return false;
 bool same=last_tip.valid&&last_tip.world==world_ptr&&last_tip.serial==U(world_ptr,0)&&last_tip.owner==root;
 if(same&&last_tip.frame==native_frame){cp(velocity,last_tip.velocity,12);return true;}
 for(int j=0;j<3;j++)velocity[j]=same&&last_tip.frame+1==native_frame&&fin(dt)&&dt>1e-5f&&dt<.25f?(tip[j]-last_tip.tip[j])/dt:0;
 if(!fin3(velocity))z(velocity,12);last_tip.world=world_ptr;last_tip.serial=U(world_ptr,0);last_tip.owner=root;last_tip.frame=native_frame;last_tip.valid=true;cp(last_tip.tip,tip,12);cp(last_tip.velocity,velocity,12);return true;
}
static void place(unsigned index,const float m[16],float fade){MGRenderProp*r=props+index;LFNativeXF*x=root_xf(r->alo);if(!x)return;cp(x->mat,m,64);cp(x->world,m,64);F(r->alo,0x224)=fade;B(r->alo,0x92)=0;r->visible=fade>.001f;}
void mg_model_update(void *root,int clip,float age,const float lure[3],const float direction[3],bool visible){
 float m[16],pal[21][16],local[3],tip[3];if(!visible||!lure||!direction||!fin3(lure)||!fin3(direction)||!mg_model_ready(root)||!mount(root,m)||!sample(clip,age,pal,local)){mg_model_hide();return;}
 for(int k=0;k<21;k++)mul(props[0].xf[k].world,m,pal[k]);place(0,m,1);point(tip,m,local);
 /* Source fishing3.cpp: magnet X axis follows lure direction; Y is owner
  * forward cross X. A finite alternate axis covers the parallel case. */
 float lm[16],x[3],y[3],z_[3],up[3];ident(lm);cp(x,direction,12);if(!norm(x)){x[0]=x[1]=0;x[2]=-1;}
 LFNativeXF*ox=root_xf(root);if(ox)cp(up,ox->world,12);else{up[0]=1;up[1]=up[2]=0;}cross(y,up,x);if(!norm(y)){up[0]=up[1]=0;up[2]=1;cross(y,up,x);if(!norm(y)){up[0]=0;up[1]=1;up[2]=0;cross(y,up,x);norm(y);}}cross(z_,x,y);
 cp(lm,x,12);cp(lm+4,y,12);cp(lm+8,z_,12);cp(lm+12,lure,12);cp(props[1].xf[0].world,lm,64);place(1,lm,1);
 /* Exact native attachment at the back of the magnet and original line
  * geometry along localZ. Camera basis keeps the flat source line facing
  * the viewer in the target renderer. It remains independent of rod length. */
 float end[3],d[3],n[3],view[3]={fx_camera[0],fx_camera[1],fx_camera[2]},line[16],back[3]={-35,0,0};point(end,lm,back);for(int j=0;j<3;j++)d[j]=end[j]-tip[j];
 cross(n,view,d);if(!norm(n)){cp(view,fx_camera+3,12);cross(n,view,d);}
 if(norm(n)&&fin3(d)){cross(x,n,d);if(norm(x)){ident(line);for(int j=0;j<3;j++){line[j]=x[j];line[4+j]=n[j];line[8+j]=d[j]*.01f;line[12+j]=tip[j];}cp(props[2].xf[0].world,line,64);place(2,line,1);}else props[2].visible=false;}else props[2].visible=false;
 if(!props[2].visible&&props[2].alo)F(props[2].alo,0x224)=0;
}
void mg_model_hide(void){last_tip.valid=false;for(unsigned i=0;i<3;i++){MGRenderProp*r=props+i;r->visible=false;if(r->alo){F(r->alo,0x224)=0;B(r->alo,0x92)=0;}}}
void mg_model_append(void *vector){if(!world_ptr)return;for(unsigned i=0;i<3;i++){MGRenderProp*r=props+i;if(r->alo)native_emplace(vector,&r->alo);}}
bool mg_model_owns(const void *p){if(!p)return false;for(unsigned i=0;i<3;i++)if(props[i].alo==p)return true;return false;}
bool mg_model_visible(const void *p){if(!p||!world_ptr)return false;for(unsigned i=0;i<3;i++)if(props[i].alo==p)return props[i].visible&&props[i].bound&&props[i].world==world_ptr&&props[i].serial==U(world_ptr,0);return false;}
