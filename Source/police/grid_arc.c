#include "grid_native.h"
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define ABS(a) ((a)<0?-(a):(a))
#define H __attribute__((visibility("hidden")))
extern H bool ob_wide_grid_scope(void);
extern H void MS previous_grid(void*,const Elem*,const State*);
extern H void MS grid_original_sprite(void*,const Elem*,const State*);
extern H void MS grid_native_original(void*,const Elem*,const State*,int);
extern H const Elem* MS grid_art_filtered(void*,const Elem*,const State*);
typedef void (MS *GridDraw)(void*,const Elem*,const State*);
extern void* MS file_open(const char*,const char*);
extern int MS file_print(void*,const char*,...);
extern int MS file_close(void*);
typedef struct {float x,y;} Pt;
typedef struct {float x0,y0,x1,y1,area; unsigned n;} Geo;
static unsigned count(Vec v,unsigned size,unsigned max){uintptr_t a=(uintptr_t)v.first,b=(uintptr_t)v.last;return a&&b>=a&&(b-a)%size==0&&(b-a)/size<=max?(unsigned)((b-a)/size):0;}
static float effective(uint32_t rgba,unsigned i,const State*s){return MAX(0.f,MIN(255.f,((rgba>>(i*8))&255)*s->scale[i]+s->offset[i]));}
/* Native 640x448 HUD canvas. The photographed arc is not the mod's 2-unit
   FillScreenLine; this fit uses the measured center of the surviving black
   band, normalized against the native 4:3 canvas in two user screenshots. */
static float arc_x(float y){float t=(y-19.f)/324.f;return (((-132.3262f*t+288.2886f)*t-396.4911f)*t+271.3370f)*t+71.13965f;}
static bool inside(Pt p,float tol){return p.y>=8.f&&p.y<=355.f&&p.x>=48.f&&p.x<=158.f&&ABS(p.x-arc_x(p.y))<=tol;}
static Pt project(const State*s,const int16_t*v){float x=v[0]/16.f,y=v[1]/16.f;return (Pt){(s->m[0]*x+s->m[4]*y+(s->m[8]-788224.f))*1.25f,(s->m[1]*x+s->m[5]*y+(s->m[9]-788368.f))*2.f};}
static bool visible_black(const Poly*p,const State*s){return effective(p->rgba,0,s)<=13.f&&effective(p->rgba,1,s)<=13.f&&effective(p->rgba,2,s)<=13.f&&effective(p->rgba,3,s)>1.f;}
static bool measure(const Poly*p,const State*s,Geo*g){
 *g=(Geo){1e6f,1e6f,-1e6f,-1e6f,0,0};
 unsigned n=count(p->axy,4,8192);if(n<3||(p->primitive!=1&&p->primitive!=2)||!visible_black(p,s))return false;
 if(p->fVertexBytes&&count(p->ab,1,8192)<n)return false;
 const int16_t*v=p->axy.first;const uint8_t* flags=p->ab.first;
 Pt first=project(s,v),a=first,b=first; bool fit=true;
 for(unsigned i=0;i<n;i++){
  Pt q=project(s,v+i*2);if(!(ABS(q.x)<8192&&ABS(q.y)<8192))return false;
  g->x0=MIN(g->x0,q.x);g->x1=MAX(g->x1,q.x);g->y0=MIN(g->y0,q.y);g->y1=MAX(g->y1,q.y);
  if(!inside(q,15.f))fit=false;
  if(i>=2&&(!p->fVertexBytes||!(flags[i]&128))){
   Pt z=p->primitive==1?first:a;float area=.5f*ABS((b.x-z.x)*(q.y-z.y)-(b.y-z.y)*(q.x-z.x));g->area+=area;
   if(area>.05f){Pt mid={(z.x+b.x+q.x)/3.f,(z.y+b.y+q.y)/3.f};if(!inside(mid,15.f))fit=false;}
  }
  a=b;b=q;
 }
 g->n=n;
 float h=g->y1-g->y0;
 /* Filled narrow band, not a line strip, large black backing, or hair/icon
    polygon. Individual triangles in a split band have about half its width. */
 return fit&&h>=4.f&&g->area/h>=2.45f&&g->area/h<=16.f;
}
static bool mask_state(const State*s){return s->scale[0]==0.f&&s->scale[1]==0.f&&s->scale[2]==0.f&&s->scale[3]==0.f;}
static unsigned logged;
static void log_shape(const Elem*e,const Poly*p,unsigned i,const Geo*g,bool removed){
 if(logged>=100||!g->n||g->y1-g->y0<7||g->x1<46||g->x0>159||g->y1<8||g->y0>355)return;
 void*f=file_open("Carmelita_GridArc.log","a");if(!f){logged=100;return;}
 file_print(f,"v0.155.5 elem=%u poly=%u prim=%u rgba=%08x verts=%u bounds=(%.2f,%.2f)-(%.2f,%.2f) area=%.2f %s\n",e->idx,i,(unsigned)p->primitive,p->rgba,g->n,(double)g->x0,(double)g->y0,(double)g->x1,(double)g->y1,(double)g->area,removed?"filtered arc":"retained");
 file_close(f);logged++;
}
static void draw_range(GridDraw draw,void*h,const Elem*e,const State*s,unsigned first,unsigned last,int reveal){
 if(first>=last||reveal<=0)return;
 Elem tmp=*e;State st=*s;st.reveal=reveal;tmp.apoly.first=(Poly*)e->apoly.first+first;tmp.apoly.last=tmp.apoly.cap=(Poly*)e->apoly.first+last;draw(h,&tmp,&st);
}
static void filter(GridDraw draw,void*h,const Elem*e,const State*s,bool portrait_remainder){
 if(!ob_wide_grid_scope()||!e||!s||e->kind!=1||mask_state(s)||s->reveal<=0){draw(h,e,s);return;}
 unsigned n=count(e->apoly,sizeof(Poly),16384);if(!n){draw(h,e,s);return;}
 const Poly*p=e->apoly.first;Geo g;float ymin=1e6f,ymax=-1e6f;unsigned candidates=0;float area=0;
 for(unsigned i=0;i<n;i++)if(measure(p+i,s,&g)){ymin=MIN(ymin,g.y0);ymax=MAX(ymax,g.y1);area+=g.area;candidates++;}
 /* The complete native stroke may be split across multiple polygons. The
    long span/coverage gate avoids treating small icons as an arc. Separately
    recognize narrow long sections so individually authored arc strips work. */
 bool full=candidates&&ymax-ymin>=155.f&&area>=280.f;
 unsigned start=0;int reveal=s->reveal,run_reveal=reveal;
 for(unsigned i=0;i<n;i++){
  unsigned nv=count(p[i].axy,4,8192);int left=MAX(0,reveal-(int)nv);
  bool fit=measure(p+i,s,&g);
  /* DrawFiltered is the native portrait's retained-background path.
   * Its source can already have discarded most of the old border. A short
   * remaining segment still qualifies by the same narrow curve, color and
   * filled-width tests; normal sprite/icon paths keep the long-span gate. */
  bool drop=fit&&(full||portrait_remainder||(g.y1-g.y0>=36.f&&g.area/(g.y1-g.y0)>=3.1f));
  if(visible_black(p+i,s)&&g.n&&g.y1-g.y0>=20.f)log_shape(e,p+i,i,&g,drop);
  if(drop){draw_range(draw,h,e,s,start,i,run_reveal);start=i+1;run_reveal=left;}
  reveal=left;
 }
 if(!start)draw(h,e,s);else draw_range(draw,h,e,s,start,n,run_reveal);
}
void MS grid_sprite_hook(void*h,const Elem*e,const State*s){filter(previous_grid,h,e,s,false);}
/* CPcCarmGadgetArt::DrawFiltered bypasses the ordinary sprite delegate.
 * Its retained portrait fragments need the same source filter. Preserve
 * this path's own original delegate, including outside the wide grid. */
void MS grid_filter_portrait(void*h,const Elem*e,const State*s){filter(grid_original_sprite,h,e,s,true);}

/* Filtering only at CHud::DrawSprite is too late: the native grid splits a
 * border into individual polygons and can move the narrow leftovers as if
 * they belonged to the first cell. Inspect the original whole element first,
 * while the complete border still shares its authored coordinate system.
 *
 * The UI renderer is synchronous. Save/restore the fourth native argument so
 * a nested native draw cannot change its caller's group. The existing three-
 * argument sprite delegates remain untouched; they never read this value.
 */
/* CScreenPlayer::Draw uses Filtered(), not DrawFiltered(), on the live
 * grid route: one first call at 0x6740ad and three chained calls at 0x6740cd.
 * Keep the returned element's origin until the immediately following grid
 * draw. A shortened native portrait remainder must use the short-piece rule
 * before the native grid can mistake its surviving border for a cell icon.
 * Source art and native PART vectors remain borrowed and immutable. */
static const Elem *retained_art;
static const State *retained_state;
const Elem* MS grid_art_first(void*g,const Elem*e,const State*s){
 const Elem*out=grid_art_filtered(g,e,s);
 retained_art=ob_wide_grid_scope()&&out!=e?out:0;
 retained_state=retained_art?s:0;
 return out;
}
const Elem* MS grid_art_next(void*g,const Elem*e,const State*s){
 bool remainder=retained_art==e&&retained_state==s;
 const Elem*out=grid_art_filtered(g,e,s);
 retained_art=ob_wide_grid_scope()&&(out!=e||remainder)?out:0;
 retained_state=retained_art?s:0;
 return out;
}
static int native_group;
static void MS native_delegate(void*g,const Elem*e,const State*s){grid_native_original(g,e,s,native_group);}
void MS grid_native_hook(void*g,const Elem*e,const State*s,int group){
 bool remainder=retained_art==e&&retained_state==s;
 retained_art=0;retained_state=0;
 int previous=native_group;native_group=group;
 filter(native_delegate,g,e,s,remainder);
 native_group=previous;
}
