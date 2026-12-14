/* Native Bentley gadget catalog integration, v0.149.0.
 * GADGETENT and the private GADGETMENU vector offset are independently
 * verified against this runtime's COFF symbols and SetGadgetMenu code.
 * The retail table has nine cells: four/four/one. Alarm Clock art is centered at
 * 375 despite the default first-column metadata. Native selection, mouse targeting, assignments,
 * button badges and saved apukCur slots all continue to use that one catalog.
 */
#include "officers.h"
#include "slide_mode.h"
#include "magnet_runtime.h"

typedef struct {int key,open,owned,selected,current;float x,y;unsigned flags;} MagnetMenuEntry;
typedef struct {MagnetMenuEntry *begin,*end,*capacity;} MagnetMenuVector;
typedef struct {char *p;size_t n;union{char local[16];size_t capacity;}u;} MagnetMenuString;
typedef struct {float x,y;} MMPt;
typedef struct {float r,g,b,a;} MMColor;
_Static_assert(sizeof(MagnetMenuEntry)==32&&sizeof(MagnetMenuString)==32,"native catalog and string ABI");

extern H unsigned char grid_gadget_state[],hud[];
extern H float mg90_screen_depth;
extern H MS void mg90_original_set_menu(int),mg90_original_icons(const void *,const void *);
extern H MS void *mg90_original_script(void *,int);
extern H MS bool mg90_original_open(int),mg90_original_owned(int),mg90_screen_visible(void *);
extern H MS void orig_fill(void *,const MMPt *,int,MMColor,float),set_mode(void *,int);
extern H MS void orig_textbox(void *,const void *,const void *,const void *,float,float,float,float,float,float,float,int,int,const MMColor *,const MMColor *,const MMColor *,float,bool);

static const unsigned char nothrow_tag;
static bool bentley_menu(void){
    return world_ptr&&P(grid_gadget_state,0)==world_ptr&&I(grid_gadget_state,0x28)==1
        &&I(grid_gadget_state,8)==0x376&&P(grid_gadget_state,0x10);
}
static MagnetMenuVector *catalog(void){return(void *)(grid_gadget_state+0x58);}
static size_t count(const MagnetMenuVector *v){
    uintptr_t b=(uintptr_t)v->begin,e=(uintptr_t)v->end,c=(uintptr_t)v->capacity;
    if(!b)return e||c?SIZE_MAX:0;
    return e>=b&&c>=e&&(e-b)%32==0&&(c-b)%32==0&&(c-b)/32<=256?(e-b)/32:SIZE_MAX;
}
static MagnetMenuEntry *find_magnet(void){
    MagnetMenuVector *v=catalog();size_t n=count(v);if(n==SIZE_MAX)return 0;
    for(size_t i=0;i<n;i++)if(v->begin[i].key==107)return v->begin+i;
    return 0;
}
static void append_magnet(void){
    if(!bentley_menu()||!mg84_current_bentley()||find_magnet())return;
    MagnetMenuVector *v=catalog();size_t n=count(v);if(n==SIZE_MAX||n>64)return;
    /* Verify the intended cell is vacant in this actual catalog, rather than
     * overwriting a stock gadget if another mod changes the retail roster. */
    MagnetMenuEntry *alarm=0;
    for(size_t i=0;i<n;i++)if(v->begin[i].key==36&&v->begin[i].x==175.f&&v->begin[i].y==315.f)alarm=v->begin+i;
    bool paired=n==9&&alarm;
    float x=paired?243.f:285.f,y=315.f;
    for(size_t i=0;i<n;i++){
        if(paired&&v->begin+i==alarm)continue;
        float dx=v->begin[i].x-x,dy=v->begin[i].y-y;
        if(dx>-70.f&&dx<70.f&&dy>-65.f&&dy<65.f){
            x+=110.f;if(x>505.f)return;i=(size_t)-1;
        }
    }
    if(v->end==v->capacity){
        size_t capacity=n<12?12:n*2;
        MagnetMenuEntry *fresh=native_new(capacity*sizeof(*fresh),&nothrow_tag);
        if(!fresh)return;
        for(size_t i=0;i<n;i++)fresh[i]=v->begin[i];
        MagnetMenuEntry *old=v->begin;size_t bytes=(uintptr_t)v->capacity-(uintptr_t)old;
        v->begin=fresh;v->end=fresh+n;v->capacity=fresh+capacity;
        if(old)native_delete(old,bytes);
    }
    /* Native badges sit 22 units to the right of the catalog anchor.
     * Move the existing entry after growth so navigation matches the art. */
    if(paired)for(size_t j=0;j<n;j++)if(v->begin[j].key==36)v->begin[j].x=353.f;
    *v->end++=(MagnetMenuEntry){107,-1,-1,-1,-1,x,y,7};
}
MS void mg90_set_menu(int character){mg90_original_set_menu(character);append_magnet();}
MS bool mg90_item_open(int key){return key==107&&bentley_menu()?true:mg90_original_open(key);}
MS bool mg90_item_owned(int key){return key==107&&bentley_menu()?true:mg90_original_owned(key);}

static void make_string(MagnetMenuString *s,const char *p){
    size_t n=0;while(p[n])++n;
    s->p=s->u.local;s->n=0;s->u.local[0]=0;
    if(n>15){char *allocated=native_new(n+1,&nothrow_tag);if(!allocated)return;s->p=allocated;s->u.capacity=n;}
    for(size_t i=0;i<=n;i++)s->p[i]=p[i];s->n=n;
}
MS void *mg90_gadget_script(void *result,int id){
    if(!slide_mode()&&(id==0x37a||id==0x37b)&&world_ptr&&P(grid_gadget_state,0)==world_ptr&&
       I(grid_gadget_state,0x28)==0&&I(grid_gadget_state,0x2c)==25&&I(grid_gadget_state,0x1c)==-1){
        MagnetMenuVector*v=catalog();size_t n=count(v);
        if(n!=SIZE_MAX)for(size_t i=0;i<n;i++)if(v->begin[i].key==25&&(v->begin[i].flags&1)){
            make_string(result,"Skateboard: Hold to ride. Square pushes, X ollies. Tap Square in air to flip. Circle grinds edges or catches ropes.");
            return result;
        }
    }
    if((id==0x37a||id==0x37b)&&bentley_menu()&&I(grid_gadget_state,0x2c)==107
        &&I(grid_gadget_state,0x1c)==-1&&find_magnet()){
        make_string(result,"Magnet Pole: Hold the assigned button behind a guard. Release after hooking or keep holding to auto-reel. Assign with L1, L2 or R2.");
        return result;
    }
    return mg90_original_script(result,id);
}

/* Paired outer and inner contours form the bevels and the horseshoe.
 * Keep the bottom-center assignment badge completely outside the art. */
static void magnet_icon(const void *font,const void *icons,const MagnetMenuEntry *e){
    (void)font;(void)icons;
    float cx=e->x+22.f,cy=(e->y-8.f)/1.1f;
    float x=cx+2.25f,y=cy-3.8f;
    float z=(mg90_screen_depth-100.f)/16777216.f;
    const float dz=3.f/16777216.f;
    const MMColor ink={13,12,20,128},shade={60,12,19,128},red={110,23,18,128},
        light={128,56,27,128},steel={79,104,117,128},glint={124,127,119,128},
        navy={29,46,64,128},amber={121,74,9,128},gold={128,116,41,128};
    int selected=I(grid_gadget_state,0x2c);
    if(selected==107||selected==36){
        MagnetMenuVector *v=catalog();
        for(MagnetMenuEntry *item=v->begin;item<v->end;item++)if(item->key==selected){
            float mid=item->x+22.f,top=(item->y-8.f)/1.1f-36.f;
            float l=mid-40.f,r=mid+40.f,b=top+72.f,w=2.75f;
            const MMColor frame={122,96,13,128};
            float bars[][4]={{l,top,r,top+w},{l,b-w,r,b},{l,top+w,l+w,b-w},{r-w,top+w,r,b-w}};
            for(int i=0;i<4;i++){
                float *a=bars[i];MMPt bar[]={{a[0],a[1]},{a[2],a[1]},{a[0],a[3]},
                 {a[2],a[1]},{a[2],a[3]},{a[0],a[3]}};
                orig_fill(hud,bar,6,frame,z);
            }
            z+=dz;break;
        }
    }
    static const signed char outline[][4]={
        {-20,-19,-5,-19},{-20,6,-5,4},{-16,15,-3,7},{-8,20,0,8},
        {7,20,3,7},{16,15,5,4},{20,6,5,1},{20,-19,5,-19}};
    static const signed char body[][4]={
        {-18,-17,-7,-17},{-18,5,-7,4},{-14,13,-4,9},{-7,18,0,10},
        {6,18,4,9},{14,13,7,5},{18,5,7,2},{18,-17,7,-17}};
    static const signed char face[][4]={
        {-18,-17,-9,-17},{-18,4,-9,3},{-14,12,-6,9},{-7,15,-1,11},
        {5,15,4,10},{12,11,8,6},{15,4,9,2},{15,-17,9,-17}};
    MMPt pts[42];
    /* Local X slopes down and right. Both polished tips face up-right. */
#define PT(a,b) ((MMPt){x+.738f*(a)-.45f*(b),y+.45f*(a)+.738f*(b)})
    for(int pass=0;pass<3;pass++){
        const signed char (*r)[4]=pass==0?outline:pass==1?body:face;
        int n=0;
        for(int i=0;i<7;i++){
            MMPt a=PT(r[i][0],r[i][1]),b=PT(r[i][2],r[i][3]),
                 c=PT(r[i+1][0],r[i+1][1]),d=PT(r[i+1][2],r[i+1][3]);
            pts[n++]=a;pts[n++]=b;pts[n++]=c;pts[n++]=b;pts[n++]=d;pts[n++]=c;
        }
        orig_fill(hud,pts,n,pass==0?ink:pass==1?shade:red,z);z+=dz;
    }
#define QUAD(C,A,B,D,E) do{MMPt v[]={A,B,D,B,E,D};orig_fill(hud,v,6,C,z);z+=dz;}while(0)
    QUAD(light,PT(-18,-6),PT(-15,-6),PT(-18,4),PT(-16,6));
    QUAD(light,PT(-18,4),PT(-16,6),PT(-14,12),PT(-10,13));
    QUAD(light,PT(9,-7),PT(11,-7),PT(9,2),PT(8,6));
    for(int i=-18;i<8;i+=25){
        QUAD(navy,PT(i,-17),PT(i+11,-17),PT(i,-7),PT(i+11,-7));
        QUAD(steel,PT(i,-17),PT(i+8,-17),PT(i,-9),PT(i+8,-9));
        QUAD(glint,PT(i,-17),PT(i+8,-17),PT(i,-15),PT(i+8,-16));
        QUAD(glint,PT(i+5,-16),PT(i+7,-16),PT(i,-10),PT(i+2,-10));
    }
#undef PT
#define S(a,b) ((MMPt){x+.90f*(a),y+.90f*(b)})
    /* Two sharp electric flashes continuing the angle of the pole caps. */
    QUAD(amber,S(19,-27),S(27,-27),S(6,-11),S(15,-14));
    QUAD(gold,S(20,-27),S(24,-27),S(6,-11),S(11,-13));
    QUAD(amber,S(6,-11),S(22,-16),S(12,-9),S(18,-12));
    QUAD(gold,S(15,-14),S(22,-16),S(3,1),S(3,1));
    QUAD(amber,S(-30,-13),S(-23,-7),S(-25,-3),S(-22,-5));
    QUAD(gold,S(-25,-3),S(-23,-7),S(-32,1),S(-32,1));
    QUAD(gold,S(-32,1),S(-27,0),S(-24,6),S(-24,6));
#undef S
#undef QUAD
}
#include "board_icon.inc"
MS void mg90_draw_icons(const void *font,const void *icons){
    board_stock_icon();
    MagnetMenuEntry *e=bentley_menu()?find_magnet():0;
    if(e&&mg90_screen_visible(P(grid_gadget_state,0x10))){
        int mode=I(hud,120);set_mode(hud,0);magnet_icon(font,icons,e);set_mode(hud,mode);
    }
    /* The native assigned-button badge is above our icon, at its original
     * catalog coordinates; it must remain visible in all three slots. */
    mg90_original_icons(font,icons);
}
