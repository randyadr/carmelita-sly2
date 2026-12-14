#ifndef RANDYADR_LONG_FLOW_RUNTIME_H
#define RANDYADR_LONG_FLOW_RUNTIME_H
#include <stddef.h>
#include <stdint.h>
#if defined(__GNUC__) && defined(__x86_64__)
#define LF_MS __attribute__((ms_abi,visibility("hidden")))
#else
#define LF_MS
#endif
#ifdef __cplusplus
extern "C" {
#endif
/* All positions and distances are in the source Head_07 coordinate system.
   Pose maps Head_07 local space into one orthonormal world coordinate frame.
   Keep donor physical units in this frame; native game scaling is separate. */
typedef struct {float x,y,z;} LFVec;
typedef struct {float w,x,y,z;} LFQuat;
typedef struct {LFQuat rotation; LFVec translation;} LFPose;
typedef struct {LFQuat rotation; LFVec translation;} LFSkin;
typedef struct {float p[3],n[3],uv[2],rgba[4];uint8_t joint[4];float weight[4];} LFVertex;
typedef struct {
 uint32_t ready; uint64_t actor;
 LFPose last; LFVec p[3][6],velocity[3][6];
} LFState;
/* Zero initialize one state per actor/preview. Call reset before destruction or
   any world/style change. identity must distinguish recycled actor pointers. */
LF_MS void lf_reset(LFState *s);
/* out[26] gives final head-local-rest -> world rigid skin transforms, not raw
   bone matrices. Do NOT multiply inverse-bind matrices again after this call.
   Slot 0 and legacy crown slots 19..25 follow the head rigidly. All 18 spring
   states remain independent. Rendered lower Left slots 9..12 progressively
   share Center deformation to retain the authored joined lower silhouette;
   their output origins are not a continuous FK joint chain. The upper two
   Left slots, Center and Right retain their original output motion.
   A zero-dt call for the current ready identity is
   a render-only query: transport the last simulated pose to this head without
   changing state, consuming motion, or triggering a teleport reset. New or
   changed identities still initialize. Return 0 rejects input and resets the
   identity; caller must retain fallback. */
LF_MS int lf_step(LFState *s,uint64_t identity,const LFPose *head,float dt,LFSkin *out);
/* CPU skin into caller-owned position/normal buffers (contiguous LFVecs). */
LF_MS int lf_skin_vertices(const LFVertex *source,size_t count,const LFSkin *skin,LFVec *position,LFVec *normal);
#ifdef __cplusplus
}
static_assert(sizeof(LFVertex)==68,"Long Flow vertex stride");
#else
_Static_assert(sizeof(LFVertex)==68,"Long Flow vertex stride");
#endif
#endif
