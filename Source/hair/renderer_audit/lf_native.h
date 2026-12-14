#ifndef CARMELITA_LONGFLOW_NATIVE_H
#define CARMELITA_LONGFLOW_NATIVE_H
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "lf_runtime.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Layout replicas audited against the v0.141.5 executable and recovered native
   engine headers. Vector storage uses the native allocator and remains owned by
   the native GLOB. Material/SAA pointers are borrowed from retained native
   donor records; auxiliary shaded and contour XFs occupy stable static slots. */
typedef struct { void *begin, *end, *capacity; } LFNativeVec;
typedef struct {
 float pos[3],normal[3],uv[2],cloth[3];
 uint32_t rgbaA,rgbaB;uint8_t bone[4],weight[4];uint16_t source,pad62;
 uint32_t rgbaSrc;uint8_t adc,unbaked,pad70[2];
} LFNativeVertex;
typedef struct {int32_t oid;int16_t bone;uint16_t pad;} LFNativeBone;
typedef struct {void *xf;float bind[16];} LFNativeBind;
typedef struct __attribute__((aligned(8))) {float mat[16],world[16],load[16];unsigned char rest[216];} LFNativeXF;
typedef struct {
 uint8_t outfit,thong,fur,pad[5];void *shader,*saa;uint32_t flags;
 int32_t batch;uint32_t first_vertex,vertex_count,first_index,index_count;void *gpu;
} LFNativeSubglob;
typedef struct {
 uint8_t arms,skin,pad2[2];int32_t source_group;
 int8_t meshk,rp,bone_count;uint8_t mesh_flags;
 float z_order,fog;int8_t rtck;uint8_t pad21[3];int32_t name;
 uint32_t group_flags;uint8_t hidden,pad33;int16_t owner;
 uint8_t draw,pad37[3];float center[3],radius;uint32_t u14;float mrd;
 uint8_t sphere,pad65[3];float sphere_center[3],sphere_radius;uint8_t pad84[4];
 void *saa;LFNativeVec bones;int8_t alpha_control,spec;uint8_t pad122[2];
 float spec_coeff[3],spec_clamp[2],spec_position[3];int32_t template_index;
 uint8_t has_matrix,pad161[3];float matrix[16];uint8_t pad228[4];
 LFNativeVec vertices,indices,subglobs;void *warp[2],*index_table[2];
 LFNativeVec subcels,subfx;void *gpu;uint8_t history,pad393[7];
} LFNativeGlob;
typedef struct {uint8_t prefix[80];LFNativeVec globs;uint8_t sphere_sets[24];uint64_t flags;} LFNativeGlobset;
typedef struct {
 int32_t id;uint8_t texture_kind;int8_t filter;uint16_t width,height;
 uint8_t psm,tbw;uint16_t gs_bits,pad14;uint32_t bytes,bulk_offset;
 LFNativeVec *pixels;void *control;
} LFNativeBitmap;
typedef struct {
 int32_t id;uint8_t texture_kind;int8_t filter;uint16_t color_count,gs_bits,pad10;
 uint32_t bulk_offset;LFNativeVec *colors;void *control;
} LFNativeClut;
typedef struct {int32_t id;uint16_t flags,pad6;void *shader;LFNativeVec bitmaps,cluts;} LFNativeTexture;
typedef struct {
 uint8_t textured,pad1[3];int32_t texture_pass,color;uint8_t nearest,pad13[3];
 uint64_t test,alpha;uint8_t blend,pad33[3];uint32_t constant;uint8_t fog_black,pad41[7];
} LFNativePass;
typedef struct {
 int32_t id;uint8_t kind,flags,b6,b7;uint32_t rgba[3];uint16_t illumination;uint8_t b16,pad23;
 LFNativeVec textures;int32_t pass_count,frame_count;void *saa;LFNativeVec passes;
} LFNativeShader;
LF_MS bool longflow_available(void);
LF_MS void lf_native_apply(void *target,void *globset,void *bindings,int style);
LF_MS void lf_native_update(void *root,float dt);
#ifdef __cplusplus
}
#define LF_ASSERT static_assert
#define LF_ALIGNOF alignof
#else
#define LF_ASSERT _Static_assert
#define LF_ALIGNOF _Alignof
#endif
LF_ASSERT(sizeof(LFNativeVec)==24,"native vector");
LF_ASSERT(sizeof(LFNativeVertex)==72,"native vertex");
LF_ASSERT(sizeof(LFNativeBone)==8,"native bone");
LF_ASSERT(sizeof(LFNativeBind)==72,"native binding");
LF_ASSERT(sizeof(LFNativeXF)==408,"native XF");
LF_ASSERT(LF_ALIGNOF(LFNativeXF)==8,"native XF alignment");
LF_ASSERT(sizeof(LFNativeSubglob)==56,"native subglob");
LF_ASSERT(sizeof(LFNativeGlob)==400,"native glob");
LF_ASSERT(sizeof(LFNativeGlobset)==136,"native globset");
LF_ASSERT(sizeof(LFNativeBitmap)==40,"native bitmap");
LF_ASSERT(sizeof(LFNativeClut)==32,"native palette");
LF_ASSERT(offsetof(LFNativeClut,colors)==16,"native palette colors");
LF_ASSERT(sizeof(LFNativeTexture)==64,"native texture");
LF_ASSERT(sizeof(LFNativePass)==48,"native pass");
LF_ASSERT(sizeof(LFNativeShader)==88,"native shader");
LF_ASSERT(offsetof(LFNativeXF,world)==64,"native world matrix");
LF_ASSERT(offsetof(LFNativeGlob,vertices)==232,"native vertices offset");
LF_ASSERT(offsetof(LFNativeGlob,bones)==96,"native bones offset");
LF_ASSERT(offsetof(LFNativeGlob,subglobs)==280,"native subglobs offset");
LF_ASSERT(offsetof(LFNativeGlob,subcels)==336,"native cel offset");
LF_ASSERT(offsetof(LFNativeGlob,gpu)==384,"native GPU offset");
LF_ASSERT(offsetof(LFNativeGlobset,globs)==80,"native group offset");
LF_ASSERT(offsetof(LFNativeGlobset,flags)==128,"native globset flags offset");
#undef LF_ASSERT
#undef LF_ALIGNOF
#endif
