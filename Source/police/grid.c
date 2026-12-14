#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#define MS __attribute__((ms_abi))
#define H __attribute__((visibility("hidden")))
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
typedef struct {void *first,*last,*cap;} Vec;
typedef struct {float x,y;} Pt;
typedef struct {float r,g,b,a;} Color;
typedef struct {Pt pos;Color color;float z;Pt uv;} Vtx;
typedef struct {unsigned tex;int mode;unsigned char flags[8];Color scale,offset;size_t batch;Vec av;} Quad;
typedef struct {unsigned char head[24];Vec quad,tri,line,batch;int mode;} Hud;
typedef struct {const char *ptr;size_t len;char buf[16];} Str;
_Static_assert(sizeof(Vtx)==36&&sizeof(Quad)==80&&offsetof(Quad,av)==56&&offsetof(Hud,tri)==48&&offsetof(Hud,line)==72&&offsetof(Hud,mode)==120,"HUD ABI");
extern H Hud hud;
extern H unsigned char display[];
extern H void *window;
extern void MS old_screen(void*,const void*,const void*,const void*);
extern bool MS carm_active(void),grid_shown(void),orig_cursor(float*,float*);
extern void MS orig_badges(const void*,const void*);
extern void MS orig_pillar(Hud*,Color,float);
extern int MS get_key(void*,int),get_attrib(void*,int);
extern void *MS file_open(const char*,const char*);
extern int MS file_get(void*),file_put(int,void*),file_close(void*),file_print(void*,const char*,...);
extern void MS orig_fill(Hud*,const Pt*,int,Color,float);
extern void MS orig_tex(Hud*,unsigned,const Pt*,const Pt*,int,Color,float);
extern void MS orig_line(Hud*,Pt,Pt,float,Color,float);
extern void MS draw_label(const void*,const void*,const Str*,float,float,float,Color);
extern H void grid_visibility_paint(const void*,size_t,size_t,size_t);
extern H bool grid_visibility_allow_draw(const void*,const void*);
/* Frozen native screen/menu lifetime. The menu is process-global, but the
 * SCREENRT table is cleared when a world is released or its HUD is initialized.
 * Inspect the still-owned table before its native reset: never dereference the
 * menu's old LO or world pointers, which may already belong to a released world.
 * Native map prefix: buckets, bucket count, before_begin.next, element count.
 * Native node: next, LO key, unique SCREENRT pointer; SCREENRT serial is +8.
 */
extern H unsigned char grid_gadget_state[],grid_screen_map[];
extern H void MS grid_set_gadget_menu(int);
extern H void MS grid_reset_screens_original(void*);
typedef struct GridScreenNode {struct GridScreenNode *next;const void *key;const unsigned char *runtime;} GridScreenNode;
typedef struct {void *buckets;size_t bucket_count;const GridScreenNode *first;size_t count;} GridScreenMap;
_Static_assert(offsetof(GridScreenMap,first)==16&&sizeof(GridScreenNode)==24,"native SCREENRT map prefix");
static unsigned char loaded,wide,held,scope,last_grid;
static unsigned log_count;
typedef struct {size_t tri,line,quad;} Mark;
static Mark first;
typedef struct {Mark a,b;} TextRange;
static TextRange footer[64];static unsigned footer_n;
static Mark mark(void);
static TextRange frames[128];static unsigned frame_n;
/* Preserve native draw-role provenance. A background strip crossing the
 * first-column bounds is still background, even when individual triangles
 * happen to fit within an icon's rectangle. */
static TextRange backdrops[256];static unsigned backdrop_n;

/* A native frame is submitted as separate SPOLY calls, sometimes with pieces
 * spanning more than a cell. Normalize the complete selection, never each
 * triangle's inferred cell. The source keeps exactly one selected frame. */
static struct {bool valid;float x,y,tx,ty,sx,sy;} frame_map;
extern H MS void previous_grid(void*,const void*,const void*);
static bool frame_index(size_t i,int channel){
 for(unsigned k=0;k<frame_n;k++){
  size_t a=channel==0?frames[k].a.tri:channel==1?frames[k].a.line:frames[k].a.quad;
  size_t b=channel==0?frames[k].b.tri:channel==1?frames[k].b.line:frames[k].b.quad;
  if(i>=a&&i<b)return true;
 }
 return false;
}
void MS grid_frame_hook(Hud*h,const void*e,const void*s){
 Mark a=mark();previous_grid(h,e,s);
 if(scope&&h==&hud&&frame_n<128)frames[frame_n++]=(TextRange){a,mark()};
}
extern H MS void grid_sprite_hook(void*,const void*,const void*);
extern H MS void grid_filter_portrait(void*,const void*,const void*);
static void note_backdrop(Hud*h,Mark a){
 if(scope&&h==&hud&&backdrop_n<256)backdrops[backdrop_n++]=(TextRange){a,mark()};
}
void MS grid_background_hook(Hud*h,const void*e,const void*s){
 Mark a=mark();grid_sprite_hook(h,e,s);note_backdrop(h,a);
}
void MS grid_filtered_hook(Hud*h,const void*e,const void*s){
 Mark a=mark();grid_filter_portrait(h,e,s);note_backdrop(h,a);
}
static bool backdrop_index(size_t i,int channel){
 for(unsigned k=0;k<backdrop_n;k++){
  size_t a=channel==0?backdrops[k].a.tri:channel==1?backdrops[k].a.line:backdrops[k].a.quad;
  size_t b=channel==0?backdrops[k].b.tri:channel==1?backdrops[k].b.line:backdrops[k].b.quad;
  if(i>=a&&i<b)return true;
 }
 return false;
}
extern void MS orig_textbox(Hud*,const void*,const void*,const void*,float,float,float,float,float,float,float,int,int,const Color*,const Color*,const Color*,float,bool);
extern void MS set_mode(Hud*,int);

static size_t bg0,bg1,art0,art1,rim0,rim1;
static bool portrait;
static size_t cnt(Vec v,size_t item){uintptr_t a=(uintptr_t)v.first,b=(uintptr_t)v.last,c=(uintptr_t)v.cap;return a&&b>=a&&c>=b&&(b-a)%item==0&&(b-a)/item<2000000?(b-a)/item:0;}
static Mark mark(void){return (Mark){cnt(hud.tri,sizeof(Vtx)),cnt(hud.line,sizeof(Vtx)),cnt(hud.quad,sizeof(Quad))};}
static float applied_e;
static bool footer_tri(size_t i){for(unsigned k=0;k<footer_n;k++)if(i>=footer[k].a.tri&&i<footer[k].b.tri)return true;return false;}
static bool footer_quad(size_t i){for(unsigned k=0;k<footer_n;k++)if(i>=footer[k].a.quad&&i<footer[k].b.quad)return true;return false;}
#define TOP 20.f
#define BOTTOM 343.f
static float portrait_w(float e){return 135.f+MIN(62.f,e*.58f);}
/* Allocate six equal full cells in the space actually available after
 * the portrait, including its extra artwork and narrow divider. */
static float portrait_art_w(float e){return portrait_w(e)+MIN(10.f,e*.13f);}
static float gutter(float e){return MIN(14.f,e*.15f);}
static float panel_start(float e){return -e+portrait_art_w(e)+4.f+gutter(e);}
static float pitch(float e){return (640.f+e-panel_start(e))/6.f;}
static float slot_center(int i,float e){return panel_start(e)+(i+.5f)*pitch(e);}
static float extra(void){float x=*(float*)(display+0x48);return wide&&x>=.35f&&x<.999f?MAX(0.f,MIN(560.f,320.f*(1.f/x-1.f)-8.f)):0.f;}
bool ob_wide_grid_scope(void){return scope&&extra()>0;}
/* Stock slots are 80 units apart. The game's input routine multiplies
 * cursor y by 1.1. Source art is about 5.5 units below its ruled row. */
#define CX 174.f
#define CY 139.5f
#define DY (80.f/1.1f)
#define RY 134.f
#define LEFT (CX-40.f)
#define RIGHT (LEFT+480.f)
static float map_x(float x,float e){
 if(e<=0)return x;
 float a=panel_start(e),b=640.f+e;
 if(x<LEFT)return -e+x*(a+e)/LEFT;
 if(x<=RIGHT)return a+(x-LEFT)*pitch(e)/80.f;
 return b+(x-RIGHT);
}
static float unmap_x(float x,float e){
 if(e<=0)return x;
 float a=panel_start(e),b=640.f+e;
 if(x<a)return (x+e)*LEFT/(a+e);
 if(x<=b)return LEFT+(x-a)*80.f/pitch(e);
 return RIGHT+x-b;
}
static float af(float x){return x<0?-x:x;}
/* Every native selection draw is tagged at its existing frame-only call.
 * Keep all constituent triangles on the same transform, including short
 * ends and miters. Geometry dimensions never decide its identity. */
static float clampf(float a,float lo,float hi){return MAX(lo,MIN(hi,a));}
static bool valid_ranges(Mark end){return portrait&&bg0>=first.tri&&bg1>bg0&&bg1<=end.tri&&art0>=first.quad&&art1>art0&&art1<=end.quad&&rim0>=bg1&&rim1>rim0&&rim1<=end.tri;}
static void transform(Vtx*v,size_t n,size_t step,float e,size_t start,bool skip_portrait,bool badges,int channel){if(!v||!e||!step)return;for(size_t i=0;i+step<=n;i+=step){
 size_t ix=start+i;if(skip_portrait&&((ix>=bg0&&ix<bg1)||(ix>=rim0&&ix<rim1)||footer_tri(ix)))continue;
 if(!badges&&frame_index(channel==2?start:ix,channel)){
  if(frame_map.valid)for(size_t k=0;k<step;k++){
   Pt*p=&v[i+k].pos;
   p->x=frame_map.tx+(p->x-frame_map.x)*frame_map.sx;
   p->y=frame_map.ty+(p->y-frame_map.y)*frame_map.sy;
  }
  continue;
 }
 float x0=v[i].pos.x,x1=x0,y0=v[i].pos.y,y1=y0;
 for(size_t k=1;k<step;k++){Pt p=v[i+k].pos;x0=MIN(x0,p.x);x1=MAX(x1,p.x);y0=MIN(y0,p.y);y1=MAX(y1,p.y);}
 // The original footer is a separate, centered region. Never widen its glyphs.
 if(y0>=BOTTOM||y1<=TOP)continue;
 if(!(x0>=-1800.f&&x1<=2440.f&&y0>=-1800.f&&y1<=2240.f))continue;
 /* Some wide masks arrive as disconnected black triangles at x134..154.
    Filter the background pass before its position can be mistaken for an
    icon. Keep the dedicated rim, sprite, badge and selection paths. */
 if(!badges&&channel!=2&&backdrop_index(ix,channel)&&x0>=35.f&&x1<=161.f&&y0>=12.f&&y1<=348.f){
  bool ink=true;
  for(size_t k=0;k<step;k++){Color c=v[i+k].color;if(c.r>13||c.g>13||c.b>13)ink=false;}
  if(ink&&y1-y0>=2.f){for(size_t k=1;k<step;k++)v[i+k].pos=v[i].pos;continue;}
 }
 float mx=(x0+x1)*.5f,my=(y0+y1)*.5f;
 bool title=y0>=TOP&&y1<77.f&&x0>200.f&&x1<590.f&&x1-x0<55.f&&y1-y0<45.f;
 int col=(int)((mx-LEFT+(badges?6.f:0.f))/80.f);
 int row=(int)((my-CY-(badges?22.f:0.f))/DY+.5f);
 float x=CX+80.f*col,y=CY+DY*row;
 /* The native taser quad reaches 43.7083 units left of its cell centre.
  * Keep that authored offset and scale it with the other icons; a 44-unit
  * horizontal allowance admits it without changing size/row/role guards. */
 bool inside=!backdrop_index(channel==2?start:ix,channel)&&(unsigned)col<6&&(unsigned)row<3&&x0>=x-44.f&&x1<=x+44.f
           &&y0>=y-38.f&&y1<=y+38.f&&x1-x0<=82.f&&y1-y0<=76.f;
 float tx=slot_center(col,e),ty=RY+row*DY;
 float scale=.805f;
 if(badges){
  inside=(unsigned)col<6&&(unsigned)row<3&&x1-x0<65.f&&y1-y0<60.f;
  x-=6.f;y+=22.f;scale=.74f;
  tx+=MIN(34.f,pitch(e)*.5f-12.f);ty+=21.f;
 }
 for(size_t k=0;k<step;k++){
  Pt*p=&v[i+k].pos;
  if(title){p->x+=(panel_start(e)+640.f+e)*.5f-385.f;p->y-=3.f;}
  else if(inside){p->x=tx+(p->x-x)*scale;p->y=ty+(p->y-y)*scale;}
  else if(!badges){
   /* Keep the source backdrop in its old coordinates under the cover.
    * The new inset applies only to the cells and their input map. */
   float old=p->x;
   float slack=old<LEFT?old/LEFT:clampf((RIGHT-old)/(RIGHT-LEFT),0.f,1.f);
   p->x=clampf(map_x(old,e)-gutter(e)*slack,-e,640.f+e);
  }
  p->y=clampf(p->y,TOP,BOTTOM);
 }
 }}
static void expand(Mark a,Mark b,float e,bool skip_portrait){if(!e)return;Vtx*t=hud.tri.first,*l=hud.line.first;Quad*q=hud.quad.first;
 if(b.tri>=a.tri&&b.tri-a.tri<2000000)transform(t?t+a.tri:0,b.tri-a.tri,3,e,a.tri,skip_portrait,!skip_portrait,0);
 if(b.line>=a.line&&b.line-a.line<2000000)transform(l?l+a.line:0,b.line-a.line,2,e,a.line,false,!skip_portrait,1);
 for(size_t j=a.quad;q&&j<b.quad;j++)if(!skip_portrait||j<art0||j>=art1){
  Vtx*v=q[j].av.first;size_t n=cnt(q[j].av,sizeof(Vtx));
  if(skip_portrait&&footer_quad(j))continue;
  if(q[j].flags[0]&&skip_portrait){ // DrawRtgtQuad: old live scene, not a gadget icon or glyph
   for(size_t k=0;k<n;k++)v[k].pos=(Pt){0,0};continue;
  }
  /* Work in whole icon quads. In particular the authored taser sits
   * left of the native cell center and nearly touches the frame. */
  if(skip_portrait&&n==6&&q[j].tex&&!backdrop_index(j,2)&&!frame_index(j,2)){
   float l=v[0].pos.x,r=l,t=v[0].pos.y,b=t;
   for(int k=1;k<6;k++){Pt p=v[k].pos;l=MIN(l,p.x);r=MAX(r,p.x);t=MIN(t,p.y);b=MAX(b,p.y);}
   float x=(l+r)*.5f,y=(t+b)*.5f;
   int col=(int)((x-LEFT)/80.f),row=(int)((y-CY)/DY+.5f);
   if((unsigned)col<6&&(unsigned)row<3&&af(x-CX-80.f*col)<14.f&&af(y-CY-DY*row)<14.f&&
      r-l>=34.f&&r-l<=84.f&&b-t>=24.f&&b-t<=80.f){
    float scale=MIN(.805f,60.f/MAX(r-l,b-t));
    for(int k=0;k<6;k++)v[k].pos=(Pt){slot_center(col,e)+(v[k].pos.x-x)*scale,RY+row*DY+(v[k].pos.y-y)*scale};
    continue;
   }
  }
  transform(v,n,3,e,j,false,!skip_portrait,2);
 }
}
typedef struct {float x0,y0,x1,y1;} Bounds;
static Bounds bounds(Vtx*v,size_t n){Bounds b={1e9f,1e9f,-1e9f,-1e9f};for(size_t i=0;v&&i<n;i++){b.x0=MIN(b.x0,v[i].pos.x);b.x1=MAX(b.x1,v[i].pos.x);b.y0=MIN(b.y0,v[i].pos.y);b.y1=MAX(b.y1,v[i].pos.y);}return b;}
static void reframe(Vtx*v,size_t n,Bounds b,float e){for(size_t i=0;v&&i<n;i++){Pt*p=&v[i].pos;p->x=-e+clampf((p->x-b.x0)/(b.x1-b.x0),0,1)*portrait_art_w(e);p->y=TOP+clampf((p->y-b.y0)/(b.y1-b.y0),0,1)*(BOTTOM-TOP);}}
static bool portrait_bounds(Mark end,Bounds*b){if(!valid_ranges(end))return false;*b=bounds((Vtx*)hud.tri.first+bg0,bg1-bg0);return b->x1-b->x0>50&&b->x1-b->x0<250&&b->y1-b->y0>200&&b->y1-b->y0<420;}
/* The original portrait is a crop of a wider texture. Reveal additional
 * art rather than simply stretching the old crop across the new panel. */
static void widen_uv(Vtx*v,size_t n,Bounds b,float e){
 if(!v||n<3)return;
 float lo=1e6f,hi=-1e6f;
 for(size_t i=0;i<n;i++){float u=v[i].uv.x;if(!(u>=0.f&&u<=1.f))return;lo=MIN(lo,u);hi=MAX(hi,u);}
 if(hi-lo<.025f||hi-lo>.95f)return;
 float factor=portrait_art_w(e)/(b.x1-b.x0)*(b.y1-b.y0)/(BOTTOM-TOP);
 factor=clampf(factor,1.f,2.2f);float mid=(lo+hi)*.5f,half=(hi-lo)*.5f*factor;
 if(half>.49f)half=.49f;
 // Slight rightward crop expansion keeps more of the far cheek and ear.
 float center=clampf(mid+(half-(hi-lo)*.5f)*.25f,half+.005f,.995f-half);
 for(size_t i=0;i<n;i++)v[i].uv.x=center+(v[i].uv.x-mid)*half/((hi-lo)*.5f);
}
static void wide_portrait(Mark end,Bounds b,float e){Vtx*t=hud.tri.first;Quad*q=hud.quad.first;reframe(t+bg0,bg1-bg0,b,e);reframe(t+rim0,rim1-rim0,b,e);for(size_t j=art0;q&&j<art1;j++){Vtx*v=q[j].av.first;size_t n=cnt(q[j].av,sizeof(Vtx));widen_uv(v,n,b,e);reframe(v,n,b,e);}}
static void rect(Hud*h,float x0,float y0,float x1,float y1,Color c,float z){if(x1<=x0||y1<=y0)return;Pt p[6]={{x0,y0},{x1,y0},{x0,y1},{x1,y0},{x1,y1},{x0,y1}};orig_fill(h,p,6,c,z);}
static void settings(void){
 if(!loaded){loaded=1;wide=1;void*f=file_open("Carmelita_Gadget_Widescreen.txt","r");if(f){int c=file_get(f);if(c=='0'||c=='1')wide=c=='1';file_close(f);}}
 bool down=window&&get_attrib(window,0x00020001)&&get_key(window,293)==1; // GLFW_FOCUSED and F4
 if(down&&!held){wide=!wide;void*f=file_open("Carmelita_Gadget_Widescreen.txt","w");if(f){file_put(wide?'1':'0',f);file_put('\n',f);file_close(f);}}
 held=down;
}
static float max_depth(Mark a,Mark b){float z=0;Vtx*t=hud.tri.first,*l=hud.line.first;Quad*q=hud.quad.first;
 for(size_t i=a.tri;t&&i<b.tri;i++)if(t[i].z>=0&&t[i].z<=1.f)z=MAX(z,t[i].z);
 for(size_t i=a.line;l&&i<b.line;i++)if(l[i].z>=0&&l[i].z<=1.f)z=MAX(z,l[i].z);
 for(size_t j=a.quad;q&&j<b.quad;j++){Vtx*v=q[j].av.first;size_t n=cnt(q[j].av,sizeof(Vtx));for(size_t i=0;i<n;i++)if(v[i].z>=0&&v[i].z<=1.f)z=MAX(z,v[i].z);}
 return z;}
/* Intersect each scan line with the real portrait silhouette. A constant
 * x patch left dark wedges above and below it on widescreen displays. */
static float border_at(float y){
 Vtx *t=hud.tri.first;
 float x=-1000.f;
 for(size_t j=bg0;j+2<bg1;j+=3)for(int i=0;i<3;i++){
  Pt a=t[j+i].pos,b=t[j+(i+1)%3].pos;
  if((a.y<=y&&b.y>y)||(a.y>y&&b.y<=y)){
   float u=a.x+(b.x-a.x)*(y-a.y)/(b.y-a.y);
   if(u>x)x=u;
  }
 }
 return x;
}
static void clean_arc(float e,float z){
 enum {K=24};Pt strip[K*6];unsigned count=0;
 Color blue=((Vtx*)hud.tri.first)[bg0].color;
 float y=TOP+.407f*(BOTTOM-TOP),x=border_at(y);
 float width=portrait_art_w(e)*.048f;
 for(int i=1;i<=K;i++){
  float v=TOP+(.407f+.266f*i/K)*(BOTTOM-TOP),u=border_at(v);
  if(x> -e+width&&u> -e+width){
   Pt a={x-width,y},b={x-.12f,y},c={u-width,v},d={u-.12f,v};
   strip[count++]=a;strip[count++]=b;strip[count++]=c;
   strip[count++]=b;strip[count++]=d;strip[count++]=c;
  }
  x=u;y=v;
 }
 if(count)orig_fill(&hud,strip,count,blue,z);
}
/* Re-layer the actual three portrait passes, not native black geometry. The
 * background and portrait cover the old artwork; the thin border remains on top.
 * Track indices (not pointers) because CHud can reallocate during the draw. */
static void layer(Mark end,float e){if(!valid_ranges(end))return;
 float z=max_depth(first,end);const float dz=4.f/16777216.f;
 if(z>1.f-4.f*dz)return;
 /* Old artwork includes opaque and textured shards. Mask the whole
    gutter to just inside the first cell, then restore the frame and
    textured artwork over it. Never cache vector pointers across fills. */
 if(e>0){
  float right=slot_center(0,e)-24.f-gutter(e)*(11.f/12.f);
  int mode=hud.mode;set_mode(&hud,0);
  rect(&hud,-e,TOP,right,BOTTOM,(Color){26,19,10,128},z+dz);
  for(int r=0;r<=5;r++){
   float y=r==0?69.5f:r==5?342.5f:RY+((float)r-1.5f)*DY;
   Color c=(r==0||r==5)?(Color){100,54,8,128}:(Color){48,42,35,128};
   rect(&hud,-e,y-.46f,right,y+.46f,c,z+1.5f*dz);
  }
  if(e>45.f)clean_arc(e,z+3.5f*dz);
  /* Two short pieces of the old curved mask escape the portrait
   * pass and move into the cells. Fill only the affected spans, just
   * up to the icon edge. The frame and sprite lifts below still apply.
   * No change to the row dividers or the wide artwork in row three. */
  if(e>45.f){
   float limit=slot_center(0,e)-25.5f;
   if(limit>right){
    Color panel={26,19,10,128};
    rect(&hud,right-1.f,RY+1.f,limit,RY+22.f,panel,z+dz);
    rect(&hud,right-1.f,RY+DY-30.f,limit,RY+DY+11.f,panel,z+dz);
   }
  }
  set_mode(&hud,mode);
  Vtx *v=hud.tri.first,*l=hud.line.first;Quad *sprites=hud.quad.first;
  /* Retire any leftover solid triangles fully behind the underlay. */
  for(size_t i=first.tri;i+2<end.tri;i+=3){
   if((i>=bg0&&i<bg1)||(i>=rim0&&i<rim1)||frame_index(i,0)||footer_tri(i))continue;
   Bounds b=bounds(v+i,3);
   if(b.x1<=right&&b.y0>=TOP&&b.y1<=BOTTOM)v[i+1].pos=v[i+2].pos=v[i].pos;
  }
  for(size_t i=first.tri;i<end.tri;i++)if(frame_index(i,0))v[i].z=z+2*dz;
  for(size_t i=first.line;i<end.line;i++)if(frame_index(i,1))l[i].z=z+2*dz;
  for(size_t j=first.quad;j<end.quad;j++){
   Vtx *a=sprites[j].av.first;size_t n=cnt(sprites[j].av,sizeof(Vtx));
   if(!n||!a)continue;
   bool frame=frame_index(j,2);
   if(!frame){
    if(!sprites[j].tex||n!=6||backdrop_index(j,2))continue;
    Bounds b=bounds(a,n);
    if(af((b.x0+b.x1)*.5f-slot_center(0,e))>1.f||b.x1-b.x0<20.f||b.y0<92.f||b.y1>320.f)continue;
   }
   for(size_t k=0;k<n;k++)a[k].z=z+(frame?2.f:2.5f)*dz;
  }
 }
 Vtx*t=hud.tri.first;Quad*q=hud.quad.first;
 for(size_t i=bg0;i<bg1;i++)t[i].z=z+2*dz;
 for(size_t j=art0;j<art1;j++){Vtx*v=q[j].av.first;for(size_t i=0,n=cnt(q[j].av,sizeof(Vtx));i<n;i++)v[i].z=z+3*dz;}
 for(size_t i=rim0;i<rim1;i++)t[i].z=z+4*dz;
 if(log_count<3){void*f=file_open("Carmelita_GridLayout.log","a");if(f){file_print(f,"v0.155.5 grid layers bg=%u art=%u rim=%u wide extent=%.2f\n",(unsigned)(bg1-bg0),(unsigned)(art1-art0),(unsigned)(rim1-rim0),(double)e);file_close(f);}log_count++;}
}
static void merge_bounds(Bounds *b,Bounds t){b->x0=MIN(b->x0,t.x0);b->x1=MAX(b->x1,t.x1);b->y0=MIN(b->y0,t.y0);b->y1=MAX(b->y1,t.y1);}
static Bounds range_bounds(Mark a,Mark b){Vtx*t=hud.tri.first,*l=hud.line.first;Quad*q=hud.quad.first;Bounds r={1e9f,1e9f,-1e9f,-1e9f};
 if(t&&b.tri>a.tri)merge_bounds(&r,bounds(t+a.tri,b.tri-a.tri));
 if(l&&b.line>a.line)merge_bounds(&r,bounds(l+a.line,b.line-a.line));
 for(size_t j=a.quad;q&&j<b.quad;j++)merge_bounds(&r,bounds(q[j].av.first,cnt(q[j].av,sizeof(Vtx))));return r;}
static void prepare_frame(Mark end,float e){
 frame_map.valid=false;if(e<=0||!frame_n)return;
 Bounds b={1e9f,1e9f,-1e9f,-1e9f};
 for(unsigned k=0;k<frame_n;k++){
  Mark a=frames[k].a,z=frames[k].b;
  if(a.tri>z.tri||z.tri>end.tri||a.line>z.line||z.line>end.line||a.quad>z.quad||z.quad>end.quad)return;
  merge_bounds(&b,range_bounds(a,z));
 }
 float w=b.x1-b.x0,h=b.y1-b.y0;
 if(!(w>=20.f&&w<=150.f&&h>=20.f&&h<=150.f))return;
 float x=(b.x0+b.x1)*.5f,y=(b.y0+b.y1)*.5f;
 int col=(int)((x-LEFT)/80.f),row=(int)((y-CY)/DY+.5f);
 if(x<LEFT||(unsigned)col>=6||(unsigned)row>=3)return;
 float extent=MIN(70.0f,MIN(pitch(e)-8.f,DY-2.f));
 frame_map.x=x;frame_map.y=y;frame_map.tx=slot_center(col,e);frame_map.ty=RY+row*DY;
 frame_map.sx=extent/w;frame_map.sy=extent/h;frame_map.valid=true;
}
void MS text_hook(Hud*h,const void*f,const void*i,const void*str,float x,float y,float size,float sx,float sy,float w,float height,int ha,int va,const Color*off,const Color*sc,const Color*oi,float depth,bool wrap){
 bool tagged=scope&&h==&hud;Mark a=mark();
 orig_textbox(h,f,i,str,x,y,size,sx,sy,w,height,ha,va,off,sc,oi,depth,wrap);
 if(!tagged||footer_n>=64)return;Mark b=mark();Bounds r=range_bounds(a,b);
 if(r.y0>=BOTTOM-5.f&&r.y0<435.f&&r.y1<=448.f&&r.y1>r.y0&&r.x0>-80&&r.x1<720)footer[footer_n++]=(TextRange){a,b};
}
static void depth_vertices(Vtx*v,size_t n,float z){for(size_t k=0;v&&k<n;k++)v[k].z=z;}
static void footer_panel(Mark end,float e){if(e<=0||!footer_n)return;Mark now=mark();float z=max_depth(first,now),dz=8.f/16777216.f;if(z>1.f-4*dz)return;
 int mode=hud.mode;set_mode(&hud,0);rect(&hud,-e,BOTTOM,640.f+e,448.f,(Color){0,0,0,128},z+dz);set_mode(&hud,mode);
 Vtx*t=hud.tri.first,*l=hud.line.first;Quad*q=hud.quad.first;
 for(unsigned k=0;k<footer_n;k++){Mark a=footer[k].a,b=footer[k].b;
  if(b.tri<=end.tri&&a.tri<=b.tri)depth_vertices(t?t+a.tri:0,b.tri-a.tri,z+2*dz);
  if(b.line<=end.line&&a.line<=b.line)depth_vertices(l?l+a.line:0,b.line-a.line,z+2*dz);
  for(size_t j=a.quad;q&&j<b.quad&&j<end.quad;j++)depth_vertices(q[j].av.first,cnt(q[j].av,sizeof(Vtx)),z+2*dz);
 }
}
void MS portrait_fill(Hud*h,const Pt*p,int n,Color c,float z){bool tagged=scope&&h==&hud&&n==288;size_t a=mark().tri;orig_fill(h,p,n,c,z);if(tagged){bg0=a;bg1=mark().tri;portrait=true;}}
void MS portrait_tex(Hud*h,unsigned tex,const Pt*p,const Pt*uv,int n,Color c,float z){bool tagged=scope&&h==&hud&&portrait&&n==288;size_t a=mark().quad;orig_tex(h,tex,p,uv,n,c,z);if(tagged){art0=a;art1=mark().quad;}}
void MS portrait_line(Hud*h,Pt a,Pt b,float w,Color c,float z){bool tagged=scope&&h==&hud&&portrait;size_t start=mark().tri;orig_line(h,a,b,w,c,z);if(tagged){if(!rim1)rim0=start;rim1=mark().tri;}}
/* Remove the slide drawing from this frame's menu geometry. Do this
 * before the per-triangle wide transform, only in the owned slot. This
 * leaves the actual background and the assigned button unpainted. */
#ifdef BOARD_GRID
extern H bool board_cell(bool,float*,float*);
static void clear_donor(Mark a,Mark b,bool carm){
 float x,y;if(!board_cell(carm,&x,&y))return;
 if(carm){x=CX+80.f*x;y=CY+DY*y;}
 Vtx*t=hud.tri.first;Quad*q=hud.quad.first;
 for(size_t i=a.tri;t&&i+3<=b.tri;i+=3){
  Bounds r=bounds(t+i,3);
  if(r.x0<x-36||r.x1>x+36||r.y0<y-35||r.y1>y+35)continue;
  if(carm&&(frame_index(i,0)||(i>=bg0&&i<bg1)||(i>=rim0&&i<rim1)||footer_tri(i)))continue;
  /* Retain gold frame pieces on the fixed Sly screen. */
  Color c=t[i].color;
  if(!carm&&c.r>c.b*2&&c.g>c.b*2)continue;
  t[i+1].pos=t[i+2].pos=t[i].pos;
 }
 for(size_t j=a.quad;q&&j<b.quad;j++){
  if(!q[j].tex||q[j].flags[0]||(carm&&(frame_index(j,2)||footer_quad(j))))continue;
  Vtx*v=q[j].av.first;size_t n=cnt(q[j].av,sizeof(Vtx));if(!v||n!=6)continue;
  Bounds r=bounds(v,n);
  if(r.x0<x-40||r.x1>x+40||r.y0<y-36||r.y1>y+36||r.x1-r.x0<24)continue;
  for(int k=1;k<6;k++)v[k].pos=v[0].pos;
 }
}
#endif
void MS screen_hook(void*p,const void*f,const void*i,const void*w){
 const int*screen=p?*(const int**)((unsigned char*)p+8):0;
 if(scope){old_screen(p,f,i,w);return;}
 if(screen&&*screen==0x375&&!grid_visibility_allow_draw(p,w)){last_grid=0;applied_e=0;return;}
 /* Other HUD screens can be drawn between the menu and its pillar pass. */
 if(!screen||*screen!=0x375){
  if(!grid_shown()||!carm_active()){last_grid=0;applied_e=0;}
  old_screen(p,f,i,w);return;
 }
 last_grid=grid_shown()&&carm_active();
 if(!last_grid){
  applied_e=0;Mark start=mark();old_screen(p,f,i,w);
#ifdef BOARD_GRID
  clear_donor(start,mark(),false);
#endif
  return;
 }
 settings();scope=1;first=mark();footer_n=frame_n=backdrop_n=0;frame_map.valid=false;portrait=false;bg0=bg1=art0=art1=rim0=rim1=0;
 old_screen(p,f,i,w);Mark end=mark();Bounds b;float e=extra();
#ifdef BOARD_GRID
 clear_donor(first,end,true);
#endif
 grid_visibility_paint(p,end.tri>=first.tri?end.tri-first.tri:0,
  end.line>=first.line?end.line-first.line:0,end.quad>=first.quad?end.quad-first.quad:0);
 // During the opening/closing animation the portrait may not yet exist.
 // Wait for a valid authored frame rather than widening a partial mask.
 applied_e=e>0&&portrait_bounds(end,&b)?e:0;
 if(applied_e>0){prepare_frame(end,applied_e);expand(first,end,applied_e,true);wide_portrait(end,b,applied_e);}
 layer(end,applied_e);footer_panel(end,applied_e);scope=0;
 if(f){const char*s=wide?"F4  Layout: Wide":"F4  Layout: Classic";size_t n=0;while(s[n])n++;Str str={s,n,{0}};draw_label(f,i,&str,320.f-(float)n*2.8f,430.f,10.f,(Color){114,93,58,128});}
}
void MS pillar_hook(Hud*h,Color c,float z){
 float e=applied_e;if(h!=&hud||!last_grid||!grid_shown()||!carm_active()||e<=0){orig_pillar(h,c,z);return;}
 // Keep the native pillarbox depth in the title/footer gutters. Only the
 // central panel may occupy the extra width; mask the 8-unit outside margin.
 float sx=*(float*)(display+0x48),extent=320.f*(1.f/sx-1.f);
 orig_pillar(h,c,MAX(0.f,z-262000.f/16777216.f));
 rect(h,-extent,0,0,TOP,c,z);rect(h,640,0,640+extent,TOP,c,z);
 rect(h,-extent,BOTTOM,0,448,c,z);rect(h,640,BOTTOM,640+extent,448,c,z);
 rect(h,-extent,TOP,-e,BOTTOM,c,z);rect(h,640+e,TOP,640+extent,BOTTOM,c,z);
}
void MS badges_hook(const void*f,const void*i){if(!grid_shown()||!carm_active()){orig_badges(f,i);return;}
#ifdef BOARD_GRID
 extern H void board_grid_icon(float,float,float,float,float);
 if(applied_e>0)board_grid_icon(slot_center(0,applied_e),pitch(applied_e),RY,DY,.805f);
 else board_grid_icon(CX,80,CY,DY,1.f);
#endif
 Mark a=mark();orig_badges(f,i);expand(a,mark(),applied_e,false);}
bool MS cursor_hook(float*x,float*y){bool ok=orig_cursor(x,y);if(ok&&grid_shown()&&carm_active()&&*y>=TOP&&*y<BOTTOM&&applied_e>0){
 *x=unmap_x(*x,applied_e);
 if(*y>=RY-DY*.5f&&*y<RY+2.5f*DY)*y+=CY-RY;
 else if(*y>=RY+2.5f*DY)*y=BOTTOM;
 }return ok;}

/* ResetScreenObjs is called before native screen runtimes are removed. A live
 * menu in that exact world/generation must remain open. Any other open menu is
 * closed through SetGadgetMenu, after detaching only its obsolete screen handle.
 * That lets native code clear selection and release clock factor0 without ever
 * calling Reset/StopScreenObj on a potentially freed LO. Native reset itself
 * releases the old SCREENRT, its nested players and screen pause counter.
 */
static bool menu_generation_survives(const void *world){
 const void *menu_world=*(void* const*)(grid_gadget_state+0);
 const void *screen=*(void* const*)(grid_gadget_state+0x10);
 if(!world||menu_world!=world||!screen)return false;
 uint32_t serial=*(const uint32_t*)world;
 const GridScreenMap *map=(const GridScreenMap*)grid_screen_map;
 const GridScreenNode *node=map->first;
 for(size_t left=map->count;node&&left;--left,node=node->next)
  if(node->key==screen)return node->runtime&&*(const uint32_t*)(node->runtime+8)==serial;
 return false;
}
void MS grid_reset_screens(void *world){
 int character=*(const int*)(grid_gadget_state+0x28);
 if((unsigned)character<3&&!menu_generation_survives(world)){
  *(void**)(grid_gadget_state+0x10)=0;
  grid_set_gadget_menu(-1);
  *(void**)(grid_gadget_state+0)=world;
  last_grid=0;applied_e=0;portrait=false;frame_map.valid=false;
  footer_n=frame_n=backdrop_n=0;
 }
 grid_reset_screens_original(world);
}
#ifdef TEST
float test_map(float x,float e){return map_x(x,e);}float test_unmap(float x,float e){return unmap_x(x,e);}void test_set(int x){wide=x;loaded=1;} 
#endif
