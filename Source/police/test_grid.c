#include <assert.h>
#include <stdio.h>
#include <math.h>
#define TEST 1
#define BOARD_GRID 1
#include "grid.c"
Hud hud; unsigned char display[96] __attribute__((aligned(16))); void *window=(void*)1;
/* Menu lifetime has its separate frozen-native fixture. This layout-only test
 * never calls its wrappers; keep these boundary definitions explicit. */
unsigned char grid_gadget_state[0x80],grid_screen_map[0x38];
void MS grid_set_gadget_menu(int character){(void)character;assert(!"layout fixture entered menu lifetime");}
void grid_visibility_paint(const void *p,size_t t,size_t l,size_t q){(void)p;(void)t;(void)l;(void)q;}
bool grid_visibility_allow_draw(const void *p,const void *world){(void)p;(void)world;return true;}
void MS grid_reset_screens_original(void *world){(void)world;assert(!"layout fixture entered native screen reset");}
void board_grid_icon(float a,float b,float c,float d,float e){}
bool board_cell(bool carm,float*x,float*y){*x=0;*y=1;return true;}
static Vtx ts[2048],ls[100],qs[400],rtgt[6];static Quad qq[4];static int active=1,shown=1,key=0,focus=1,drawn=0;static float cursor_x,cursor_y,pillar_z;
static void reset(void){backdrop_n=0;hud.tri=(Vec){ts,ts,ts+2048};hud.line=(Vec){ls,ls,ls+100};hud.quad=(Vec){qq,qq,qq+4};}
static void append(const Pt *p,int n,float z){Vtx*v=hud.tri.last;for(int j=0;j<n;j++)*v++=(Vtx){p[j],{0,0,0,128},z,{0,0}};hud.tri.last=v;}
bool MS carm_active(void){return active;}bool MS grid_shown(void){return shown;}
bool MS orig_cursor(float*x,float*y){*x=cursor_x;*y=cursor_y;return 1;}
void MS orig_badges(const void*f,const void*i){Pt p[3]={{168,161.5f},{180,160},{170,155}};append(p,3,.9f);}
void MS orig_pillar(Hud*h,Color c,float z){pillar_z=z;}
int MS get_key(void*w,int k){assert(k==293);return key;}int MS get_attrib(void*w,int a){return focus;}
void*MS file_open(const char*a,const char*b){return 0;}int MS file_get(void*f){return -1;}int MS file_put(int v,void*f){return v;}int MS file_close(void*f){return 0;}int MS file_print(void*f,const char*s,...){return 0;}
void MS orig_fill(Hud*h,const Pt*p,int n,Color c,float z){append(p,n,z);}void MS orig_tex(Hud*h,unsigned tex,const Pt*p,const Pt*u,int n,Color c,float z){for(int j=0;j<n;j++)qs[j]=(Vtx){p[j],c,z,{.35f+.002f*u[j].x,.80f-.001f*u[j].y}};qq[0]=(Quad){.tex=tex,.av={qs,qs+n,qs+400}};hud.quad.last=qq+1;}
void MS orig_line(Hud*h,Pt a,Pt b,float w,Color c,float z){Pt p[6]={a,b,a,a,b,b};append(p,6,z);assert(w==2.f);}
void MS set_mode(Hud*h,int mode){h->mode=mode;}
void MS orig_textbox(Hud*h,const void*f,const void*i,const void*str,float x,float y,float size,float sx,float sy,float w,float height,int ha,int va,const Color*off,const Color*sc,const Color*oi,float depth,bool wrap){Pt p[3]={{70,365},{90,390},{100,380}};append(p,3,.75f);}
void MS draw_label(const void*f,const void*i,const Str*s,float x,float y,float size,Color c){assert(s->len>0);drawn++;}
static const Pt *frame_pts;static int frame_count;
void MS previous_grid(void*h,const void*e,const void*st){append(frame_pts,frame_count,.8f);}
void MS grid_sprite_hook(void*h,const void*e,const void*s){previous_grid(h,e,s);}
void MS grid_filter_portrait(void*h,const void*e,const void*s){previous_grid(h,e,s);}
static void backdrop_origin_regression(void){
 const Pt p[6]={{138,180},{144,180},{138,196},{144,180},{144,196},{138,196}};
 for(int route=0;route<2;route++){
  reset();frame_n=0;scope=1;frame_pts=p;frame_count=6;
  if(route)grid_filtered_hook(&hud,0,0);else grid_background_hook(&hud,0,0);
  assert(backdrop_n==1);scope=0;
  for(int i=0;i<6;i++)ts[i].color=(Color){30,23,15,128};
  transform(ts,6,3,98.66667f,0,false,false,0);
  for(int i=0;i<6;i++){
   float px=p[i].x,e=98.66667f,a=-e+portrait_art_w(e)+4.f;
   float expected=px<LEFT?-e+px*(a+e)/LEFT:a+(px-LEFT)*(640.f+e-a)/(RIGHT-LEFT);
   assert(fabsf(ts[i].pos.x-expected)<.001f);
   assert(ts[i].pos.y==p[i].y);assert(ts[i].color.a==128);
  }
  for(int i=0;i<6;i++){ts[i].pos=p[i];ts[i].color=(Color){0,0,0,128};}
  transform(ts,6,3,98.66667f,0,false,false,0);
  for(int i=0;i<6;i++){assert(ts[i].pos.x==p[3*(i/3)].x);assert(ts[i].pos.y==p[3*(i/3)].y);}
  /* The same tiny shape at a native cell route remains an icon. Only its
   * native origin differentiates it; color and triangle dimensions do not. */
  reset();grid_sprite_hook(&hud,0,0);assert(!backdrop_n);
  transform(ts,6,3,98.66667f,0,false,false,0);
  assert(fabsf(ts[0].pos.x-map_x(p[0].x,98.66667f))>1.f);
  assert(fabsf(ts[0].pos.y-p[0].y)>.5f);
 }
 reset();
}
static void native_taser_extent_regression(void){
 /* Actual native CarmArt texture101 vertices before wide layout, captured
  * from the pre-fix final PE e59986e671e8f9437f46d3e0bdc2df589e1bb9129962dab5ec86f31d617c0a68.
  * Native art runs against the authored 640x480 hierarchy, not retail assets.
  * The 0.7083-unit miss at CX334-43 previously stretched this72.0044-wide
  * quad to94.6718 instead of scaling both axes by0.805. */
 const Vtx source[6]={
  {{290.29168701171875f,107.95825958251953f},{64,64,64,64},.2813732624053955f,{0,1}},
  {{362.29608154296875f,107.95825958251953f},{64,64,64,64},.2813732624053955f,{1,1}},
  {{290.29168701171875f,173.30943298339844f},{64,64,64,64},.2813732624053955f,{0,0}},
  {{290.29168701171875f,173.30943298339844f},{64,64,64,64},.2813732624053955f,{0,0}},
  {{362.29608154296875f,107.95825958251953f},{64,64,64,64},.2813732624053955f,{1,1}},
  {{362.29608154296875f,173.30943298339844f},{64,64,64,64},.2813732624053955f,{1,0}}
 };
 const float e=98.66667938232422f;Vtx v[6];Bounds b;
 reset();frame_n=0;
 for(int j=0;j<6;j++)v[j]=source[j];
 transform(v,6,3,e,0,false,false,2);b=bounds(v,6);
 assert(fabsf(b.x0-343.50220f)<.002f&&fabsf(b.x1-401.46574f)<.002f);
 assert(fabsf(b.y0-108.60840f)<.002f&&fabsf(b.y1-161.21609f)<.002f);
 assert(fabsf(b.x1-b.x0-57.96354f)<.002f&&fabsf(b.y1-b.y0-52.60770f)<.002f);
 assert(fabsf((v[1].pos.x-v[0].pos.x)/(source[1].pos.x-source[0].pos.x)
             -(v[2].pos.y-v[0].pos.y)/(source[2].pos.y-source[0].pos.y))<.00001f);
 for(int j=0;j<6;j++){
  assert(v[j].uv.x==source[j].uv.x&&v[j].uv.y==source[j].uv.y);
  assert(v[j].z==source[j].z&&v[j].color.r==64&&v[j].color.g==64&&v[j].color.b==64&&v[j].color.a==64);
 }
 /* Classic layout preserves exactly the same emitted vertices. */
 for(int j=0;j<6;j++)v[j]=source[j];
 transform(v,6,3,0,0,false,false,2);
 for(int j=0;j<6;j++)assert(v[j].pos.x==source[j].pos.x&&v[j].pos.y==source[j].pos.y);
 /* Native backdrop provenance still wins over an identical small rectangle. */
 backdrops[0]=(TextRange){{0,0,0},{0,0,1}};backdrop_n=1;
 for(int j=0;j<6;j++)v[j]=source[j];
 transform(v,6,3,e,0,false,false,2);b=bounds(v,6);
 assert(b.x1-b.x0>90.f);
 for(int j=0;j<6;j++)assert(v[j].pos.y==source[j].pos.y);
 backdrop_n=0;
 /* The new allowance does not relax the82-unit size or38-unit row limits. */
 for(int j=0;j<6;j++){v[j]=source[j];if(v[j].pos.x>334.f)v[j].pos.x=373.f;}
 transform(v,6,3,e,0,false,false,2);b=bounds(v,6);assert(b.x1-b.x0>100.f);
 for(int j=0;j<6;j++){v[j]=source[j];v[j].pos.y+=5.f;}
 transform(v,6,3,e,0,false,false,2);b=bounds(v,6);assert(b.x1-b.x0>90.f);
 reset();
}
static void frame_fragment_regression(void){
 const float sizes[][2]={{58,58},{42,48},{102,92},{118,104}};
 for(int row=0;row<3;row++)for(int col=0;col<6;col++)for(int z=0;z<4;z++){
  float cx=CX+80*col,cy=CY+DY*row,w=sizes[z][0],h=sizes[z][1];
  float l=cx-w/2,r=cx+w/2,t=cy-h/2,b=cy+h/2;
  Pt pieces[42];int n=0;
  for(int k=0;k<4;k++){
   float y=t+(b-t)*k/4,q=t+(b-t)*(k+1)/4;
   Pt a[6]={{l,y},{l+2,y},{l,q},{l+2,y},{l+2,q},{l,q}};
   for(int j=0;j<6;j++)pieces[n++]=a[j];
  }
  Pt sides[18]={{r-2,t},{r,t},{r-2,b},{r,t},{r,b},{r-2,b},
                {l,t},{r,t},{l,t+2},{r,t},{r,t+2},{l,t+2},
                {l,b-2},{r,b-2},{l,b},{r,b-2},{r,b},{l,b}};
  for(int j=0;j<18;j++)pieces[n++]=sides[j];
  reset();frame_n=0;scope=1;
  /* Native Draw copies one SPOLY at a time, not one whole-frame call. */
  for(int j=0;j<42;j+=6){frame_pts=pieces+j;frame_count=6;grid_frame_hook(&hud,0,0);}
  scope=0;assert(frame_n==7);
  prepare_frame(mark(),70.57f);assert(frame_map.valid);
  transform(ts,42,3,70.57f,0,false,false,0);
  Bounds box=bounds(ts,42);
  assert(fabsf(box.x1-box.x0-70.0f)<.002f&&fabsf(box.y1-box.y0-70.0f)<.002f);
  assert(fabsf((box.x0+box.x1)/2-slot_center(col,70.57f))<.002f);
  assert(fabsf((box.y0+box.y1)/2-(RY+row*DY))<.002f);
  for(int j=0;j<42;j++){
   assert(fabsf(ts[j].pos.x-(frame_map.tx+(pieces[j].x-cx)*70.0f/w))<.002f);
   assert(fabsf(ts[j].pos.y-(frame_map.ty+(pieces[j].y-cy)*70.0f/h))<.002f);
   assert(ts[j].color.a==128&&ts[j].z==.8f);
  }
  assert(ts[2].pos.x==ts[6].pos.x&&ts[2].pos.y==ts[6].pos.y);
 }
 frame_n=0;frame_map.valid=false;
}
void MS old_screen(void*p,const void*f,const void*i,const void*w){Pt arc[3]={{70,10},{90,60},{100,365}},a[288];Pt panel[6]={{0,6},{140,6},{0,355},{140,6},{140,355},{0,355}};for(int j=0;j<288;j++)a[j]=panel[j%6];append(arc,3,.70f);portrait_fill(&hud,a,288,(Color){20,30,40,128},.6f);portrait_tex(&hud,1,a,a,288,(Color){120,120,120,128},.61f);portrait_line(&hud,(Pt){140,50},(Pt){140,60},2,(Color){0,0,0,128},.62f);text_hook(&hud,f,i,0,0,0,12,1,1,200,0,1,0,0,0,0,.75f,true);
 Pt r[6]={{0,320},{640,320},{0,440},{0,440},{640,320},{640,440}};for(int j=0;j<6;j++)rtgt[j]=(Vtx){r[j],{128,128,128,128},.72f,{0,0}};qq[1]=(Quad){.tex=2,.flags={1},.av={rtgt,rtgt+6,rtgt+6}};hud.quad.last=qq+2;}
static Bounds mapped(float l,float t,float r,float b,float e,bool badge,bool tagged){
 Vtx v[6]={0};
 Pt q[6]={{l,t},{r,t},{l,b},{r,t},{r,b},{l,b}};
 for(int i=0;i<6;i++)v[i].pos=q[i];
 frame_n=0; (void)tagged;
 transform(v,6,3,e,0,false,badge,0);
 frame_n=0;
 return bounds(v,6);
}
static void check_slots(void){
 float backup=applied_e;
 const float extents[]={.5f,30.f,70.4f,80.f,98.66667f,140.f,232.f,525.3333f};
 for(int k=0;k<8;k++){
  float e=applied_e=extents[k];
  for(int i=0;i<6;i++)for(int j=0;j<3;j++){
   float x=CX+80.f*i,y=CY+DY*j;
   float tx=slot_center(i,e),ty=RY+DY*j;
   Bounds art=mapped(x-38.f,y-30,x+38.f,y+30,e,0,0);
   Bounds top={tx-35.f,ty-35.f,tx+35.f,ty-32.58f};
   Bounds bottom={tx-35.f,ty+32.58f,tx+35.f,ty+35.f};
   Bounds left={tx-35.f,ty-35.f,tx-32.58f,ty+35.f};
   Bounds right={tx+32.58f,ty-35.f,tx+35.f,ty+35.f};
   Bounds badge=mapped(x-20,y+8,x+8,y+36,e,1,0);
   assert(fabsf((art.x1-art.x0)/76.f-(art.y1-art.y0)/60.f)<.001f);
   assert(art.x0>left.x1&&art.x1<right.x0&&art.y0>top.y1&&art.y1<bottom.y0);
   assert(fabsf(left.x0+right.x1-2*tx)<.002f&&fabsf(top.y0+bottom.y1-2*ty)<.002f);
   assert(fabsf((right.x1-left.x0)-(bottom.y1-top.y0))<.002f);
   assert(left.x0>panel_start(e)&&right.x1<640.f+e);
   assert(badge.x0>tx+12.f&&badge.x1<tx+.5f*pitch(e)&&badge.y0>ty&&badge.y1<ty+DY*.5f);
   assert(top.y0>ty-DY*.5f&&bottom.y1<ty+DY*.5f);
   for(int a=-1;a<=1;a++)for(int b=-1;b<=1;b++){
    float ux,uy;cursor_x=tx+a*33.f;cursor_y=ty+b*33.f;
    assert(cursor_hook(&ux,&uy)&&fabsf(ux-x)<40.f&&fabsf(uy-y)<DY*.5f);
   }
  }
 }
 applied_e=backup;
}
static void verify_edge(float e){
 reset();bg0=0;bg1=288;
 float w=portrait_art_w(e);
 for(int i=0;i<48;i++){
  float f=i/48.f,g=(i+1)/48.f;
  float y=TOP+(BOTTOM-TOP)*f,v=TOP+(BOTTOM-TOP)*g;
  float x=-e+w-18*(f-.5f)*(f-.5f),u=-e+w-18*(g-.5f)*(g-.5f);
  Pt poly[6]={{-e,y},{x,y},{-e,v},{x,y},{u,v},{-e,v}};
  append(poly,6,.3f);
 }
 clean_arc(e,.65f);
 assert((Vtx*)hud.tri.last==ts+288+144);
 for(int j=288;j<432;j+=6){
  float y=ts[j].pos.y;
  assert(fabsf(ts[j+1].pos.x-border_at(y)+.12f)<.01f);
  assert(ts[j+1].pos.x-ts[j].pos.x>8.f);
  assert(ts[j+1].z==.65f);
  if(j>288)assert(ts[j-2].pos.x==ts[j+1].pos.x&&ts[j-2].pos.y==y);
 }
 bg0=bg1=0;reset();
}
int main(void){
 verify_edge(98.66667f);verify_edge(205.f);verify_edge(320.f);
 puts("PASS continuous curved portrait cleanup inset at three viewport widths");
 {reset();Mark z0=mark();float y=CY+DY;
 Pt vtx[]={{139,y},{158,y-23},{172,y+10},{137,y},{138,y},{139,y+5},{170,y},{174,y},{175,y+6},{238,y},{252,y},{241,y+5}};
 append(vtx,12,.5f);
 frames[0]=(TextRange){.a={.tri=6},.b={.tri=9}};frame_n=1;clear_donor(z0,mark(),true);
 assert(ts[0].pos.x==ts[1].pos.x&&ts[4].pos.x==138&&ts[7].pos.x==174&&ts[10].pos.x==252);
 frame_n=0;reset();puts("PASS old slide geometry removed, frame, margin and adjacent cell preserved");}int oid=0x375;struct {void *a;int *s;} player={0,&oid};*(float*)(display+0x48)=.75f;test_set(0);reset();screen_hook(&player,(void*)1,0,0);assert(ts[0].z==.70f);assert(ts[3].z>.75f);assert(qs[0].z>ts[3].z);assert(ts[291].z>qs[0].z);assert(ts[297].z==.75f);assert(ts[3].pos.x==0);assert(rtgt[2].pos.y==440);assert(drawn==1);assert(fabsf(qs[1].uv.x-.63f)<.001f);pillar_hook(&hud,(Color){0},.8f);assert(pillar_z==.8f);
 key=1;reset();screen_hook(&player,(void*)1,0,0);assert(wide==1);assert(fabsf(ts[3].pos.x+applied_e)<.02f);assert(ts[0].pos.y==TOP&&ts[2].pos.y==TOP&&ts[2].pos.x==ts[0].pos.x);assert(ts[3].pos.y==TOP&&ts[5].pos.y==BOTTOM);assert(ts[297].pos.x==70&&ts[297].pos.y==365);assert(footer_n==1);assert(portrait_w(applied_e)>190.f);assert(fabsf(ts[4].pos.x-(-applied_e+portrait_art_w(applied_e)))<.01f);assert(fabsf(slot_center(0,applied_e)-pitch(applied_e)*.5f-panel_start(applied_e))<.01f);assert(fabsf(qs[1].pos.x-ts[4].pos.x)<.01f);assert(qs[1].uv.x-qs[0].uv.x>.35f);assert(qs[0].uv.x>=0.f&&qs[1].uv.x<=1.f);assert(fabsf(640.f+applied_e-slot_center(5,applied_e)-pitch(applied_e)*.5f)<.001f);for(int j=0;j<6;j++)assert(rtgt[j].pos.x==0&&rtgt[j].pos.y==0);assert(ts[297].z>ts[342].z);assert(ts[301].pos.x>136.f&&ts[301].pos.x<136.5f);assert(ts[300].z<ts[3].z);assert(fabsf(applied_e-98.66667f)<.02f);pillar_hook(&hud,(Color){0},.8f);assert(pillar_z<.8f);reset();screen_hook(&player,(void*)1,0,0);assert(wide==1);key=0;reset();screen_hook(&player,(void*)1,0,0);
 for(float x=-100;x<=750;x+=.5f){float e=106.66667f;assert(fabsf(test_unmap(test_map(x,e),e)-x)<.002f);assert(test_map(x+.5f,e)>test_map(x,e));}
 check_slots();backdrop_origin_regression();native_taser_extent_regression();frame_fragment_regression();
 cursor_x=test_map(330,extra());cursor_y=150;float x,y;cursor_hook(&x,&y);assert(fabsf(x-330)<.002f);reset();badges_hook(0,0);assert(fabsf(ts[0].pos.x-slot_center(0,extra())-MIN(34.f,pitch(extra())*.5f-12.f))<.002f);
 active=0;reset();screen_hook(&player,(void*)1,0,0);assert(ts[3].z==.6f);assert(ts[3].pos.x==0);cursor_hook(&x,&y);assert(x==cursor_x);pillar_hook(&hud,(Color){0},.8f);assert(pillar_z==.8f);
 active=1;oid=0x370;reset();screen_hook(&player,(void*)1,0,0);assert(ts[3].z==.6f);assert(ts[3].pos.x==0);
 puts("PASS 1477 grid. Complete frame normalization covers compact and oversized native geometry, separate polygon calls and all 18 cells; shared corners remain joined. Native layers, portrait UVs, footer, F4, classic mode, other characters and screens. All 18 slots at eight widths, square frames, isotropic art, assigned badges, mouse remap and panel clearances.");return 0;}
