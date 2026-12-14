/* Draw immediately before the native slot badge, outside the badge scale.
 * The Carm grid uses a scrolled 36-byte cell vector. Sly has fixed cells. */
extern H MS bool grid_shown(void);
extern H MS void *board_cells(OBVector*);
#include "deck_art.h"
static void deck_art(float x,float y,float scale){
 int mode=I(hud,120);set_mode(hud,0);
 const float step=scale*.116f;unsigned j=0;
 for(unsigned i=0;i<sizeof(art_layers)/sizeof(art_layers[0]);i++){
  MMPt v[72];unsigned n=art_layers[i].n;
  for(unsigned k=0;k<n;k++,j++)
   v[k]=(MMPt){x+art_points[j][0]*step,y+art_points[j][1]*step};
  MMColor c={art_layers[i].r,art_layers[i].g,art_layers[i].b,128};
  orig_fill(hud,v,n,c,(mg90_screen_depth-152.f+2.f*i)/16777216.f);
 }
 set_mode(hud,mode);
}
/* Find the unlocked cell in the current viewport, also after scrolling.
 * The same lookup drives suppression of the donor and placement of the art. */
bool board_cell(bool carm,float *x,float *y){
 if(slide_mode()||!world_ptr||P(grid_gadget_state,0)!=world_ptr||I(grid_gadget_state,0x28)!=0||
    !P(grid_gadget_state,0x10)||!mg90_screen_visible(P(grid_gadget_state,0x10)))return false;
 if(!carm){
  MagnetMenuVector*v=catalog();size_t n=count(v);if(n==SIZE_MAX)return false;
  for(size_t i=0;i<n;i++){
   MagnetMenuEntry *e=v->begin+i;
   if(e->key==25&&(e->flags&1)){
    *x=e->x+26.5f;*y=(e->y-8.f)/1.1f+5.5f;return true;
   }
  }
  return false;
 }
 OBVector cells={0};board_cells(&cells);bool found=false;
 uintptr_t p=(uintptr_t)cells.begin,z=(uintptr_t)cells.end,cap=(uintptr_t)cells.capacity;
 if(p&&p<=z&&z<=cap&&(z-p)%36==0&&cap-p<65536){
  for(;p<z;p+=36){
   if(I((void*)p,0)!=25||!B((void*)p,20)||!B((void*)p,21))continue;
   float col=(F((void*)p,12)-171.5f)/80.f,row=(F((void*)p,16)-147.f)/80.f;
   if(col>=-.01f&&col<5.01f&&row>=-.01f&&row<2.01f){*x=col;*y=row;found=true;}
   break;
  }
  native_delete(cells.begin,cap-(uintptr_t)cells.begin);
 }
 return found;
}
void board_grid_icon(float first,float pitch,float cy,float dy,float scale){
 float x,y;if(board_cell(true,&x,&y))deck_art(first+pitch*x,cy+dy*y,scale);
}
static void board_stock_icon(void){
 float x,y;if(!grid_shown()&&board_cell(false,&x,&y))deck_art(x,y,1);
}
