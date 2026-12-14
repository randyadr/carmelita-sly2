/* Original Sly3 npc_ape geometry, indexed textures, cel packets and animation
 * palettes adapted to the verified native Sly2 renderer. Two bounded persistent
 * ALOs; no donor mission, AI or object scripts are registered. All initialized
 * pointers are established at runtime so the PE stays ASLR-safe. */
#include "officers.h"
#include "officer_fx.h"
#include "officer_audio.h"
#include "../hair/renderer_audit/lf_native.h"
/* Keep blob symbols local at compile time. Otherwise the GNU linker can
 * relax GOTPCRELX to absolute RVAs in the extracted patch, losing ImageBase. */
extern H const unsigned char officer_asset_blob[],officer_bullet_blob[];
#include "../officer_asset/native/officer_data.h"
#include "../officer_asset/native/officer_bullet.h"
extern H MS void *native_factory(void **,const void*,uint64_t,int);
extern H MS void native_alo_delete(void*);
extern H MS void native_set_bindings(const void*,const void*);
extern H int tri_paused;

typedef struct {LFNativeVec positions;int32_t count;uint8_t slots[4];LFNativeVec weights,edges;} OBSubcel;
_Static_assert(sizeof(OBSubcel)==80,"native cel packet");
typedef struct {uint32_t color;int16_t p[9];uint16_t pad;} OBFace;
_Static_assert(sizeof(OBFace)==24,"native procedural factory input");
static const OBFace dummy={0x80000000,{0,0,0,1,0,0,0,1,0},0};
typedef struct {
 void *alo,*shot;uint32_t serial;bool bound,visible,queued;
 int clip;float next[OFFICER_BONES][16],skin[OFFICER_BONES][16],from[OFFICER_BONES][16],world[16],muzzle[3];
 LFNativeXF xf[OFFICER_BONES];LFNativeBind binds[OFFICER_BONES];
 LFNativeVec inner[OFFICER_GROUP_COUNT],outer;
 OBVec3 shot_from,shot_to;float shot_time,shot_duration;
} OBRenderRig;
static OBRenderRig rigs[2];
static LFNativeShader shaders[OFFICER_MATERIAL_COUNT],bullet_shader;
static LFNativePass bullet_pass;static LFNativeTexture bullet_texture;
static LFNativeBitmap bullet_bitmap,*bullet_bitmap_ptr;static LFNativeClut bullet_clut,*bullet_clut_ptr;
static LFNativeVec bullet_pixels,bullet_colors;
static LFNativePass passes[OFFICER_MATERIAL_COUNT][3];
static LFNativeTexture textures[OFFICER_TEXTURESET_COUNT];
static LFNativeBitmap bitmaps[OFFICER_BMP_COUNT];
static LFNativeClut cluts[OFFICER_CLUT_COUNT];
static LFNativeVec pixel_vectors[OFFICER_BMP_COUNT],color_vectors[OFFICER_CLUT_COUNT];
static LFNativeBitmap *bitmap_ptrs[sizeof(officer_bmp_refs)/sizeof(officer_bmp_refs[0])];
static LFNativeClut *clut_ptrs[sizeof(officer_clut_refs)/sizeof(officer_clut_refs[0])];
static int asset_state;static bool materials_ready;
static const unsigned char nothrow_tag;
static void z(void*p,size_t n){unsigned char*d=p;for(size_t i=0;i<n;i++)d[i]=0;}
static void cp(void*d,const void*s,size_t n){unsigned char*a=d;const unsigned char*b=s;for(size_t i=0;i<n;i++)a[i]=b[i];}
static bool fin(float x){union{float f;uint32_t u;}v={x};return (v.u&0x7f800000u)!=0x7f800000u;}
static float sqrtf_(float x){float y;__asm__("sqrtss %1,%0":"=x"(y):"x"(x));return y;}
static void ident(float*m){for(int i=0;i<16;i++)m[i]=(i%5==0)?1.f:0.f;}
static void mul(float*r,const float*a,const float*b){float t[16];for(int c=0;c<4;c++)for(int i=0;i<4;i++){float v=0;for(int k=0;k<4;k++)v+=a[k*4+i]*b[c*4+k];t[c*4+i]=v;}cp(r,t,sizeof(t));}
static void vec(LFNativeVec*v,void*p,size_t n){v->begin=p;v->end=v->capacity=p?(unsigned char*)p+n:0;}
static size_t nvec(const LFNativeVec*v,size_t stride){uintptr_t b=(uintptr_t)v->begin,e=(uintptr_t)v->end,c=(uintptr_t)v->capacity;if(!b)return e||c?SIZE_MAX:0;if(e<b||c<e||(e-b)%stride)return SIZE_MAX;return (e-b)/stride;}
static bool alloc(LFNativeVec*v,size_t n,const void*data){if(!n){z(v,sizeof(*v));return true;}void*p=native_new(n,&nothrow_tag);if(!p)return false;if(data)cp(p,data,n);else z(p,n);vec(v,p,n);return true;}
static void release(LFNativeVec*v){if(v->begin)native_delete(v->begin,(uintptr_t)v->capacity-(uintptr_t)v->begin);z(v,sizeof(*v));}
static LFNativeXF *root_xf(void*p){if(!p)return 0;LFNativeVec*v=(void*)((unsigned char*)p+0x110);size_t n=nvec(v,sizeof(void*));return n&&n!=SIZE_MAX?((LFNativeXF**)v->begin)[0]:0;}
static bool range(uint32_t offset,size_t bytes){return offset<=OFFICER_ASSET_BYTES&&bytes<=OFFICER_ASSET_BYTES-offset;}
static const void *blob(uint32_t offset){return officer_asset_blob+offset;}
static void drop_glob(LFNativeGlob*g){
 OBSubcel*c=g->subcels.begin;size_t n=nvec(&g->subcels,sizeof(*c));if(n!=SIZE_MAX)for(size_t j=0;j<n;j++){release(&c[j].positions);release(&c[j].weights);release(&c[j].edges);}
 release(&g->subcels);release(&g->bones);release(&g->vertices);release(&g->indices);release(&g->subglobs);
}
static bool validate(void){
 if(OFFICER_BONES!=98||OFFICER_BONES>127||OFFICER_GROUP_COUNT!=51)return false;
 for(unsigned i=0;i<OFFICER_GROUP_COUNT;i++){
  const OfficerAssetGroup*g=officer_groups+i;
  if(g->kind>1||g->first_draw+g->draw_count>OFFICER_DRAW_COUNT||g->first_cel+g->cel_count>OFFICER_CEL_COUNT||
     !range(OFFICER_VERTICES_OFFSET+g->first_vertex*72,(size_t)g->vertex_count*72)||!range(OFFICER_INDICES_OFFSET+g->first_index*4,(size_t)g->index_count*4))return false;
  const LFNativeVertex*v=blob(OFFICER_VERTICES_OFFSET+g->first_vertex*72);const uint32_t*ix=blob(OFFICER_INDICES_OFFSET+g->first_index*4);
  for(unsigned j=0;j<g->vertex_count;j++){unsigned sum=0;for(int k=0;k<4;k++){if(v[j].bone[k]>=98)return false;sum+=v[j].weight[k];}if(sum!=255)return false;for(int k=0;k<3;k++)if(!fin(v[j].pos[k])||!fin(v[j].normal[k]))return false;}
  for(unsigned j=0;j<g->index_count;j++)if(ix[j]>=g->vertex_count)return false;
  for(unsigned j=0;j<g->draw_count;j++){const OfficerAssetDraw*d=officer_draws+g->first_draw+j;if(d->material>=OFFICER_MATERIAL_COUNT||d->first_vertex+d->vertex_count>g->vertex_count||d->first_index+d->index_count>g->index_count||d->index_count%3)return false;}
 }
 for(unsigned i=0;i<OFFICER_CEL_COUNT;i++){const OfficerAssetCel*c=officer_cels+i;
  if(c->slot_count<1||c->slot_count>4||c->weight_count!=c->position_count*c->slot_count||c->edge_count%4||!range(OFFICER_CEL_POSITIONS_OFFSET+c->first_position*12,c->position_count*12)||!range(OFFICER_CEL_WEIGHTS_OFFSET+c->weight_offset,c->weight_count)||!range(OFFICER_CEL_EDGES_OFFSET+c->edge_offset,c->edge_count))return false;
  for(unsigned k=0;k<c->slot_count;k++)if(c->slots[k]>=98)return false;
 }
 for(unsigned i=0;i<OFFICER_CLIP_COUNT;i++){const OfficerAssetClip*c=officer_clips+i;if(!fin(c->duration)||c->duration<=0||c->frames<2||!range(c->skin_offset,(size_t)c->frames*98*64)||!range(c->muzzle_offset,(size_t)c->frames*12))return false;const float*p=blob(c->skin_offset);for(size_t k=0;k<(size_t)c->frames*98*16;k++)if(!fin(p[k]))return false;}
 for(unsigned i=0;i<OFFICER_BMP_COUNT;i++){const OfficerAssetBmp*b=officer_bmps+i;if(!b->width||!b->height||!range(b->offset,b->bytes)||(b->psm!=19&&b->psm!=20&&b->psm!=0))return false;}
 for(unsigned i=0;i<OFFICER_CLUT_COUNT;i++){const OfficerAssetClut*c=officer_cluts+i;if(!c->count||c->count>256||c->bytes!=c->count*4||!range(c->offset,c->bytes))return false;}
 for(unsigned i=0;i<sizeof(officer_bmp_refs)/sizeof(officer_bmp_refs[0]);i++)if(officer_bmp_refs[i]>=OFFICER_BMP_COUNT)return false;
 for(unsigned i=0;i<sizeof(officer_clut_refs)/sizeof(officer_clut_refs[0]);i++)if(officer_clut_refs[i]>=OFFICER_CLUT_COUNT)return false;
 return true;
}
bool ob_asset_ready(void){if(!asset_state){asset_state=validate()?1:-1;if(asset_state<0)game_log("Carmelita Interpol: embedded source asset rejected; radio will not charge.\n");}return asset_state>0;}

/* The original indexed BMP/CLUT data retain both native lighting passes and
 * PS2 alpha. They are process-lifetime borrowed views, never registered with
 * the world's owning shader tables or freed as C++ shared objects. */
static void init_materials(void){
 if(materials_ready)return;
 for(unsigned i=0;i<OFFICER_BMP_COUNT;i++){const OfficerAssetBmp*s=officer_bmps+i;LFNativeBitmap*b=bitmaps+i;b->id=-(147100+(int)i);b->texture_kind=3;b->width=s->width;b->height=s->height;b->psm=s->psm;b->tbw=s->tbw;b->gs_bits=s->gsbit;b->bytes=s->bytes;vec(pixel_vectors+i,(void*)blob(s->offset),s->bytes);b->pixels=pixel_vectors+i;}
 for(unsigned i=0;i<OFFICER_CLUT_COUNT;i++){const OfficerAssetClut*s=officer_cluts+i;LFNativeClut*c=cluts+i;c->id=-(147200+(int)i);c->texture_kind=3;c->color_count=s->count;c->gs_bits=(s->flags>>16)&65535;vec(color_vectors+i,(void*)blob(s->offset),s->bytes);c->colors=color_vectors+i;}
 for(unsigned i=0;i<sizeof(officer_bmp_refs)/sizeof(officer_bmp_refs[0]);i++)bitmap_ptrs[i]=bitmaps+officer_bmp_refs[i];
 for(unsigned i=0;i<sizeof(officer_clut_refs)/sizeof(officer_clut_refs[0]);i++)clut_ptrs[i]=cluts+officer_clut_refs[i];
 for(unsigned i=0;i<OFFICER_TEXTURESET_COUNT;i++){const OfficerAssetTextureSet*s=officer_texture_sets+i;LFNativeTexture*t=textures+i;t->id=s->id;t->flags=s->flags;t->shader=shaders+s->material;vec(&t->bitmaps,bitmap_ptrs+s->first_bmp,s->bmp_count*sizeof(void*));vec(&t->cluts,clut_ptrs+s->first_clut,s->clut_count*sizeof(void*));vec(&shaders[s->material].textures,t,sizeof(*t));shaders[s->material].frame_count=s->bmp_count;}
 for(unsigned i=0;i<OFFICER_MATERIAL_COUNT;i++){
  const OfficerAssetMaterial*m=officer_materials+i;LFNativeShader*s=shaders+i;s->id=-(147300+(int)i);s->kind=m->kind;s->flags=m->flags;s->b6=m->b6;s->b7=m->b7;s->illumination=m->illumination;s->b16=m->b16;cp(s->rgba,m->colors,12);
  LFNativePass*p=passes[i];p[0].textured=p[0].blend=1;uint64_t alpha=((m->flags&1)?2u:1u)*4u|0x40u;
  if(m->kind==1){p[0].texture_pass=1;p[0].test=(m->flags&128)?0x77000:(m->flags&4)?0x737eb:0x717eb;p[0].alpha=(m->flags&128)?0x54:alpha;p[1]=p[0];p[1].texture_pass=0;p[1].color=1;p[1].test=(m->flags&128)?0x57000:0x51001;p[1].alpha=(m->flags&128)?0x58:0x48;p[1].fog_black=1;s->pass_count=2;}
  else if(m->kind==2||m->kind==3)s->pass_count=0;
  else {p[0].test=(((m->kind==0)?0x7eb:0x7e1)|((m->flags&4)?0x13000:0x11000)|((m->kind==0)?0x60000:0x20000));p[0].alpha=alpha;s->pass_count=1;}
  vec(&s->passes,p,(size_t)s->pass_count*sizeof(*p));
 }
 const OfficerAssetMaterial*bm=&officer_bullet_material;
 bullet_shader.id=-147400;bullet_shader.kind=bm->kind;bullet_shader.flags=bm->flags;bullet_shader.b6=bm->b6;bullet_shader.b7=bm->b7;bullet_shader.b16=bm->b16;bullet_shader.frame_count=bullet_shader.pass_count=1;cp(bullet_shader.rgba,bm->colors,12);
 bullet_pass.textured=bullet_pass.blend=1;bullet_pass.test=0x717eb;bullet_pass.alpha=0x44;vec(&bullet_shader.passes,&bullet_pass,sizeof(bullet_pass));
 bullet_bitmap.id=-147401;bullet_bitmap.texture_kind=3;bullet_bitmap.width=officer_bullet_bmp.width;bullet_bitmap.height=officer_bullet_bmp.height;bullet_bitmap.psm=officer_bullet_bmp.psm;bullet_bitmap.bytes=officer_bullet_bmp.bytes;bullet_bitmap.tbw=officer_bullet_bmp.tbw;bullet_bitmap.gs_bits=officer_bullet_bmp.gsbit;vec(&bullet_pixels,(void*)(officer_bullet_blob+OFFICER_BULLET_BMP_OFFSET),officer_bullet_bmp.bytes);bullet_bitmap.pixels=&bullet_pixels;
 bullet_clut.id=-147402;bullet_clut.texture_kind=3;bullet_clut.color_count=officer_bullet_clut.count;vec(&bullet_colors,(void*)(officer_bullet_blob+OFFICER_BULLET_CLUT_OFFSET),officer_bullet_clut.bytes);bullet_clut.colors=&bullet_colors;
 bullet_texture.id=OFFICER_BULLET_TEXTURE_ID;bullet_texture.flags=OFFICER_BULLET_TEXTURE_FLAGS;bullet_texture.shader=&bullet_shader;bullet_bitmap_ptr=&bullet_bitmap;bullet_clut_ptr=&bullet_clut;vec(&bullet_texture.bitmaps,&bullet_bitmap_ptr,sizeof(void*));vec(&bullet_texture.cluts,&bullet_clut_ptr,sizeof(void*));vec(&bullet_shader.textures,&bullet_texture,sizeof(bullet_texture));
 materials_ready=true;
}
static bool make_glob(LFNativeGlob*g,const OfficerAssetGroup*s){
 z(g,sizeof(*g));g->source_group=-1;g->meshk=s->kind;g->rp=s->rp;g->bone_count=98;g->mesh_flags=s->mesh_flags;g->rtck=-1;g->name=s->source;g->hidden=s->hidden;g->group_flags=s->hidden?0x800:0;g->owner=-1;g->draw=1;g->radius=600;g->mrd=100000;g->spec=-1;g->template_index=-1;g->u14=s->cel_color;cp(g->center,s->center,12);ident(g->matrix);
 if(!alloc(&g->bones,98*sizeof(LFNativeBone),0))return false;
 LFNativeBone*b=g->bones.begin;for(int i=0;i<98;i++){b[i].oid=-147001;b[i].bone=i;}
 if(!alloc(&g->vertices,(size_t)s->vertex_count*72,blob(OFFICER_VERTICES_OFFSET+s->first_vertex*72))||!alloc(&g->indices,(size_t)s->index_count*4,blob(OFFICER_INDICES_OFFSET+s->first_index*4))||!alloc(&g->subglobs,(size_t)s->draw_count*sizeof(LFNativeSubglob),0)||!alloc(&g->subcels,(size_t)s->cel_count*sizeof(OBSubcel),0))return false;
 LFNativeSubglob*sub=g->subglobs.begin;for(unsigned i=0;i<s->draw_count;i++){const OfficerAssetDraw*d=officer_draws+s->first_draw+i;sub[i].shader=shaders+d->material;sub[i].flags=d->flags;sub[i].batch=d->batch;sub[i].first_vertex=d->first_vertex;sub[i].vertex_count=d->vertex_count;sub[i].first_index=d->first_index;sub[i].index_count=d->index_count;}
 OBSubcel*c=g->subcels.begin;for(unsigned i=0;i<s->cel_count;i++){const OfficerAssetCel*d=officer_cels+s->first_cel+i;c[i].count=d->slot_count;cp(c[i].slots,d->slots,4);if(!alloc(&c[i].positions,(size_t)d->position_count*12,blob(OFFICER_CEL_POSITIONS_OFFSET+d->first_position*12))||!alloc(&c[i].weights,d->weight_count,blob(OFFICER_CEL_WEIGHTS_OFFSET+d->weight_offset))||!alloc(&c[i].edges,d->edge_count,blob(OFFICER_CEL_EDGES_OFFSET+d->edge_offset)))return false;}
 return true;
}
static void *create_actor(int id,const OBFace*data,size_t count){void*p=0;native_factory(&p,data,count,id);if(p)F(p,0x224)=0;return p;}
static void *make_bolt(int id){
 LFNativeGlob g;z(&g,sizeof(g));g.source_group=-1;g.meshk=0;g.rp=OFFICER_BULLET_RP;g.mesh_flags=OFFICER_BULLET_MESH_FLAGS;g.rtck=-1;g.owner=-1;g.draw=1;g.radius=500;g.mrd=100000;g.spec=-1;g.template_index=-1;ident(g.matrix);
 bool ok=alloc(&g.vertices,OFFICER_BULLET_VERTEX_COUNT*72,officer_bullet_blob+OFFICER_BULLET_VERTICES_OFFSET)&&alloc(&g.indices,OFFICER_BULLET_INDEX_COUNT*4,officer_bullet_blob+OFFICER_BULLET_INDICES_OFFSET)&&alloc(&g.subglobs,OFFICER_BULLET_DRAW_COUNT*sizeof(LFNativeSubglob),0);
 if(!ok){drop_glob(&g);return 0;}
 LFNativeSubglob*sub=g.subglobs.begin;for(int i=0;i<OFFICER_BULLET_DRAW_COUNT;i++){const OfficerAssetDraw*d=officer_bullet_draws+i;sub[i].shader=&bullet_shader;sub[i].flags=d->flags;sub[i].batch=d->batch;sub[i].first_vertex=d->first_vertex;sub[i].vertex_count=d->vertex_count;sub[i].first_index=d->first_index;sub[i].index_count=d->index_count;}
 void*p=create_actor(id,&dummy,1);LFNativeGlobset*gs=p?P(p,0x230):0;
 if(!gs||!root_xf(p)||nvec(&gs->globs,sizeof(g))!=1){drop_glob(&g);if(p)native_alo_delete(p);return 0;}
 LFNativeGlob*old=gs->globs.begin;drop_glob(old);*old=g;F(gs,24)=500;return p;
}
static bool make_rig(OBRenderRig*r,int i){
 if(r->alo&&r->shot)return true;
 if(!r->alo){
  LFNativeVec fresh={0};if(!alloc(&fresh,OFFICER_GROUP_COUNT*sizeof(LFNativeGlob),0))return false;LFNativeGlob*g=fresh.begin;bool ok=true;
  for(int k=0;k<OFFICER_GROUP_COUNT;k++)if(!make_glob(g+k,officer_groups+k)){ok=false;break;}
  void*p=ok?create_actor(-147010-i,&dummy,1):0;LFNativeGlobset*gs=p?P(p,0x230):0;LFNativeXF*x=root_xf(p);
  if(!gs||!x||nvec(&gs->globs,sizeof(*g))!=1){for(int k=0;k<OFFICER_GROUP_COUNT;k++)drop_glob(g+k);release(&fresh);if(p)native_alo_delete(p);return false;}
  LFNativeGlob*old=gs->globs.begin;drop_glob(old);release(&gs->globs);gs->globs=fresh;gs->flags|=1ull<<32;P(gs,0)=p;F(gs,12)=F(gs,16)=0;F(gs,20)=160;F(gs,24)=650;B(gs,8)=0;
  r->alo=p;r->clip=-1;r->shot_time=-1;ident(r->world);
  for(int k=0;k<98;k++){ident(r->skin[k]);ident(r->from[k]);ident(r->xf[k].mat);ident(r->xf[k].world);ident(r->xf[k].load);r->binds[k].xf=r->xf+k;ident(r->binds[k].bind);}
  for(int k=0;k<OFFICER_GROUP_COUNT;k++)vec(r->inner+k,r->binds,sizeof(r->binds));vec(&r->outer,r->inner,sizeof(r->inner));
 }
 if(!r->shot)r->shot=make_bolt(-147020-i);
 return r->alo&&r->shot;
}
static void bind_rig(OBRenderRig*r){uint32_t serial=world_ptr?U(world_ptr,0):0xffffffffu;if(!r->bound||serial!=r->serial){native_set_bindings(r->alo,&r->outer);r->serial=serial;r->bound=true;}}
bool ob_render_create(void){if(!ob_asset_ready()||!world_ptr)return false;init_materials();if(!make_rig(&rigs[0],0)||!make_rig(&rigs[1],1)){ob_render_hide();return false;}for(int i=0;i<2;i++)bind_rig(rigs+i);ob_fx_create();return true;}
float ob_clip_length(int i){return (unsigned)i<OFFICER_CLIP_COUNT?officer_clips[i].duration:0;}
float ob_walk_speed(void){return officer_clips[1].speed;}
float ob_attack_hit_time(void){return officer_shot_times[0];}
float ob_attack_range(void){return 1000;}
static void sample(int clip,float age,float out[98][16],float muzzle[3]){
 const OfficerAssetClip*c=officer_clips+clip;if(!fin(age)||age<0)age=0;if(c->loop){age-=((int)(age/c->duration))*c->duration;}else if(age>c->duration)age=c->duration;
 float f=age*60;unsigned a=(unsigned)f;if(a>=c->frames)a=c->frames-1;unsigned b=a+1<c->frames?a+1:a;float w=b==a?0:f-a;
 const float*x=blob(c->skin_offset+(size_t)a*98*64),*y=blob(c->skin_offset+(size_t)b*98*64);
 for(int k=0;k<98;k++)for(int j=0;j<16;j++)out[k][j]=x[k*16+j]+w*(y[k*16+j]-x[k*16+j]);
 x=blob(c->muzzle_offset+a*12);y=blob(c->muzzle_offset+b*12);for(int j=0;j<3;j++)muzzle[j]=x[j]+w*(y[j]-x[j]);
}
static void shot_update(OBRenderRig*r){
 if(!r->shot)return;F(r->shot,0x224)=0;float age=F(clock_state,0)-r->shot_time;if(r->shot_time<0||!fin(age)||age<0||age>=r->shot_duration)return;
 OBVec3 d={r->shot_to.x-r->shot_from.x,r->shot_to.y-r->shot_from.y,r->shot_to.z-r->shot_from.z};float length=sqrtf_(d.x*d.x+d.y*d.y+d.z*d.z);if(length<1)return;
 float h=age/r->shot_duration;float m[16];ident(m);m[0]=d.x/length;m[1]=d.y/length;m[2]=d.z/length;float xy=sqrtf_(m[0]*m[0]+m[1]*m[1]);if(xy<.001f){m[4]=1;m[5]=m[6]=0;}else{m[4]=-m[1]/xy;m[5]=m[0]/xy;m[6]=0;}m[8]=m[1]*m[6]-m[2]*m[5];m[9]=m[2]*m[4]-m[0]*m[6];m[10]=m[0]*m[5]-m[1]*m[4];m[12]=r->shot_from.x+d.x*h;m[13]=r->shot_from.y+d.y*h;m[14]=r->shot_from.z+d.z*h;
 /* Grow only the trailing X extent after the bolt leaves its authored muzzle. */
 float trail=h*length/400.3516f;if(trail>1)trail=1;for(int k=0;k<3;k++)m[k]*=trail;
 LFNativeXF*x=root_xf(r->shot);if(x){cp(x->mat,m,64);cp(x->world,m,64);F(r->shot,0x224)=1;}
}
static void flight_jets(OBRenderRig*r,int clip,float age){
 /* Match the original clip visibility events. Takeoff has no jet-enable
  * event; the flight loop enables both tags and landing hides them at8/60. */
 bool on=clip==5||(clip==6&&fin(age)&&age>=0&&age<OFFICER_LANDING_JETS_OFF_TIME);
 LFNativeGlobset*gs=r->alo?P(r->alo,0x230):0;
 if(!gs||nvec(&gs->globs,sizeof(LFNativeGlob))!=OFFICER_GROUP_COUNT)return;
 LFNativeGlob*g=gs->globs.begin;
 for(unsigned k=0;k<OFFICER_JET_GROUP_COUNT;k++){
  unsigned j=officer_jet_groups[k];if(j>=OFFICER_GROUP_COUNT)continue;
  g[j].hidden=on?0:officer_groups[j].hidden;
  if(g[j].hidden)g[j].group_flags|=0x800;else g[j].group_flags&=~0x800u;
 }
}
void ob_render_pose(int index,OBVec3 p,float heading,int clip,float age,float blend,float fade){
 if((unsigned)index>=2||(unsigned)clip>=OFFICER_CLIP_COUNT||!fin(p.x)||!fin(p.y)||!fin(p.z)||!fin(heading))return;OBRenderRig*r=rigs+index;if(!r->alo)return;bind_rig(r);
 if(r->clip!=clip){cp(r->from,r->skin,sizeof(r->from));if(r->clip<0)blend=1;r->clip=clip;}
 flight_jets(r,clip,age);
 if(!fin(blend)||blend<0)blend=0;if(blend>1)blend=1;blend=blend*blend*(3-2*blend);float muzzle[3];sample(clip,age,r->next,muzzle);
 ident(r->world);float c=native_cos(heading),s=native_sin(heading);r->world[0]=c;r->world[1]=s;r->world[4]=-s;r->world[5]=c;r->world[12]=p.x;r->world[13]=p.y;r->world[14]=p.z;
 for(int k=0;k<98;k++){for(int j=0;j<16;j++)r->skin[k][j]=r->from[k][j]+blend*(r->next[k][j]-r->from[k][j]);mul(r->xf[k].world,r->world,r->skin[k]);}
 LFNativeXF*x=root_xf(r->alo);if(x){cp(x->mat,r->world,64);cp(x->world,r->world,64);}if(!fin(fade)||fade<0)fade=0;if(fade>1)fade=1;F(r->alo,0x224)=fade;r->visible=fade>.001f;
 /* Only the two model roots participate in sight checks. No effect or
  * alternate player is inserted into world-owned actor or physics lists. */
 B(r->alo,0x92)=r->visible?1:0;
 ob_fx_pose(index,r->world,r->skin,clip,fade);
 ob_audio_update(index,clip==5&&!tri_paused&&F(clock_state,4)>0.f,p,fade);
 for(int j=0;j<3;j++)r->muzzle[j]=r->world[12+j]+r->world[j]*muzzle[0]+r->world[4+j]*muzzle[1]+r->world[8+j]*muzzle[2];
 if(r->queued){r->queued=false;r->shot_from=(OBVec3){r->muzzle[0],r->muzzle[1],r->muzzle[2]};OBVec3 d={r->shot_to.x-r->shot_from.x,r->shot_to.y-r->shot_from.y,r->shot_to.z-r->shot_from.z};/* At point-blank range the destination can already lie behind
   * the authored attachment. Suppress only that backward visual. */
  if(c*d.x+s*d.y<=0){r->shot_time=-1;shot_update(r);return;}
  r->shot_duration=sqrtf_(d.x*d.x+d.y*d.y+d.z*d.z)/6500.f;if(r->shot_duration<.045f)r->shot_duration=.045f;if(r->shot_duration>.18f)r->shot_duration=.18f;r->shot_time=F(clock_state,0);}
 shot_update(r);
}
void ob_render_shot(int index,OBVec3 destination){if((unsigned)index>=2||!fin(destination.x)||!fin(destination.y)||!fin(destination.z))return;OBRenderRig*r=rigs+index;r->shot_to=destination;r->queued=true;}
void ob_render_hide(void){ob_audio_stop_all();ob_fx_hide();for(int i=0;i<2;i++){OBRenderRig*r=rigs+i;r->visible=false;r->queued=false;r->shot_time=-1;r->clip=-1;if(r->alo){B(r->alo,0x92)=0;F(r->alo,0x224)=0;flight_jets(r,0,0);}if(r->shot)F(r->shot,0x224)=0;}}
void ob_render_append(void*vector){for(int i=0;i<2;i++){OBRenderRig*r=rigs+i;if(r->alo){native_emplace(vector,&r->alo);if(r->shot)native_emplace(vector,&r->shot);}}ob_fx_append(vector);}
bool ob_render_owns(const void*p){if(!p)return false;for(int i=0;i<2;i++)if(p==rigs[i].alo||p==rigs[i].shot)return true;return ob_fx_owns(p);}
bool ob_render_visible(const void*p){for(int i=0;i<2;i++){const OBRenderRig*r=rigs+i;if(p==r->alo)return r->visible;if(p==r->shot)return r->visible&&F(r->shot,0x224)>.001f;}return ob_fx_visible(p);}

void*ob_officer_root(int i){
 if((unsigned)i>=2||!world_ptr)return 0;
 OBRenderRig*r=rigs+i;
 return r->visible&&r->bound&&r->serial==U(world_ptr,0)?r->alo:0;
}
