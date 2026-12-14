/* Original Sly 3 CARMELITA embedded SCREENOBJ 8364, root 887 / part 958.
 * The immutable vertex data and pulse keys come from the user's donor.
 * The Sly 2 adapter supplies the existing aim center, HUD depth and clock.
 * See AIM_HUD.md for the native loader/player oracle and provenance. */
#include <stdbool.h>
#include <stdint.h>
#include "aim_hud_data.h"
#define MS __attribute__((ms_abi))
#define H __attribute__((visibility("hidden")))
typedef struct {float x,y;} Pt;
typedef struct {float r,g,b,a;} Color;
#include "aim_target_data.h"
extern H unsigned char hud[], display[], clock_state[];
extern H unsigned char native_pup[],aim_shoulder_target;
extern H void *aim_lock;
extern H MS bool aim_shoulder_eligible(void*);
extern H float cross_ndc[];
extern H int native_frame;
extern H bool ob_triangle_active(void);
extern H MS void native_cross(void);
extern H MS void orig_fill(void*,const Pt*,int,Color,float);

static struct {
    bool live,tick;
    uint32_t frame;
    float now, pulse, delta;
    int target_state;
    float target_time;
    void *tracked;
    bool shoulder;
} carm_hud_clock;
#include "guidance.inc"

/* CScreenPlayer::Advance resets a completed part on the NEXT update. It
 * drops that update's delta instead of wrapping a fractional remainder.
 * This reproduces the actual authored player, including its blank interval.
 * Multiple HUD draws in one simulation frame must not advance it twice. */
static float pulse_time(void) {
    uint32_t frame=(uint32_t)native_frame;
    float now=*(const float*)clock_state;
    carm_hud_clock.delta=0.f;
    carm_hud_clock.tick=!carm_hud_clock.live || frame!=carm_hud_clock.frame;
    if (!carm_hud_clock.live || frame-carm_hud_clock.frame>1u
        || !(now>=carm_hud_clock.now && now-carm_hud_clock.now<=1.f)) {
        carm_hud_clock.pulse=0.f;
        carm_hud_clock.target_state=0;
        carm_hud_clock.target_time=0.f;
    } else if (frame!=carm_hud_clock.frame) {
        carm_hud_clock.delta=now-carm_hud_clock.now;
        if (carm_hud_clock.pulse>=CARM_PULSE_DURATION)
            carm_hud_clock.pulse=0.f;
        else
            carm_hud_clock.pulse+=carm_hud_clock.delta;
    }
    carm_hud_clock.live=true;
    carm_hud_clock.frame=frame;
    carm_hud_clock.now=now;
    return carm_hud_clock.pulse;
}

/* The Sly 2 native crosshair uses precisely this target selection. Compare
 * opaque lock identities; never dereference a target in the HUD. */
static bool has_native_target(void) {
    void *player=*(void**)(native_pup+0x60);
    if (!player) return false;
    bool shoulder=aim_shoulder_eligible(player);
    void *id=shoulder?current_guard():aim_lock;
    if(shoulder!=carm_hud_clock.shoulder||id!=carm_hud_clock.tracked){
        carm_hud_clock.target_state=0;
        carm_hud_clock.target_time=0;
        carm_hud_clock.tracked=id;
        carm_hud_clock.shoulder=shoulder;
    }
    return id!=0||(shoulder&&aim_shoulder_target);
}

static void key_matrix(float *out,const CarmHudKey *keys,int count,float t) {
    int k=0;
    while (k+1<count && t>=keys[k+1].time) ++k;
    float f=0.f;
    if (k+1<count) f=(t-keys[k].time)/(keys[k+1].time-keys[k].time);
    for (int i=0;i<6;++i) {
        out[i]=keys[k].m[i];
        if (k+1<count) out[i]+=(keys[k+1].m[i]-out[i])*f;
    }
}

/* Native affine composition, with the original floating-point operation
 * order; the same matrices drive the oracle player's target overlay. */
static void compose(float *out,const float *a,const float *b) {
    out[0]=a[0]*b[0]+a[2]*b[1];
    out[1]=a[1]*b[0]+a[3]*b[1];
    out[2]=a[0]*b[2]+a[2]*b[3];
    out[3]=a[1]*b[2]+a[3]*b[3];
    out[4]=a[0]*b[4]+a[2]*b[5]+a[4];
    out[5]=a[1]*b[4]+a[3]*b[5]+a[5];
}

static Pt target_point(CarmHudPoint p,const float *m,float dx,float dy) {
    float x=(float)p.x*(1.f/16.f),y=(float)p.y*(1.f/16.f);
    float gx=x*(m[0]*.8f)+y*(m[2]*.8f)+(788224.f+m[4]*.8f);
    float gy=x*(m[1]*(224.f/480.f))+y*(m[3]*(224.f/480.f))
             +(788368.f+m[5]*(224.f/480.f));
    return (Pt){(gx-788224.f)*1.25f+dx,(gy-788368.f)*2.f+dy};
}

static void target_art(const CarmHudPoint *points,const unsigned char counts[4],
                       Color color,const float *m,float dx,float dy,float z) {
    /* The largest original leaf is 180 triangle-list vertices. */
    Pt out[180]; int n=0,offset=0;
    for (int poly=0;poly<4;++poly) {
        Pt prev0=target_point(points[offset],m,dx,dy);
        Pt prev1=target_point(points[offset+1],m,dx,dy);
        for (int j=2;j<counts[poly];++j) {
            Pt p=target_point(points[offset+j],m,dx,dy);
            out[n++]=(j&1)?prev1:prev0;
            out[n++]=(j&1)?prev0:prev1;
            out[n++]=p;
            prev0=prev1;prev1=p;
        }
        offset+=counts[poly];
    }
    orig_fill(hud,out,n,color,z);
}

static void target_overlay(float dx,float dy) {
    if (!has_native_target()) {
        carm_hud_clock.target_state=0;
        carm_hud_clock.target_time=0.f;
        return;
    }
    if (!carm_hud_clock.target_state) {
        carm_hud_clock.target_state=1;
        carm_hud_clock.target_time=0.f;
    } else if (carm_hud_clock.tick) {
        float *t=&carm_hud_clock.target_time;
        if (carm_hud_clock.target_state==1 && *t>=CARM_ACQUIRE_DURATION) {
            carm_hud_clock.target_state=2;*t=0.f;
        } else if (carm_hud_clock.target_state==2 && *t>=CARM_LOCKED_PULSE_DURATION)
            *t=0.f;
        else *t+=carm_hud_clock.delta;
    }
    float m[6],local[6],root[6]={1.f,0.f,0.f,1.f,320.f,240.f};
    const float z=.9998500347f,dz=1024.f/16777215.f;
    if (carm_hud_clock.target_state==1) {
        key_matrix(local,carm_acquire_keys,36,carm_hud_clock.target_time);
        compose(m,root,local);
        target_art(carm_acquire_points,carm_acquire_counts,carm_acquire_color,m,dx,dy,z);
    } else {
        compose(m,root,carm_locked_matrix);
        target_art(carm_locked_points,carm_locked_counts,carm_locked_color,m,dx,dy,z);
        key_matrix(local,carm_locked_pulse_keys,3,carm_hud_clock.target_time);
        float pulse[6];compose(pulse,m,local);
        target_art(carm_locked_pulse_points,carm_locked_pulse_counts,
                   carm_locked_pulse_color,pulse,dx,dy,z+dz);
    }
}

/* The original screen-player maps its 640x480 canvas through the GS
 * fixed-coordinate origin before SpritePolys maps it to 640x448. Keeping
 * those single-precision operations preserves the native 1/16-pixel
 * rounding and the deliberately asymmetric lower-left corner vertex.
 * Aim-camera translation is applied AFTER this original transform. */
static Pt screen_point(CarmHudPoint p,float sx,float sy,float tx,float ty,
                       float dx,float dy) {
    float gx=((float)p.x*(1.f/16.f))*(sx*.8f)+(788224.f+tx*.8f);
    float gy=((float)p.y*(1.f/16.f))*(sy*(224.f/480.f))
             +(788368.f+ty*(224.f/480.f));
    return (Pt){(gx-788224.f)*1.25f+dx,(gy-788368.f)*2.f+dy};
}

static void strip(Pt *out,const CarmHudPoint in[6],float sx,float sy,
                  float tx,float ty,float dx,float dy) {
    Pt p[6];
    for (int i=0;i<6;++i) p[i]=screen_point(in[i],sx,sy,tx,ty,dx,dy);
    for (int i=0;i<4;++i) {
        /* Preserve the triangle strip's alternating winding. */
        out[i*3]=p[i+(i&1)];
        out[i*3+1]=p[i+1-(i&1)];
        out[i*3+2]=p[i+2];
    }
}

MS void ob_aim_hud(void) {
    if (!ob_triangle_active()) {
        carm_hud_clock.live=false;
        native_cross();
        return;
    }
    const float *d=(const float*)(display+0x48);
    if (!(d[0]>.05f && d[0]<8.f && d[1]>.05f && d[1]<8.f)) {
        carm_hud_clock.live=false;
        native_cross();
        return;
    }
    const float cx=(1.f+(cross_ndc[0]-d[2])/d[0])*320.f;
    const float cy=(1.f-(cross_ndc[1]-d[3])/d[1])*224.f;
    if (!(cx>=-1600.f && cx<=2240.f && cy>=-448.f && cy<=896.f)) {
        carm_hud_clock.live=false;
        return;
    }
    const float t=pulse_time(), dx=cx-320.f, dy=cy-224.f;
    const Color color={255.f,153.f,0.f,51.f};
    const float z=.9994999766f, dz=1024.f/16777215.f;
    Pt pts[48];
    for (int i=0;i<4;++i)
        strip(pts+12*i,carm_frame[i],1.f,1.f,320.f,240.f,dx,dy);
    orig_fill(hud,pts,48,color,z);
    if (t>=CARM_PULSE_HIDE) {target_overlay(dx,dy);return;}
    float f=t;
    if (f>CARM_PULSE_END) f=CARM_PULSE_END;
    const float scale=1.f-f, shift=20.f*f;
    for (int i=0;i<4;++i) {
        const float sx=(i&1)?-1.f:1.f, sy=(i&2)?-1.f:1.f;
        const float tx=320.f+sx*(-90.f+shift);
        const float ty=240.f+sy*(-70.f+shift);
        strip(pts,carm_pulse[0],sx*scale,sy*scale,tx,ty,dx,dy);
        orig_fill(hud,pts,12,color,z+(float)(i+1)*dz);
    }
    target_overlay(dx,dy);
}
