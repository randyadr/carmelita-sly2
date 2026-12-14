/* The native hang solver moves the tag 12 hand immediately before drawing.
 * Use the held cane (19A0), hook end (19A4) and that final hand frame.
 * The holstered cane (19A8) must never become a hand target. */
extern H void *travel_actor(void*);
extern H MS bool travel_hook(void);
static float dist2(V a,V b){V d=sub(a,b);return dot(d,d);}
static V unaxis(V a,V axis){return sub(a,scale(axis,dot(a,axis)));}
static V along(V x,V y,V z,V p){
 return add(scale(x,p.x),add(scale(y,p.y),scale(z,p.z)));
}
/* Bind-local positions measured from hand 23 and the three digit pivots
 * on the original 105-joint model. Rebuild rotations from bind axes so
 * the same grasp works on an open hand and an already animated fist. */
static __attribute__((noinline)) void close_hand(Stance *pose,void **xf,V x,V y,V z){
 Socket *hand=&pose->arm[0].end;
 frame(hand,xf[23],x,y,z);
 for(int i=0;i<3;i++){
  int id=25+i*2;
  V local=i==0?v(8.11f,21.71f,6.12f):i==1?v(-.98f,21.03f,4.52f):v(-8.40f,15.16f,2.90f);
  V joint=add(hand->dst,along(x,y,z,local));
  Socket *finger=pose->fingers+i;
  *finger=arc(position(xf[id]),joint,x,x,1);
  float sn,cs;sincos_(i==0?1.005f:i==1?1.01f:1.24f,&sn,&cs);
  V across=x,up=z;
  if(i==2){
   across=add(scale(x,.8f),scale(z,.6f));
   up=sub(scale(z,.8f),scale(x,.6f));
  }
  frame(finger,xf[id],across,add(scale(y,cs),scale(up,sn)),sub(scale(up,cs),scale(y,sn)));
 }
}
static void stretch(Socket *s,V link,V shift){
 float inv=1.f/dot(link,link);
 s->x=add(s->x,scale(shift,link.x*inv));
 s->y=add(s->y,scale(shift,link.y*inv));
 s->z=add(s->z,scale(shift,link.z*inv));
}
/* Transport the actual sleeve cross section around the solved link.
 * Preserve its length axis even if the animated bone frame is not
 * perfectly parallel to that link. Both sides of the elbow share roll. */
static __attribute__((noinline)) bool sleeve(Socket *sock,void *bone,V from,V to,V line){
 V a=unit(from),b=unit(to);
 V c=unit(unaxis(col((float*)((char*)bone+64),2),a)),d=unit(unaxis(line,b));
 if(dot(c,c)<.9f||dot(d,d)<.9f)return false;
 V e=perp(c,a),f=perp(d,b);
 sock->x=along(b,f,d,v(a.x,e.x,c.x));
 sock->y=along(b,f,d,v(a.y,e.y,c.y));
 sock->z=along(b,f,d,v(a.z,e.z,c.z));
 return true;
}
static __attribute__((noinline)) bool attach_arm(Stance *pose,void **xf,void *a){
 void *joint=P(a,0x1778),*base=P(a,0x1440),*tip=P(a,0x1448);
 if(!joint||I(joint,0xe4)!=12||!tip||!base)return false;
 V mount,hook;native_position(&mount,base);native_position(&hook,tip);
 V palm=position(joint),axis=unit(col((float*)((char*)joint+64),0));
 if(!(dist2(hook,palm)>625&&dist2(hook,palm)<90000&&dot(axis,axis)>.9f))return false;
 if(dot(axis,sub(hook,palm))<0)axis=scale(axis,-1);
 V delta=sub(mount,palm);
 /* Cane origins can be at an end of the prop. Project the hand onto
  * its shaft at the hand's height, never onto the hook's curved tip. */
 V radial=unaxis(delta,axis);
 if(dot(radial,radial)<24*24&&dot(delta,delta)<180*180)palm=add(palm,radial);
 V wrist=position(xf[23]),elbow=position(xf[21]),shoulder=position(xf[18]);
 if(!(dist2(palm,shoulder)<150*150))return false;
 V x=scale(axis,-1);
 /* Thumb toward hook. Roll around the cane using the character's
  * forward axis rather than a near-zero shoulder-to-cane projection.
  * The two shoulder sockets give the local right axis. */
 V right=unit(sub(shoulder,position(xf[15])));
 if(xf[32]&&I(xf[32],0xe4)==28)right=unit(sub(shoulder,position(xf[32])));
 V forward=unaxis(perp(axis,right),axis);
 V span=unaxis(sub(palm,shoulder),axis);
 if(dot(forward,forward)<.04f)forward=unaxis(col((float*)((char*)joint+64),1),axis);
 if(dot(forward,forward)<.01f)return false;
 forward=unit(forward);
 /* Keep the roll out of the singularity directly below the cane.
  * Bias the thumb inward when the hand passes over the shoulder. */
 V aim=add(span,scale(forward,6.f));
 V inward=perp(axis,forward);
 float near=1.f-ease(sqrt_(dot(aim,aim))/18.f);
 aim=add(aim,scale(inward,11.f*near));
 V y=dot(aim,aim)>1.f?unit(aim):forward;
 V z=unit(perp(x,y));
 if(dot(z,z)<.9f)return false;
 /* Pitch the heel of the glove down, keeping its centre locked
  * on the shaft. Avoid the old square bend between fist and sleeve. */
 V across=add(scale(x,.965925826f),scale(y,.258819045f));
 y=add(scale(y,.965925826f),scale(x,-.258819045f));x=across;
 V target=sub(palm,add(scale(y,16.3f),scale(z,-3.9f)));
 V pole=sub(elbow,shoulder),lower=sub(wrist,elbow);
 float reach=sqrt_(dot(pole,pole))+sqrt_(dot(lower,lower));
 /* Reserve elbow flexion in the overhead pose. The two-link arm
  * approaches the palm from behind rather than folding back on it. */
 V d=sub(target,shoulder);float h=dot(d,axis);
 float available=.61f*reach*reach-(dot(d,d)-h*h);
 if(h>0)target=sub(target,scale(axis,clamp(h-sqrt_(available>0?available:0),0,23)));
 if(!(dist2(target,shoulder)<reach*reach*1.44f))return false;
 V dir=unit(sub(target,shoulder));
 pole=unaxis(scale(y,-1),dir);
 if(dot(pole,pole)<.01f)pole=unaxis(x,dir);
 Limb *l=pose->arm;
 if(!fit(l,shoulder,elbow,wrist,shoulder,target,pole,1))return false;
 /* In the donor bind pose -X points down the forearm and +Z
  * lines up with the hand's +X. Solve the twist from that seam.
  * The elbow and wrist positions remain those of the arm solve. */
 V fore=unit(sub(l->end.dst,l->lower.dst));
 V seam=unit(unaxis(x,fore));
 if(dot(seam,seam)<.9f)return false;
 V upper=unit(sub(l->lower.dst,shoulder));
 V outer=scale(turn_axis(seam,fore,upper),-1.f);
 if(!sleeve(&l->lower,xf[21],lower,fore,seam)||
    !sleeve(&l->upper,xf[18],sub(elbow,shoulder),upper,outer))return false;
 V extra=sub(target,l->end.dst),split=scale(extra,.54f);
 stretch(&l->upper,sub(elbow,shoulder),split);
 l->lower.dst=add(l->lower.dst,split);
 stretch(&l->lower,lower,sub(extra,split));
 l->end.dst=target;
 close_hand(pose,xf,x,y,z);
 return true;
}
