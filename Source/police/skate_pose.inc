/* The renderer supplies world-space skinning matrices. Build one rigid
 * correction per joint, then reuse it for every costume and outline. */
typedef struct {V src,dst,x,y,z;float w;} Socket;
typedef struct {Socket upper,lower,end;} Limb;
typedef struct {Limb arm[2],leg[2];Socket fingers[3],torso;} Stance;
static V turn_axis(V p,V a,V b){
 V k=perp(a,b);
 float d=dot(a,b);
 if(d<-.9998f){
  V axis=unit(perp(a,__builtin_fabsf(a.z)<.8f?v(0,0,1):v(1,0,0)));
  return sub(scale(axis,2*dot(p,axis)),p);
 }
 return add(p,add(perp(k,p),scale(perp(k,perp(k,p)),1/(1+d))));
}
static Socket arc(V src,V dst,V from,V to,float w){
 from=unit(from);to=unit(to);
 return (Socket){src,dst,turn_axis(v(1,0,0),from,to),turn_axis(v(0,1,0),from,to),turn_axis(v(0,0,1),from,to),w};
}
static V apply_axes(const Socket*s,V d){
 return add(scale(s->x,d.x),add(scale(s->y,d.y),scale(s->z,d.z)));
}
static void frame(Socket*s,void*joint,V x,V y,V z){
 const float *m=(const float*)((char*)joint+64);
 V a=unit(col(m,0)),b=unit(col(m,1)),c=unit(col(m,2));
 if(!(dot(perp(a,b),c)>.96f))return;
 s->x=add(scale(x,a.x),add(scale(y,b.x),scale(z,c.x)));
 s->y=add(scale(x,a.y),add(scale(y,b.y),scale(z,c.y)));
 s->z=add(scale(x,a.z),add(scale(y,b.z),scale(z,c.z)));
}
static bool fit_limit(Limb*l,V a,V b,V c,V start,V goal,V pole,float w,float maxReach){
 float u=dot(sub(b,a),sub(b,a)),r=dot(sub(c,b),sub(c,b));
 V d=sub(goal,start);
 float len=dot(d,d);
 if(!(u>225&&u<11664&&r>225&&r<11664&&len>100&&len<90000&&w>0))return false;
 d=unit(d);
 V bend=unit(sub(pole,scale(d,dot(d,pole))));
 if(!(dot(bend,bend)>.9f))return false;
 float reach=clamp(sqrt_(len),__builtin_fabsf(sqrt_(u)-sqrt_(r))+.5f,(sqrt_(u)+sqrt_(r))*maxReach);
 float along=.5f*(reach+(u-r)/reach);
 V mid=add(start,add(scale(d,along),scale(bend,sqrt_(clamp(u-along*along,0,u)))));
 V end=add(start,scale(d,reach));
 l->upper=arc(a,start,sub(b,a),sub(mid,start),w);
 l->lower=arc(b,mid,sub(c,b),sub(end,mid),w);
 l->end=arc(c,end,sub(c,b),sub(end,mid),w);
 return true;
}
static bool fit(Limb*l,V a,V b,V c,V start,V goal,V pole,float w){
 return fit_limit(l,a,b,c,start,goal,pole,w,.982f);
}
static bool carry_fit(Limb*l,void**xf,V wrist,float lift,float cast,float w){
 if(!xf[18]||!xf[21]||I(xf[18],0xe4)!=29||I(xf[21],0xe4)!=31)return false;
 V a=position(xf[18]),b=position(xf[21]);
 float swing=clamp(dot(sub(wrist,a),ride.forward)*.135f,-6,6);
 V goal=add(a,local(9+swing+8*lift+16*cast,-25-3*cast,-68+10*lift-7*cast));
 return fit(l,a,b,wrist,a,goal,local(-1,-.06f,-.4f),w);
}
/* Pose the glove from the rig's bind axes. The far rim runs between the
 * long fingers and thumb. An animated fist must not fold the fingers twice. */
static void hold_rail(Stance*s,void**xf){
 V wrist=s->arm[0].end.dst;
 for(int i=0;i<4;i++){
  int k=23+2*i;
  if(!xf[k])continue;
  V src=position(xf[k]);
  if(!(dot(sub(src,ride.wrist),sub(src,ride.wrist))<2500))continue;
  float sn,cs;
  sincos_(i==3?.63f:i==2?-.135f:i?-.013f:-.035f,&sn,&cs);
  V x=ride.railX,y=add(scale(ride.railY,-cs),scale(ride.railZ,-sn));
  V z=add(scale(ride.railY,sn),scale(ride.railZ,-cs));
  float a=i?.81157f:-.95589f,b=i?.58426f:-.29372f;
  Socket*t=i?&s->fingers[i-1]:&s->arm[0].end;
  if(i){
   V pivot=i==1?v(-8.1f,22.6f,-.3f):i==2?v(1,21.4f,.04f):v(8.4f,15.3f,6.35f);
   V dst=add(wrist,add(scale(x,pivot.x),add(scale(ride.railY,pivot.y),scale(ride.railZ,pivot.z))));
   *t=arc(src,dst,x,x,ride.grasp);
  }
  frame(t,xf[k],scale(x,-1),add(scale(y,a),scale(z,b)),sub(scale(y,b),scale(z,a)));
 }
}
/* A common stance through push, flight, catch and rollout keeps the
 * native jump's foot rotations from carrying over into a ground stroke. */
static V pivot_point(const Socket*t,V a){
 return add(t->dst,apply_axes(t,sub(a,t->src)));
}
static __attribute__((noinline)) void skate_stance(Stance*s,void**xf,V*body,float out,float reach,float lift,float contact,float flip,float settle){
 if(!xf[91]||!xf[89]||I(xf[91],0xe4)!=24||I(xf[89],0xe4)!=25)return;
 V p=ride.deckCenter;
 V hips=mix(position(xf[91]),position(xf[89]),.5f);
 if(!(dot(sub(hips,p),sub(hips,p))<260*260))return;
 float sn,cs,now=F(clock_state,0);
 sincos_(clamp(now-ride.catchTime,0,3600)*3.35f,&sn,&cs);
 bool grind=ride.rail||ride.edge;
 float bank=clamp(.65f*ride.turn+.3f*sn,-1,1);
 float sink=1-ease((now-ride.catchTime)/.22f);
 float tuck=ride.tuck,age=now-ride.dropTime;
 float pop=ride.air?ease(age/.095f)*(1-ease((age-.095f)/.18f)):0;
 float guide=ride.air?ease((age-.04f)/.16f)*(1-ease((age-.39f)/.28f)):0;
 if(grind||ride.air)out=reach=lift=contact=settle=0;
 V base=add(p,grind?local(-8,4*bank,126+1.5f*cs-7*sink):
  local(-5-6*pop+5*guide+7*out,4*ride.turn+3*out,132-10*pop-16*tuck-13*settle-9*out-6*contact));
 V shift=sub(base,hips);
 if(!(dot(shift,shift)<125*125))return;
 /* The native rope walker can rotate in place. Face the board along
  * travel, keeping the leading hip slightly forward. Rotate the entire
  * torso around the hip midpoint, without turning the collision body. */
 Socket torso=arc(hips,base,ride.side,ride.side,1);
 if(ride.rail){
  V across=sub(position(xf[91]),position(xf[89]));across.z=0;
  V heading=unit(v(ride.forward.x,ride.forward.y,0));
  if(dot(across,across)>36){
   V target=add(scale(ride.side,.906308f),scale(heading,.422618f));
   float c=dot(unit(across),target),z=perp(unit(across),target).z;
   torso.x=v(c,z,0);torso.y=v(-z,c,0);
  }
 }
 for(int i=0;i<2;i++){
  int h=i?89:91,k=h+1,j=i?97:94;
  if(!xf[k]||!xf[j]){zero(s->leg,sizeof(s->leg));return;}
  V hip=position(xf[h]),knee=position(xf[k]),ankle=position(xf[j]);
  /* Slide the lead foot toward the nose, then draw the rear foot
   * forward as the tail rises. Clear the rotating deck on flips. */
  float x=i?-32-4*pop+6*tuck+reach:25-6*pop+8*guide;
  float y=i?3-36*out:-3;
  float hgt=31.5f+(i?lift:0)+(i?32:36)*flip;
  V boot=add(p,add(scale(ride.deckX,x),add(scale(ride.side,y),scale(ride.deckZ,hgt))));
  if(!fit(&s->leg[i],hip,knee,ankle,pivot_point(&torso,hip),boot,
          local(1,i?-.82f-.24f*tuck:.27f+.45f*tuck,.1f),1)){
   zero(s->leg,sizeof(s->leg));return;
  }
  float sy,cy;sincos_(i?-.59f+.54f*out:.66f-.19f*guide,&sy,&cy);
  float sign=i?-1:1;
  V bx=add(scale(ride.deckX,cy),scale(ride.side,sy)),by=sub(scale(ride.side,cy),scale(ride.deckX,sy));
  frame(&s->leg[i].end,xf[j],scale(bx,sign),by,scale(ride.deckZ,sign));
 }
 *body=shift;
 if(ride.rail)s->torso=torso;
 for(int i=0;i<2;i++){
  int a=i?32:18,b=i?35:21,c=i?37:23;
  if(!xf[a]||!xf[b]||!xf[c])continue;
  float side=i?1:-1;
  V start=pivot_point(&torso,position(xf[a]));
  V swing=grind?local(14+side*19+5*cs,side*(55+3*sn),-22+side*(19*bank+6*cs)):
   local(16+side*(13+10*guide-9*pop+.38f*reach),side*(39+12*tuck+6*pop+6*settle),
         -42+20*pop+32*tuck+side*(10*guide+12*ride.turn)-6*settle+5*out);
  fit(&s->arm[i],position(xf[a]),position(xf[b]),position(xf[c]),start,add(start,swing),local(-.72f,side*.25f,-1),1);
 }
}
static bool posed_skin(Stance*s,void**xf,void*x,float*q,V body){
 Socket*t=0;
 for(int i=0;i<2&&!t;i++){
  Limb*l=&s->leg[i];
  if(l->upper.w){
   if(x==xf[i?89:91])t=&l->upper;
   else if(x==xf[i?90:92])t=&l->lower;
   else if(x==xf[i?97:94]||x==xf[i?96:93]||(i&&x==xf[95]))t=&l->end;
  }
  l=&s->arm[i];
  if(l->upper.w){
   int a=i?32:18;
   if(x==xf[a])t=&l->upper;
   else if(x==xf[a+3])t=&l->lower;
   else if(x==xf[a+5])t=&l->end;
   else for(int k=0;k<3;k++)if(x==xf[i?38+k:25+2*k])
    t=(!i&&s->fingers[k].w)?&s->fingers[k]:&l->end;
  }
 }
 if(!t&&s->torso.w)t=&s->torso;
 if(!t)return false;
 for(int i=0;i<4;i++){
  V a=col(q,i);
  V b=i==3?add(t->dst,apply_axes(t,sub(a,t->src))):apply_axes(t,a);
  put(q,i,mix(i==3?add(a,body):a,b,t->w));
 }
 return true;
}
