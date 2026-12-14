/* 0.154.2 rope pose. */
static __attribute__((noinline)) bool plant_12(Stance *pose,void **xf,void *wire,float *m,float lift,float w){
 void *crv=skate_curve(wire);
 if(!crv||!P(crv,64)||(uintptr_t)P(crv,72)-(uintptr_t)P(crv,64)<24)return false;
 V up=v(0,0,1),base=col(m,3),src[2],dir[2],hit[2],off[2],normal[2];
 float size=m[10];
 for(int i=0;i<2;i++){
  float *b=(float*)((char*)xf[i?97:94]+64);
  V front=scale(col(b,0),i?-1:1);
  normal[i]=scale(col(b,2),i?-1:1);
  off[i]=sub(scale(front,9),scale(normal[i],13.25f));
  src[i]=add(base,scale(add(col(b,3),off[i]),size));
  dir[i]=v(0,0,0);hit[i]=src[i];
  wire_nearest(crv,&src[i],hit+i,dir+i,0,0,&up);
  dir[i]=unit(dir[i]);
  if(!(dot(dir[i],dir[i])>.9f&&__builtin_fabsf(dir[i].z)<.8f))return false;
 }
 /* If the idle animation places the boots abreast, stagger them in
  * the player's forward direction so the two shoes cannot overlap. */
 float gap=dot(sub(hit[0],hit[1]),dir[0]);
 if(__builtin_fabsf(gap)<36*size){
  V middle=mix(hit[0],hit[1],.5f);
  float sign=dot(dir[0],col((float*)((char*)xf[94]+64),0))<0?-1:1;
  for(int i=0;i<2;i++){
   V q=add(middle,scale(dir[0],sign*(i?-18:18)*size));
   wire_nearest(crv,&q,hit+i,0,0,0,&up);
  }
 }
 for(int i=0;i<2;i++){
  int j=i?89:91;
  V foot=position(xf[i?97:94]);
  V n=unit(unaxis(up,dir[i]));
  Socket r=arc(foot,foot,normal[i],mix(normal[i],n,w),1);
  V d=scale(sub(hit[i],src[i]),w/size);
  if(!(dot(d,d)<90*90))return false;
  d=add(d,sub(off[i],apply_axes(&r,off[i])));
  d.z-=lift;
  if(!shift_endpoint(&pose->leg[i],position(xf[j]),position(xf[j+1]),foot,d))return false;
  r.dst=add(foot,d);pose->leg[i].end=r;
 }
 return true;
}
/* 0.154.3 rope pose. */
static __attribute__((noinline)) bool plant_13(Stance *pose,void **xf,void *wire,float *m,float *lift,float w,bool refine){
 void *crv=skate_curve(wire);
 if(!crv||!P(crv,64)||(uintptr_t)P(crv,72)-(uintptr_t)P(crv,64)<24)return false;
 float size=m[10];
 V up=v(0,0,1),base=col(m,3),mid={0},dir={0},hip=add(base,scale(stride.pivot,size));
 V front=flat_forward(xf,91,89);
 if(dot(front,front)<.9f)return false;
 /* Project horizontally. A nearest-in-3D query from pelvis height
  * otherwise pushes both feet uphill. Stagger by arc distance, not X. */
 wire_nearest(crv,&hip,&mid,&dir,0,0,&up);dir=unit(dir);
 if(!(dot(dir,dir)>.9f&&__builtin_fabsf(dir.z)<.92f&&dist2(mid,hip)<size*size*230*230))return false;
 if(!stride.lead&&(!refine||w>0)){
  float gap=dot(sub(position(xf[94]),position(xf[97])),dir);
  stride.lead=(__builtin_fabsf(gap)>6?gap:dot(dir,front))<0?-1:1;
 }
 /* Track the support boot through the walk cycle. A short stride on a
  * steep rope keeps the uphill knee below the waist. For the airborne
  * boot preserve clearance and the animated toe rotation. */
 V source[2],walk[2];
 float clearance[2],contact[2];
 for(int i=0;i<2;i++){
  float *f=(float*)((char*)xf[i?97:94]+64);
  V off=scale(sub(scale(col(f,0),9),scale(col(f,2),13.25f)),i?-1:1);
  source[i]=add(col(f,3),off);
  V world=add(base,scale(source[i],size));
  V near=world;
  wire_nearest(crv,&world,&near,0,0,0,&up);
  clearance[i]=(world.z-near.z)/size;
  float span=dot(sub(near,mid),dir)/size;
  /* 1.5 keeps each boot's longitudinal track, including its reversal.
   * Guard only against an outlying step beyond natural reach. */
  float step=refine?52.f:34-12*__builtin_fabsf(dir.z);
  walk[i]=refine&&dist2(near,mid)<=step*step*size*size?
          near:add(mid,scale(dir,clamp(span,-step,step)*size));
 }
 float low=clearance[0]<clearance[1]?clearance[0]:clearance[1];
 for(int i=0;i<2;i++){
  float swing=clearance[i]-low;
  contact[i]=refine?ease((13-swing)/11.f):ease((15-swing)/12.f)*ease((26-low)/18.f);
 }
 V goal[2],tangent[2];
 Socket shoe[2];
 float z=*lift;
 /* If the native downhill correction has already put the hips into a
  * squat, take up a little of that slack before the reach test. */
 float sit=106-(hip.z-mid.z)/size;
 if(!refine&&sit>0)z=clamp(z+w*sit,-12,10);
 for(int i=0;i<2;i++){
  int j=i?89:91,k=i?97:94;
  float side=i?-1:1;
  V a=position(xf[j]),b=position(xf[j+1]),foot=position(xf[k]);
  float *f=(float*)((char*)xf[k]+64);
  V off=scale(sub(scale(col(f,0),9),scale(col(f,2),13.25f)),side);
  V q=mix(walk[i],add(mid,scale(dir,side*stride.lead*(refine?18.f:19.5f)*size)),w),hit=q,t=dir;
  wire_nearest(crv,&q,&hit,&t,0,0,&up);t=unit(t);
  if(!(dot(t,t)>.9f&&__builtin_fabsf(t.z)<.93f))return false;
  if(dot(t,front)<0)t=scale(t,-1);
  V n=unit(unaxis(up,t));
  if(refine){
   /* A turn can cross the tangent sign boundary in a single frame.
    * Follow the body on the support plane through the sideways pose. */
   float track=ease((__builtin_fabsf(dot(t,front))-.10f)/.58f);
   t=unit(mix(unit(unaxis(front,n)),t,track));
  }
  V y=perp(n,t);
  float load=w+(1-w)*contact[i];
  V sole=mix(source[i],scale(sub(hit,base),1/size),load);
  if(refine){
   /* Use the original height difference as the passing step. Remove
    * common floating/sinking and put the loaded sole on its own slope.
    * Preserve a small side gap so the free boot can clear its partner. */
   sole=scale(sub(hit,base),1/size);
   float pass=(1-w)*clamp(clearance[i]-low,0,26);
   float gap=clamp(dot(sub(source[i],sole),y)*side,6,11);
   sole=add(sole,scale(y,side*gap*(1-load)));
   sole.z+=pass;
  }else if(load<1){
   /* Keep a passing toe on its own side and let it move vertically.
    * Taper only extreme fore/aft excursions relative to the hip. */
   V forward=unit(v(dir.x,dir.y,0));
   float step=dot(sub(sole,stride.pivot),forward);
   sole=add(sole,scale(forward,(clamp(step,-39,39)-step)*(1-load)));
  }
  /* Rotate the boots back out of the torso turn. Orthonormalize
   * through the transition into and out of the walk cycle. */
  V x0=unit(col(f,0)),z0=unit(col(f,2));
  V cz=unit(mix(z0,scale(n,side),load));
  V cx=unit(unaxis(mix(x0,scale(t,side),load),cz));
  if(dot(cx,cx)<.9f||dot(cz,cz)<.9f)return false;
  shoe[i]=(Socket){foot,foot,{1,0,0},{0,1,0},{0,0,1},1};
  frame(shoe+i,xf[k],yaw(cx,-stride.sn),yaw(perp(cz,cx),-stride.sn),yaw(cz,-stride.sn));
  goal[i]=sub(undo(sole),apply_axes(shoe+i,off));
  V d=sub(goal[i],a);
  float reach=(sqrt_(dist2(a,b))+sqrt_(dist2(b,foot)))*(refine?.996f:.982f)-.02f;
  float vertical=reach*reach-d.x*d.x-d.y*d.y;
  if(!(vertical>0&&vertical<50000))return false;
  float limit=d.z+sqrt_(vertical);
  if(limit<z)z=limit;
  tangent[i]=yaw(add(t,scale(y,.16f*side)),-stride.sn);
 }
 /* One shared hip drop on the downhill constraint. Neither link is scaled. */
 if(!(z>=-65&&z<=10))return false;
 for(int i=0;i<2;i++){
  int j=i?89:91;
  V a=position(xf[j]),b=position(xf[j+1]),c=shoe[i].src;
  V pole=mix(unit(unaxis(sub(b,a),unit(sub(c,a)))),tangent[i],w);
  goal[i].z-=z;
  Limb *leg=pose->leg+i;
  if(refine){
   /* Follow the animated knee, guiding it forward when its bend
    * plane becomes unstable near full extension. */
   float bend=clamp(dot(pole,tangent[i]),0,1);
   pole=mix(tangent[i],pole,.68f*bend);
   if(!fit_limit(leg,a,b,c,a,goal[i],pole,1,.996f))return false;
  }else if(!fit(leg,a,b,c,a,goal[i],pole,1))return false;
  shoe[i].dst=leg->end.dst;leg->end=shoe[i];
 }
 *lift=z;
 return true;
}
