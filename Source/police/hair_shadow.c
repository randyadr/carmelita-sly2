/* v1484: bounded shadow-only proxies for dense selected hairstyles.
 * All buffers belong to the native cached GLOBSET. No saved actor pointer,
 * frame hook, extra physics palette, renderer global, or shared body mesh is
 * mutated. Proxy vertices sample the exact active SUBCEL surface and palette;
 * dense curls/waves/blowout use baked reduced topology, never the visible mesh.
 * native type-2 records use the same OA,E0,E1,OB order with indices doubled.
 * Audited against 1482 game image, not the newer engine's extended GLOB ABI.
 */
#include "hair_shadow.h"
#define H __attribute__((visibility("hidden")))
extern LF_MS void hs_previous_apply(void*,void*,void*,int);
extern LF_MS void *native_new(size_t,const void*);
extern LF_MS void native_delete(void*,size_t);
extern LF_MS int game_log(const char*,...);
extern H unsigned char native_pup[];

typedef struct { LFNativeVec positions;int32_t count;uint8_t slots[4];LFNativeVec weights,edges; } HSSubcel;
typedef struct {
 void *shader;LFNativeVec positions,position_indices,masks,records;
 uint8_t slots[4];int32_t count;LFNativeVec weights;
} HSSubfx;
typedef struct {LFNativeGlob glob;LFNativeVec bindings;} HSPrepared;
_Static_assert(sizeof(HSSubcel)==80,"1482 SUBCEL");
_Static_assert(sizeof(HSSubfx)==136,"1482 SUBFX (not 144)");
_Static_assert(offsetof(HSSubfx,count)==108,"native type2 cw");
_Static_assert(offsetof(HSSubfx,weights)==112,"native type2 weights");
#define HS_MAX_GROUPS 2048u
#define HS_MAX_ACTIVE 32u
#define HS_MAX_CELS 4096u
#define HS_MAX_VERTICES 256u
#define HS_MAX_RECORDS 262144u
#define HS_MAX_PACKETS 8192u
#include "hair_shadow_proxy_data.h"
static const unsigned char nothrow_tag;
static unsigned warnings;
static void zero(void *p,size_t n){unsigned char *d=p;for(size_t i=0;i<n;i++)d[i]=0;}
static void copy(void *p,const void *q,size_t n){unsigned char *d=p;const unsigned char *s=q;for(size_t i=0;i<n;i++)d[i]=s[i];}
static size_t count(const LFNativeVec *v,size_t stride){
 uintptr_t b=(uintptr_t)v->begin,e=(uintptr_t)v->end,c=(uintptr_t)v->capacity;
 if(!b)return e||c?SIZE_MAX:0;
 if(e<b||c<e||(e-b)%stride)return SIZE_MAX;
 return (e-b)/stride;
}
static int finitef(float x){union{float f;uint32_t u;}a={x};return (a.u&0x7f800000u)!=0x7f800000u;}
static int alloc(LFNativeVec *v,size_t bytes){
 if(!bytes){zero(v,sizeof(*v));return 1;}
 void *p=native_new(bytes,&nothrow_tag);if(!p)return 0;zero(p,bytes);
 v->begin=p;v->end=v->capacity=(unsigned char*)p+bytes;return 1;
}
static void release(LFNativeVec *v){if(v->begin)native_delete(v->begin,(uintptr_t)v->capacity-(uintptr_t)v->begin);zero(v,sizeof(*v));}
static int clone(LFNativeVec *out,const LFNativeVec *in,size_t stride,size_t limit){
 size_t n=count(in,stride);if(n==SIZE_MAX||n>limit||!alloc(out,n*stride))return 0;
 if(n)copy(out->begin,in->begin,n*stride);return 1;
}
static void dispose(HSPrepared *p){
 HSSubfx *f=p->glob.subfx.begin;size_t n=count(&p->glob.subfx,sizeof(*f));
 if(n!=SIZE_MAX)for(size_t i=0;i<n;i++){release(&f[i].positions);release(&f[i].position_indices);release(&f[i].masks);release(&f[i].records);release(&f[i].weights);}
 release(&p->glob.subfx);release(&p->glob.bones);release(&p->bindings);zero(p,sizeof(*p));
}
static int shown(const LFNativeGlob *g){return !g->hidden&&!(g->group_flags&0x800u);}
#include "hair_rig_signature.h"
/* The original shared head/ponytail shadow uses head46 and tail69/72. The
 * museum donor proves that these two chain joints drive only ponytail faces.
 * Match the complete live rig and parent links, then use actual XF identity;
 * never infer hair from a shared mesh tag or erase the whole head caster. */
static int pony_bones(void *root,void *out[2]){
 const LFNativeVec *v=(const LFNativeVec*)((const unsigned char*)root+0x110);
 if(count(v,sizeof(void*))!=105)return 0;void **a=v->begin;
 for(unsigned i=0;i<105;i++){
  const unsigned char*x=a[i];if(!x)return 0;int parent=hs_carm_rig[i].parent;
  if(*(const int32_t*)(x+0xe0)!=hs_carm_rig[i].kind||*(const int32_t*)(x+0xe4)!=hs_carm_rig[i].tag)return 0;
  void *actual=*(void*const*)(x+0xd8);
  if(parent>=0){if(actual!=a[parent])return 0;}
  else if(actual){
   /* A live puppet can be bolted to an external placement XF. Every internal
    * parent still has to match; never admit a cyclic root-to-child link. */
   for(unsigned j=0;j<105;j++)if(actual==a[j])return 0;
  }
 }
 out[0]=a[69];out[1]=a[72];return 1;
}
static void fx_release(HSSubfx *f){release(&f->positions);release(&f->position_indices);release(&f->masks);release(&f->records);release(&f->weights);zero(f,sizeof(*f));}
typedef struct {HSSubfx fx;uint32_t group,packet;size_t removed;} HSTrim;
static int face_distinct(const uint8_t *e){return e[0]/2!=e[1]/2&&e[1]/2!=e[2]/2&&e[2]/2!=e[0]/2;}
/* One kept triangle encoded as OA,E0,E1,OA. The second triangle in that edge
 * is the same face; the native renderer's existing face set eliminates it.
 * Repacking drops unused old-tail positions as well as the face records, so
 * the old tail cannot inflate the native caster's lighting bounds. */
static int trim_fx(HSSubfx *out,const HSSubfx *in,const LFNativeVec *bind,void *const pony[2],size_t *removed){
 zero(out,sizeof(*out));*removed=0;size_t nv=count(&in->positions,12),nr=count(&in->records,4),nb=count(bind,72),nw=count(&in->weights,1);
 if(!nv||nv>256||!nr||nr>HS_MAX_RECORDS||in->count<1||in->count>4||nb>127||nw!=nv*(size_t)in->count)return 1;
 const LFNativeBind*b=bind->begin;const uint8_t*w=in->weights.begin,*r=in->records.begin;uint8_t hair[256];zero(hair,sizeof(hair));
 for(int j=0;j<in->count;j++){
  if(in->slots[j]>=nb)return 0;void*x=b[in->slots[j]].xf;
  if(x==pony[0]||x==pony[1])for(size_t v=0;v<nv;v++)if(w[v*in->count+j])hair[v]=1;
 }
 size_t kept=0;uint8_t used[128];zero(used,sizeof(used));
 for(size_t i=0;i<nr;i++)for(unsigned face=0;face<2;face++){
  const uint8_t*e=r+4*i+face;unsigned a=e[0]/2,bb=e[1]/2,c=e[2]/2;
  if(a>=nv||bb>=nv||c>=nv)return 0;if(!face_distinct(e))continue;
  if(hair[a]||hair[bb]||hair[c])(*removed)++;else{kept++;used[a]=used[bb]=used[c]=1;}
 }
 if(!*removed)return 1;int16_t map[128];size_t n=0;for(unsigned i=0;i<128;i++)map[i]=used[i]?(int16_t)n++:-1;
 out->shader=in->shader;out->count=in->count;copy(out->slots,in->slots,4);
 if(!alloc(&out->positions,n*12)||!alloc(&out->weights,n*in->count)||!alloc(&out->records,kept*4)){fx_release(out);return 0;}
 float*p=out->positions.begin;uint8_t*ow=out->weights.begin,*oe=out->records.begin;const float*ip=in->positions.begin;
 for(unsigned i=0;i<128;i++)if(map[i]>=0){copy(p+3*map[i],ip+i*3,12);copy(ow+map[i]*in->count,w+i*in->count,in->count);}
 size_t k=0;for(size_t i=0;i<nr;i++)for(unsigned face=0;face<2;face++){
  const uint8_t*e=r+4*i+face;unsigned a=e[0]/2,bb=e[1]/2,c=e[2]/2;
  if(!face_distinct(e)||hair[a]||hair[bb]||hair[c])continue;
  oe[k++]=(uint8_t)(map[a]*2);oe[k++]=(uint8_t)(map[bb]*2);oe[k++]=(uint8_t)(map[c]*2);oe[k++]=(uint8_t)(map[a]*2);
 }
 return 1;
}
static void trims_dispose(LFNativeVec *v){HSTrim*t=v->begin;size_t n=count(v,sizeof(*t));if(n!=SIZE_MAX)for(size_t i=0;i<n;i++)fx_release(&t[i].fx);release(v);}
static int prepare_trims(LFNativeVec *out,const LFNativeGlob *g,const LFNativeVec *b,size_t n,void *const pony[2]){
 zero(out,sizeof(*out));size_t max=0;
 for(size_t i=0;i<n;i++)if(g[i].meshk==2&&shown(g+i)){
  size_t nf=count(&g[i].subfx,sizeof(HSSubfx));if(nf>HS_MAX_PACKETS-max)return 0;max+=nf;
 }
 if(!alloc(out,max*sizeof(HSTrim)))return 0;HSTrim*t=out->begin;size_t used=0;
 for(size_t i=0;i<n;i++)if(g[i].meshk==2&&shown(g+i)){
  const HSSubfx*f=g[i].subfx.begin;size_t nf=count(&g[i].subfx,sizeof(HSSubfx));
  for(size_t j=0;j<nf;j++){
   HSTrim*cur=t+used;cur->group=(uint32_t)i;cur->packet=(uint32_t)j;
   if(!trim_fx(&cur->fx,f+j,b+i,pony,&cur->removed)){trims_dispose(out);return 0;}if(cur->removed)used++;
  }
 }
 out->end=(unsigned char*)out->begin+used*sizeof(*t);return 1;
}
/* Each output packet keeps at most 128 vertices. Even input contour packets
 * with byte indices above 127 are repacked, never truncated/wrapped. A whole
 * edge and both adjacent faces stay together in the output packet. */
static int cel_valid(const HSSubcel *c,unsigned bones,size_t *nv,size_t *nr){
 *nv=count(&c->positions,12);*nr=count(&c->edges,4);size_t nw=count(&c->weights,1);
 if(!*nv||*nv>HS_MAX_VERTICES||!*nr||*nr>HS_MAX_RECORDS||nw==SIZE_MAX||c->count<0||c->count>4)return 0;
 if(bones){if(c->count<1||nw!=*nv*(size_t)c->count)return 0;for(int j=0;j<c->count;j++)if(c->slots[j]>=bones)return 0;}
 else if(c->count||nw)return 0;
 const float *pos=c->positions.begin;for(size_t i=0;i<*nv*3;i++)if(!finitef(pos[i]))return 0;
 const uint8_t *e=c->edges.begin;for(size_t i=0;i<*nr*4;i++)if(e[i]>=*nv)return 0;
 if(bones){const uint8_t *w=c->weights.begin;for(size_t i=0;i<*nv;i++){unsigned sum=0;for(int j=0;j<c->count;j++)sum+=w[i*c->count+j];if(sum!=255)return 0;}}
 return 1;
}
static size_t packet_end(const uint8_t *edges,size_t first,size_t total,int16_t map[256],uint8_t reverse[128],size_t *vertices){
 for(size_t i=0;i<256;i++)map[i]=-1;*vertices=0;size_t end=first;
 for(;end<total;end++){
  const uint8_t *e=edges+end*4;unsigned add=0;
  for(int j=0;j<4;j++){int seen=map[e[j]]>=0;for(int k=0;k<j;k++)if(e[k]==e[j])seen=1;if(!seen)add++;}
  if(*vertices+add>128)break;
  for(int j=0;j<4;j++)if(map[e[j]]<0){map[e[j]]=(int16_t)*vertices;reverse[(*vertices)++]=e[j];}
 }
 return end;
}
static int prepare_full(HSPrepared *out,const LFNativeGlob *cel,const LFNativeVec *binding,const LFNativeGlob *shadow,void *shader){
 zero(out,sizeof(*out));size_t nc=count(&cel->subcels,sizeof(HSSubcel));
 size_t bones=count(&cel->bones,sizeof(LFNativeBone)),nb=count(binding,sizeof(LFNativeBind));
 if(!nc||nc>HS_MAX_CELS||bones>127||nb!=bones||cel->bone_count!=(int)bones||!shader)return 0;
 const LFNativeBind *bind=binding->begin;
 for(size_t i=0;i<nb;i++){if(!bind[i].xf)return 0;for(int k=0;k<16;k++)if(!finitef(bind[i].bind[k]))return 0;}
 const HSSubcel *src=cel->subcels.begin;size_t packets=0,totalrecords=0;
 for(size_t i=0;i<nc;i++){
  size_t nv,nr;if(!cel_valid(src+i,(unsigned)bones,&nv,&nr)||nr>HS_MAX_RECORDS-totalrecords)return 0;totalrecords+=nr;
  for(size_t first=0;first<nr;){int16_t map[256];uint8_t rev[128];size_t n;
   size_t end=packet_end(src[i].edges.begin,first,nr,map,rev,&n);if(end<=first||++packets>HS_MAX_PACKETS)return 0;first=end;
  }
 }
 /* Copy scalar draw/attachment semantics only; all vectors are owned fresh.
  * Matrix and palette are those of the visible hair, never of the old tail. */
 copy(&out->glob,cel,96);copy((unsigned char*)&out->glob+120,(const unsigned char*)cel+120,112);
 out->glob.meshk=2;out->glob.rp=shadow->rp;out->glob.mesh_flags=0;out->glob.saa=0;
 out->glob.source_group=-1;out->glob.rtck=-1;out->glob.hidden=0;out->glob.group_flags&=~0x800u;
 out->glob.draw=1;out->glob.template_index=-1;out->glob.history=0;out->glob.gpu=0;
 if(!clone(&out->glob.bones,&cel->bones,sizeof(LFNativeBone),127)||!clone(&out->bindings,binding,sizeof(LFNativeBind),127)||!alloc(&out->glob.subfx,packets*sizeof(HSSubfx))){dispose(out);return 0;}
 HSSubfx *fx=out->glob.subfx.begin;size_t k=0;
 for(size_t i=0;i<nc;i++){
  const HSSubcel *c=src+i;size_t nr=count(&c->edges,4);
  for(size_t first=0;first<nr;){int16_t map[256];uint8_t rev[128];size_t nv;size_t end=packet_end(c->edges.begin,first,nr,map,rev,&nv);HSSubfx *f=fx+k++;
   f->shader=shader;f->count=c->count;copy(f->slots,c->slots,4);
   if(!alloc(&f->positions,nv*12)||!alloc(&f->weights,nv*c->count)||!alloc(&f->records,(end-first)*4)){dispose(out);return 0;}
   const float *pos=c->positions.begin;float *dst=f->positions.begin;const uint8_t *w=c->weights.begin;uint8_t *dw=f->weights.begin,*de=f->records.begin;const uint8_t *e=c->edges.begin;
   for(size_t v=0;v<nv;v++){copy(dst+v*3,pos+rev[v]*3,12);for(int j=0;j<c->count;j++)dw[v*c->count+j]=w[rev[v]*c->count+j];}
   for(size_t j=first;j<end;j++)for(int a=0;a<4;a++)de[(j-first)*4+a]=(uint8_t)(2*map[e[j*4+a]]);
   first=end;
  }
 }
 return 1;
}
static uint32_t hash_bytes(uint32_t h,const void *ptr,size_t n){const uint8_t*p=ptr;for(size_t i=0;i<n;i++)h=(h^p[i])*16777619u;return h;}
static int prepare_proxy(HSPrepared *out,const LFNativeGlob *cel,const LFNativeVec *binding,const LFNativeGlob *shadow,void *shader,const HSProxyAsset *asset){
 zero(out,sizeof(*out));size_t nc=count(&cel->subcels,sizeof(HSSubcel)),bones=count(&cel->bones,sizeof(LFNativeBone));
 if(nc!=asset->source_packets||bones!=asset->bones||count(binding,sizeof(LFNativeBind))!=bones||cel->bone_count!=(int)bones||!shader)return 0;
 const LFNativeBind *bind=binding->begin;for(size_t i=0;i<bones;i++){if(!bind[i].xf)return 0;for(int j=0;j<16;j++)if(!finitef(bind[i].bind[j]))return 0;}
 /* A reference map is accepted only for the exact contour topology and skin
  * recipes it was prepared from. Positions can be natively scaled; they are
  * read live below. An unexpected dense stream never falls back to the costly
  * full contour caster. Failed preparation leaves the old caster untouched. */
 const HSSubcel *src=cel->subcels.begin;uint32_t hash=2166136261u;
 for(size_t i=0;i<nc;i++){
  size_t nv,nr;if(!cel_valid(src+i,(unsigned)bones,&nv,&nr))return 0;
  uint32_t fields[3]={(uint32_t)nv,(uint32_t)nr,(uint32_t)src[i].count};
  hash=hash_bytes(hash,fields,sizeof(fields));hash=hash_bytes(hash,src[i].slots,4);
  hash=hash_bytes(hash,src[i].weights.begin,nv*src[i].count);hash=hash_bytes(hash,src[i].edges.begin,nr*4);
 }
 if(hash!=asset->topology_hash)return 0;
 copy(&out->glob,cel,96);copy((unsigned char*)&out->glob+120,(const unsigned char*)cel+120,112);
 out->glob.meshk=2;out->glob.rp=shadow->rp;out->glob.mesh_flags=0;out->glob.saa=0;
 out->glob.source_group=-1;out->glob.rtck=-1;out->glob.hidden=0;out->glob.group_flags&=~0x800u;
 out->glob.draw=1;out->glob.template_index=-1;out->glob.history=0;out->glob.gpu=0;
 if(!clone(&out->glob.bones,&cel->bones,sizeof(LFNativeBone),127)||!clone(&out->bindings,binding,sizeof(LFNativeBind),127)||!alloc(&out->glob.subfx,asset->packets*sizeof(HSSubfx))){dispose(out);return 0;}
 HSSubfx *fx=out->glob.subfx.begin;
 for(unsigned k=0;k<asset->packets;k++){
  const HSProxyPacket *p=hs_proxy_packets(asset)+k;HSSubfx *f=fx+k;
  if(!p->vertices||p->vertices>128||!p->faces||!p->count||p->count>4||p->first_ref+p->vertices>asset->refs||p->first_face+p->faces>asset->faces){dispose(out);return 0;}
  f->shader=shader;f->count=p->count;copy(f->slots,p->slots,4);
  for(unsigned j=0;j<p->count;j++)if(p->slots[j]>=bones){dispose(out);return 0;}
  if(!alloc(&f->positions,p->vertices*12)||!alloc(&f->weights,p->vertices*p->count)||!alloc(&f->records,p->faces*4)){dispose(out);return 0;}
  float *positions=f->positions.begin;uint8_t *weights=f->weights.begin;
  for(unsigned v=0;v<p->vertices;v++){
   const HSProxyRef *r=hs_proxy_refs(asset)+p->first_ref+v;
   if(r->source_packet>=nc||r->slot>=p->count){dispose(out);return 0;}
   const HSSubcel *c=src+r->source_packet;size_t nv=count(&c->positions,12);
   if(r->source_vertex>=nv){dispose(out);return 0;}
   const uint8_t*w=(const uint8_t*)c->weights.begin+r->source_vertex*c->count;unsigned actual=0;
   for(int j=0;j<c->count;j++)if(c->slots[j]==p->slots[r->slot])actual+=w[j];
   if(actual!=255){dispose(out);return 0;}
   copy(positions+v*3,(const float*)c->positions.begin+r->source_vertex*3,12);weights[v*p->count+r->slot]=255;
  }
  const uint8_t *records=hs_proxy_records(asset)+p->first_face*4;
  for(unsigned i=0;i<p->faces*4;i++)if((records[i]&1)||records[i]/2>=p->vertices){dispose(out);return 0;}
  copy(f->records.begin,records,p->faces*4);
 }
 return 1;
}
static int prepare(HSPrepared *out,const LFNativeGlob *cel,const LFNativeVec *binding,const LFNativeGlob *shadow,void *shader){
 const HSProxyAsset *asset=hs_proxy_for(count(&cel->subcels,sizeof(HSSubcel)),count(&cel->bones,sizeof(LFNativeBone)));
 return asset?prepare_proxy(out,cel,binding,shadow,shader,asset):prepare_full(out,cel,binding,shadow,shader);
}
static const LFNativeGlob *shadow_template(const LFNativeGlob *g,size_t n,void **shader){
 for(int pass=0;pass<2;pass++)for(size_t i=0;i<n;i++)if(g[i].meshk==2&&(pass||shown(g+i))){
  size_t nf=count(&g[i].subfx,sizeof(HSSubfx));if(!nf||nf>HS_MAX_PACKETS)continue;const HSSubfx *f=g[i].subfx.begin;
  for(size_t j=0;j<nf;j++)if(f[j].shader){*shader=f[j].shader;return g+i;}
 }
 return 0;
}
static void note(const char *why){if(warnings++<12)game_log("Carmelita hairstyle shadow: kept existing caster (%s)\n",why);}
LF_MS void hs_native_apply(void *target,void *globset,void *bindings,int style){
 LFNativeGlobset *gs=globset;LFNativeVec *bv=bindings;size_t before=gs?count(&gs->globs,sizeof(LFNativeGlob)):SIZE_MAX;void *pony[2]={0};
 int eligible=style!=0&&target&&gs&&bv&&target==*(void**)(native_pup+0x10)&&before&&before<=HS_MAX_GROUPS&&pony_bones(target,pony);
 hs_previous_apply(target,globset,bindings,style);
 if(!eligible)return;
 size_t after=count(&gs->globs,sizeof(LFNativeGlob)),nb=count(bv,sizeof(LFNativeVec));
 if(after==SIZE_MAX||after<=before||after>HS_MAX_GROUPS||nb!=after)return;
 LFNativeGlob *g=gs->globs.begin;LFNativeVec *b=bv->begin;size_t active[HS_MAX_ACTIVE],na=0;
 for(size_t i=before;i<after;i++)if(g[i].meshk==1&&shown(g+i)&&g[i].subcels.begin!=g[i].subcels.end){
  if(na==HS_MAX_ACTIVE){note("too many hair contour groups");return;}active[na++]=i;
 }
 if(!na)return;
 void *shader=0;const LFNativeGlob *base=shadow_template(g,after,&shader);if(!base){note("native shadow material unavailable");return;}
 LFNativeVec prepared={0},trims={0};if(!alloc(&prepared,na*sizeof(HSPrepared))){note("allocation failed");return;}
 HSPrepared *p=prepared.begin;size_t made=0;
 for(;made<na;made++)if(!prepare(p+made,g+active[made],b+active[made],base,shader))break;
 if(made!=na||!prepare_trims(&trims,g,b,before,pony)){for(size_t i=0;i<na;i++)dispose(p+i);release(&prepared);trims_dispose(&trims);note("invalid contour, palette or allocation");return;}
 LFNativeVec ng={0},bb={0};size_t total=after+na;
 if(!alloc(&ng,total*sizeof(LFNativeGlob))||!alloc(&bb,total*sizeof(LFNativeVec))){release(&ng);release(&bb);for(size_t i=0;i<na;i++)dispose(p+i);release(&prepared);trims_dispose(&trims);note("container allocation failed");return;}
 copy(ng.begin,g,after*sizeof(*g));copy(bb.begin,b,after*sizeof(*b));
 size_t packets=0,records=0;
 for(size_t i=0;i<na;i++){
  ((LFNativeGlob*)ng.begin)[after+i]=p[i].glob;((LFNativeVec*)bb.begin)[after+i]=p[i].bindings;
  size_t nf=count(&p[i].glob.subfx,sizeof(HSSubfx));packets+=nf;HSSubfx *fx=p[i].glob.subfx.begin;
  for(size_t j=0;j<nf;j++)records+=count(&fx[j].records,4);
  zero(p+i,sizeof(*p));
 }
 /* Outer vector storage moves without destructing its elements, exactly as
  * native vector growth. Inner material/mesh ownership remains unchanged. */
 LFNativeVec oldg=gs->globs,oldb=*bv;gs->globs=ng;*bv=bb;gs->flags|=1ull<<33;
 native_delete(oldg.begin,(uintptr_t)oldg.capacity-(uintptr_t)oldg.begin);
 native_delete(oldb.begin,(uintptr_t)oldb.capacity-(uintptr_t)oldb.begin);
 release(&prepared);g=gs->globs.begin;size_t removed=0;HSTrim*t=trims.begin;size_t nt=count(&trims,sizeof(*t));
 for(size_t i=0;i<nt;i++){
  HSSubfx*f=(HSSubfx*)g[t[i].group].subfx.begin+t[i].packet;HSSubfx old=*f;*f=t[i].fx;zero(&t[i].fx,sizeof(t[i].fx));fx_release(&old);removed+=t[i].removed;
 }
 trims_dispose(&trims);
 game_log("Carmelita hairstyle shadow: style=%d root=%p groups=%u packets=%u edges=%u trimmed-tail-face-references=%u; head/body/fox-tail casters preserved\n",style,target,(unsigned)na,(unsigned)packets,(unsigned)records,(unsigned)removed);
}
