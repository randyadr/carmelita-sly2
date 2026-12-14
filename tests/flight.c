/* Build with gcc -Os -ffunction-sections -fdata-sections tests/flight.c -Wl,--gc-sections -lm -o build/flight */
#include <math.h>
#include <assert.h>
#include <stdio.h>
#include "../Source/police/officers.c"
unsigned char police[256];
MS float native_cos(float x){return cosf(x);}
MS float native_sin(float x){return sinf(x);}
MS float native_atan2(float y,float x){return atan2f(y,x);}
MS int game_log(const char*msg,...){return 0;}
MS void *native_wfopen(const uint16_t*a,const uint16_t*b){return 0;}
MS size_t native_fwrite(const void*a,size_t b,size_t c,void*d){return 0;}
MS int native_fclose(void*a){return 0;}
float ob_clip_length(int c){return .5f;}
typedef struct {float l[3],h[3];} Box;
static Box blocks[5];
static int count;
MS bool native_clear(const OBVec3*a,const OBVec3*b){
 float x[]={a->x,a->y,a->z},y[]={b->x,b->y,b->z};
 for(int k=0;k<count;k++){
  float t=0,u=1;
  for(int j=0;j<3;j++){
   float d=y[j]-x[j],p=blocks[k].l[j]-x[j],q=blocks[k].h[j]-x[j];
   if(fabsf(d)<1e-6f){if(p>0||q<0){t=2;break;}}
   else {t=max(t,min(p/d,q/d));u=min(u,max(p/d,q/d));}
  }
  if(t<=u)return false;
 }
 return true;
}
MS bool native_drop(OBVec3*a,float up,float down,bool mode){
 if(a->z+up<0||a->z+down>0)return false;
 a->z=0;return true;
}
static void run(int test,int rate){
 zero(&team,sizeof(team));zero(flight,sizeof(flight));count=0;
 OBVec3 player={1900,0,0};
 if(test==1)blocks[count++]=(Box){{620,-430,-10},{850,430,3000}};
 if(test==2)blocks[count++]=(Box){{620,-2000,-10},{850,2000,720}};
 if(test==3||test==6){
  blocks[count++]=(Box){{500,-1900,-10},{900,1900,900}};
  blocks[count++]=(Box){{-150,-1900,760},{900,1900,950}};
 }
 if(test==4)blocks[count++]=(Box){{620,-5000,-10},{850,5000,5000}};
 if(test==5)blocks[count++]=(Box){{1490,-370,-10},{1660,-150,2500}};
 float dt=1.f/rate;
 for(int i=0;i<2;i++){
  Officer*o=team.officer+i;o->pos=(OBVec3){0,i?260:-260,0};o->slot=-1;
  assert(begin_flight(o,i,player));
 }
 for(int n=0;n<rate*12;n++){
  if(test==6&&n<rate*4)player.x+=470*dt;
  for(int i=0;i<2;i++){
   Officer*o=team.officer+i;OBVec3 old=o->pos;
   if(!flight[i].phase)continue;
   flight_tick(o,i,dt,player);
   assert(flight_distance(old,o->pos)<1101*dt);
   assert(air_corridor(old,o->pos));
   assert(flight_peer_clear(old,o->pos,i));
   if(test==4)assert(o->pos.x<620);
  }
 }
 for(int i=0;i<2;i++){
  Officer*o=team.officer+i;
  if(test!=4&&(flight[i].phase||distance(o->pos,player)>620)){
   fprintf(stderr,"Stalled case %d at %d Hz, officer %d at %g %g %g phase %d\n",test,rate,i,o->pos.x,o->pos.y,o->pos.z,flight[i].phase);
   assert(0);
  }
 }
 printf("PASS flight case %d at %d Hz\n",test,rate);
}
int main(void){
 for(int k=0;k<7;k++)for(int r=30;r<=120;r*=2)run(k,r);
}
