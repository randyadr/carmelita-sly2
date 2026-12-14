#ifndef OFFICER_FX_DATA_H
#define OFFICER_FX_DATA_H
#define OFFICER_FX_BYTES 7168u
typedef struct {unsigned offset,width,height;int additive;float rate[2],life,speed[2],tilt[2],scale[3],alpha[3],spin[2];int shared,draw;} OBEffectDef;
static const OBEffectDef ob_effects[4]={
{0,32,32,0,{20.0f,25.0f},0.600000024f,{1100.0f,1300.0f},{0.100000001f,0.300000012f},{50.0f,50.0f,50.0f},{0.0f,0.699999988f,-0.699999988f},{-3.0f,3.0f},0,2},
{4096,16,16,1,{15.0f,20.0f},0.5f,{800.0f,1200.0f},{0.100000001f,0.300000012f},{8.0f,0.0f,-6.0f},{0.5f,0.0f,0.0f},{0.0f,0.0f},0,0},
{5120,16,16,0,{40.0f,45.0f},0.300000012f,{600.0f,700.0f},{0.0f,0.100000001f},{20.0f,80.0f,-100.0f},{0.5f,0.0f,0.0f},{0.0f,0.0f},1,0},
{6144,16,16,1,{60.0f,65.0f},0.300000012f,{450.0f,550.0f},{0.0f,0.100000001f},{10.0f,45.0f,-55.0f},{0.300000012f,0.0f,0.0f},{0.0f,0.0f},1,0},
};
#endif
