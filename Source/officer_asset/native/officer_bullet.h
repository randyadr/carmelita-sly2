/* Exact uploaded Sly3 ape_bullet mesh and original PSMT4 / CLUT. */
#ifndef CARMELITA_OFFICER_BULLET_DATA_H
#define CARMELITA_OFFICER_BULLET_DATA_H
#include "officer_data.h"
extern const unsigned char officer_bullet_blob[];
#define OFFICER_BULLET_BYTES 3408u
#define OFFICER_BULLET_VERTEX_COUNT 16
#define OFFICER_BULLET_INDEX_COUNT 36
#define OFFICER_BULLET_DRAW_COUNT 2
#define OFFICER_BULLET_RP 10
#define OFFICER_BULLET_MESH_FLAGS 16
#define OFFICER_BULLET_VERTICES_OFFSET 0u
#define OFFICER_BULLET_INDICES_OFFSET 1152u
#define OFFICER_BULLET_BMP_OFFSET 1296u
#define OFFICER_BULLET_CLUT_OFFSET 3344u
static const OfficerAssetDraw officer_bullet_draws[OFFICER_BULLET_DRAW_COUNT]={
{0,1,0,0,8,0,18},
{0,1,0,8,8,18,18},
};
static const OfficerAssetMaterial officer_bullet_material={40241,0,2,1,0,{4294967295,4294967295,0},0,9,0,1};
static const OfficerAssetBmp officer_bullet_bmp={10975,64,64,20,2,8,1296,2048};
static const OfficerAssetClut officer_bullet_clut={12828,67585,16,3344,64};
#define OFFICER_BULLET_TEXTURE_ID 10974
#define OFFICER_BULLET_TEXTURE_FLAGS 0
#endif
