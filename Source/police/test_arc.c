#include "grid_native.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
unsigned char grid_scope_flag=1;
bool ob_wide_grid_scope(void){return grid_scope_flag!=0;}
static int direct,calls,seen,rev[128];static unsigned kinds[128];
void MS previous_grid(void*h,const Elem*e,const State*s){(void)h;rev[calls++]=s->reveal;const Poly*p=e->apoly.first;for(;p<(const Poly*)e->apoly.last;p++)kinds[seen++]=p->control;}
void MS grid_original_sprite(void*h,const Elem*e,const State*s){direct++;previous_grid(h,e,s);}
void* MS file_open(const char*a,const char*b){(void)a;(void)b;return NULL;}
int MS file_print(void*f,const char*s,...){(void)f;(void)s;return 0;}
int MS file_close(void*f){(void)f;return 0;}
const Elem* MS grid_art_filtered(void*g,const Elem*e,const State*s){(void)g;(void)s;return e;}
extern void MS grid_sprite_hook(void*,const Elem*,const State*);
extern void MS grid_filter_portrait(void*,const Elem*,const State*);
extern void MS grid_native_hook(void*,const Elem*,const State*,int);
static int native_calls,native_expected;
void MS grid_native_original(void*h,const Elem*e,const State*s,int group){
 assert(group==native_expected);native_calls++;previous_grid(h,e,s);
}
static float center(float t){return (((-132.3262f*t+288.2886f)*t-396.4911f)*t+271.3370f)*t+71.13965f;}
static int16_t fx(float x){return (int16_t)lroundf(x*16.f);}
static Poly make(int id,int prim,uint32_t rgba,int16_t*v,unsigned n){return (Poly){.primitive=prim,.control=id,.rgba=rgba,.axy={v,v+2*n,v+2*n}};}
static void reset(void){calls=seen=0;memset(rev,0,sizeof(rev));memset(kinds,0,sizeof(kinds));}
int main(void){
 State s={.m={.8f,0,0,0,0,.5f,0,0,788224,788368,0,0,0,0,0,1},.reveal=32767,.scale={1,1,1,1}};
 int16_t arc[4*33],thin[2*33],stroke[4*33];
 for(int i=0;i<=32;i++){float t=i/32.f,y=19+324*t,x=center(t);arc[i*4]=fx(x-4.2f);arc[i*4+1]=fx(y);arc[i*4+2]=fx(x+4.2f);arc[i*4+3]=fx(y);thin[i*2]=fx(x+12);thin[i*2+1]=fx(y);stroke[i*4]=fx(x-1);stroke[i*4+1]=fx(y);stroke[i*4+2]=fx(x+1);stroke[i*4+3]=fx(y);}
 int16_t panel[]={0,fx(19),fx(150),fx(19),0,fx(343),fx(150),fx(343)};
 int16_t icon[]={fx(160),fx(95),fx(190),fx(95),fx(170),fx(120)};
 Poly p[]={make(1,2,0x80000000,panel,4),make(2,2,0x80000000,arc,66),make(3,3,0x80000000,thin,33),make(4,2,0x80000000,stroke,66),make(5,1,0x80000000,icon,3)};
 Elem e={.idx=42,.kind=1,.apoly={p,p+5,p+5}};
 grid_sprite_hook(NULL,&e,&s);assert(seen==4&&kinds[0]==1&&kinds[1]==3&&kinds[2]==4&&kinds[3]==5&&calls==2&&rev[1]==32767-4-66);
 reset();direct=0;grid_filter_portrait(NULL,&e,&s);assert(direct==2&&seen==4);
 reset();grid_scope_flag=0;grid_filter_portrait(NULL,&e,&s);assert(seen==5&&calls==1);grid_scope_flag=1;
 reset();s.reveal=73;grid_sprite_hook(NULL,&e,&s);assert(calls==2&&rev[1]==3&&kinds[1]==3);s.reveal=32767;
 reset();State mask=s;memset(mask.scale,0,sizeof(mask.scale));mask.offset[3]=128;grid_sprite_hook(NULL,&e,&mask);assert(seen==5&&calls==1);
 reset();p[1].rgba=0x80406080;grid_sprite_hook(NULL,&e,&s);assert(seen==5);p[1].rgba=0x80000000;
 reset();s.m[8]+=40;grid_sprite_hook(NULL,&e,&s);assert(seen==5);s.m[8]-=40;
 // Test a native multi-strip representation of the same arc.
 Poly segments[8];for(unsigned i=0;i<8;i++)segments[i]=make(10+i,2,0x80000000,arc+i*16,10);
 e.apoly=(Vec){segments,segments+8,segments+8};reset();grid_sprite_hook(NULL,&e,&s);assert(calls==0);
 // A whole authored element becomes 32 separate short native draw calls.
 // Each short span was below the old late filter's 36-unit section threshold.
 Poly fragments[32];for(unsigned i=0;i<32;i++)fragments[i]=make(32+i,2,0x80000000,arc+i*4,4);
 e.apoly=(Vec){fragments,fragments+32,fragments+32};
 Poly snapshot[32];memcpy(snapshot,fragments,sizeof snapshot);State saved=s;
 reset();native_calls=0;native_expected=37;
 grid_native_hook(NULL,&e,&s,37);assert(native_calls==0&&seen==0);
 for(unsigned i=0;i<32;i++){
  Elem one=e;one.apoly=(Vec){fragments+i,fragments+i+1,fragments+i+1};
  grid_sprite_hook(NULL,&one,&s);
 }
 assert(seen==32); // The regression really defeats the old late-only hooks.
 reset();for(unsigned i=0;i<32;i++){
  Elem one=e;one.apoly=(Vec){fragments+i,fragments+i+1,fragments+i+1};
  grid_filter_portrait(NULL,&one,&s);
 }
 assert(seen==0); // Retained portrait remainder also handles short pieces.
 assert(!memcmp(fragments,snapshot,sizeof snapshot)&&!memcmp(&s,&saved,sizeof s));
 reset();grid_scope_flag=0;grid_native_hook(NULL,&e,&s,37);
 assert(native_calls==1&&seen==32);grid_scope_flag=1;
 reset();e.apoly=(Vec){p,p+5,p+5};native_calls=0;
 grid_native_hook(NULL,&e,&s,37);assert(native_calls==2&&seen==4&&kinds[3]==5);
 puts("PASS: pre-split native grid group/reveal and immutable source; all 32 short arc fragments removed before native cell transforms; classic mode delegated. Existing ordinary and filtered-art delegates; screenshot-derived thick band removed; thin line/filled stroke, black backing, icon, stencil, other screen, moved/colored shape and reveal budget preserved; split arc removed.");
}
