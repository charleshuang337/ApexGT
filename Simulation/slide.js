// Beyond the linear range, speed along the chassis can cross zero while the
// car is still travelling at full speed. Keep the signed component and the
// total ground speed separate. All state is carried by the car / tyres so
// rewinding across a spin restores both momentum and grip recovery.
import {clamp,lerp,ramp} from './track.js';
export const axial=c=>c.axial??c.v;
export const speedOverGround=c=>Math.hypot(axial(c),c.lateral||0);
export function setVelocity(c,u,w){
  c.axial=u;c.lateral=w;c.v=Math.hypot(u,w);c.slide=true;
}
export function releaseVelocity(c){
  c.axial=undefined;c.slide=false;c.scrubTime=0;c.gripWait=0;
  for(const t of c.wheels)t.scrub=0;
}
export function beginSlide(c){
  if(c.axial!=null)return true;
  // Stay on the calibrated race-tyre solver throughout normal cornering.
  // At low speed use an absolute threshold to avoid activating at rest.
  if(Math.abs(c.lateral)<Math.max(1.35,c.v*.117))return false;
  setVelocity(c,c.v,c.lateral);
  c.gripWait=0;
  return true;
}
export function flowEfficiency(c){
  if(c.axial==null)return 1;
  const direction=clamp(c.axial/Math.max(.25,c.v),-1,1);
  // Floor and wing efficiency fall as flow crosses the car sideways.
  return .055+.945*Math.max(0,direction)**2.4;
}
export function trackVelocity(c){
  const co=Math.cos(c.yaw),si=Math.sin(c.yaw),u=axial(c),w=c.lateral||0;
  return [co*u-si*w,si*u+co*w];
}
export function fromTrack(c,along,side){
  const co=Math.cos(c.yaw),si=Math.sin(c.yaw);
  setVelocity(c,along*co+side*si,side*co-along*si);
  c.side=side;c.shunt=0;
}

// Resolve slip at each hub in its own rolling frame. No track target,
// look-ahead angle, steering correction or recovery event is involved.
export function slidingPatch(c,t,m,arm,off,drive,brake,dt){
  const rig=c.rig,a=t.front?c.angle:0,cs=Math.cos(a),sn=Math.sin(a);
  const u=axial(c)-off*c.rate,w=c.lateral+arm*c.rate;
  const along=u*cs+w*sn,across=w*cs-u*sn;
  const speed=Math.hypot(along,across);
  const alpha=Math.atan2(-across,Math.max(.82,Math.abs(along)));
  const flex=1-Math.exp(-dt*Math.max(9,speed)*(t.stiffness||1)/(t.front?.39:.46));
  const old=t.relax??alpha;
  t.relax=lerp(old,alpha,flex);
  const angle=Math.abs(t.relax),limit=t.front?.104:.099;
  const peak=Math.max(.02,t.load*t.mu);
  const bias=(rig?.bias??58)*.01;
  const brakeAt=brake*(t.front?bias:1-bias)*.5;
  const engine=drive>=0?drive:Math.sign(along)*drive;
  const request=engine-brakeAt*clamp(along/1.35,-1,1);
  const overload=clamp(Math.abs(request)/peak-1);
  const assist=rig&&(brakeAt>0?rig.abs:drive>0&&rig.tc);
  const stress=Math.max(ramp(limit*.95,limit*2.6,angle),overload*(assist?.14:1));
  const decay=stress>(t.scrub||0)?.055:(t.front?.18:.265);
  t.scrub=lerp(t.scrub||0,stress,1-Math.exp(-dt/decay));
  // A sliding tyre regains lateral support over a finite distance. The
  // driven axle spends part of the friction budget on wheelspin.
  const mu=peak*(1-(t.front?.205:.265)*t.scrub);
  const demand=clamp(request/mu,-1,1);
  const lateral=Math.tanh(t.relax*(t.front?16.4:18.5)*(t.stiffness||1));
  const use=Math.abs(demand);
  const spinning=drive>0&&request>0?overload:0;
  const lock=brakeAt>0&&request*along<0&&overload>.28&&speed>3&&!assist;
  let x=demand*Math.sqrt(Math.max(.008,1-lateral*lateral*(assist?.96:.79)));
  let y=lateral*(1-.66*spinning*(assist?.1:1));
  if(lock){
    x=-along/Math.max(.1,speed);y=-across/Math.max(.1,speed);
  }else if(assist){
    const mod=clamp(use-Math.abs(x)+overload);
    const key=brakeAt>0?'absMod':'tcMod';
    rig[key]=Math.max(rig[key]||0,mod);
  }
  const norm=Math.hypot(x,y),amount=mu/Math.max(1,norm);
  x*=amount;y*=amount;
  // End-of-step rolling speed can be negative when the car is travelling
  // backwards. Never let the wheel-speed sensor cancel the velocity vector.
  t.rolling=along;t.contactAngle=alpha;
  t.locked=!!lock;
  t.kappa=lock?-Math.sign(along):clamp(x/mu*.104+spinning*(assist?.09:.94),-1,1.5);
  t.rollSpeed=lock?0:along+Math.max(1.2,Math.abs(along))*t.kappa;
  t.spin+=t.rollSpeed*dt/t.radius;
  t.usage=Math.min(1,norm);
  t.slip=clamp(Math.max((angle-.075)*5.5,Math.abs(t.kappa)-.083,t.scrub*.72))*clamp(speed/4);
  // Flat-tyre scrub always opposes the velocity of this contact patch.
  // A fixed negative chassis-X force would accelerate a car rolling back.
  if(t.flat){
    const drag=(.42*t.load+.0024*speed*speed)/Math.max(4,speed);
    x-=drag*along;y-=drag*across;
  }
  t.fx=x;t.fy=y;
  if(rig){
    const i=(t.front?0:2)+(t.side>0?1:0);
    const service=Math.min(brakeAt,Math.max(0,-x*Math.sign(along)));
    const work=service*Math.abs(t.rollSpeed);
    t.rotorWork=work;t.coastWork=Math.min(Math.max(0,-drive),Math.abs(x))*Math.abs(t.rollSpeed);
    const power=m.category==='f1'&&!t.front?0:work*(m.open?.525:.427);
    rig.disc[i]=clamp(rig.disc[i]+dt*(power-(rig.disc[i]-32)*(.023+.00131*speed)),30,1350);
  }
  return [x,y];
}

// Apply tractive forces, then rotate the velocity basis by the actual change
// in heading. An orthogonal rotation cannot delete or create kinetic energy.
export function advanceSlide(c,p,force,drag,inertia,dt){
  const u=axial(c),w=c.lateral,rate=c.rate,v=c.v;
  const co=Math.cos(c.yaw),si=Math.sin(c.yaw);
  const scalar=1/Math.max(.35,v);
  const resistance=force.resist+drag*(1+.54*(1-flowEfficiency(c)))+(c.gas?0:.64);
  const gravity=p.grade*9.81;
  const fx=force.fx-resistance*u*scalar-gravity*co;
  const fy=force.fy-resistance*w*scalar+gravity*si;
  let x=u+fx*dt,y=w+fy*dt;
  if(!c.gas&&x*u<0&&v<1.5)x=0;
  if(y*w<0&&Math.abs(y)<.25)y=0;
  const torque=force.moment/inertia;
  c.rate=clamp(rate+dt*torque,-4.8,4.8)*Math.exp(-dt*(.33+6.1*(1-ramp(.2,6,v))));
  const rotation=dt*(rate+c.rate)*.5;
  const dc=Math.cos(rotation),ds=Math.sin(rotation);
  setVelocity(c,x*dc+y*ds,y*dc-x*ds);
  c.acc=lerp(c.acc,fx,1-Math.exp(-dt*12));
  c.latAcc=lerp(c.latAcc,fy,1-Math.exp(-dt*11));
  c.scrubTime=(c.scrubTime||0)+dt;
  const recaptured=c.axial>0&&Math.abs(c.lateral)<Math.max(.14,.035*c.axial)&&Math.abs(c.rate)<.64;
  c.gripWait=recaptured?(c.gripWait||0)+dt:0;
  if(c.gripWait>=.165||c.v<.46&&Math.abs(c.rate)<.55){
    c.v=Math.max(0,c.axial);
    if(c.v<.46){c.lateral=0;c.rate=0;if(!c.gas)c.v=0}
    releaseVelocity(c);
  }
  return {forward:((u+x)*co-(w+y)*si)*.5,side:((u+x)*si+(w+y)*co)*.5,rotation};
}

// Contact with a stationary wall changes normal momentum. The tangent still
// carries the car onward. Resolve the contact point including the yaw speed
// of the nose or tail, and spend only a bounded amount of energy on scraping.
export function railContact(c,sign,slope,inertia){
  const [along,side]=trackVelocity(c);
  const unit=1/Math.hypot(1,slope);
  const nx=-slope*unit,ny=sign*unit,tx=unit,ty=sign*slope*unit;
  const normal=along*nx+side*ny,tangent=along*tx+side*ty;
  const facing=Math.cos(c.yaw)*nx+Math.sin(c.yaw)*ny;
  const alignment=Math.cos(c.yaw)*tx+Math.sin(c.yaw)*ty;
  const lever=1.56*sign*alignment*Math.sign(facing)*ramp(.065,.39,Math.abs(facing));
  const closing=normal+c.rate*lever;
  if(closing<=0)return null;
  const rebound=.08+.08*(1-ramp(3,18,closing));
  const ideal=(1+rebound)*closing/(1+lever*lever/inertia);
  const omega=clamp(c.rate-ideal*lever/inertia,-4.65,4.65);
  const impulse=Math.max(0,(1+rebound)*closing+(omega-c.rate)*lever);
  const travel=tangent-clamp(tangent,-.155*impulse,.155*impulse);
  const away=normal-impulse;
  return {part:facing>.48?'front':facing<-.16?'rear':'body',closing,
     along:travel*tx+away*nx,side:travel*ty+away*ny,omega,facing};
}

// Use the two chassis frames as separating axes when a car is spinning.
// Small angles retain the ordinary straight-line contact footprint.
export function carContact(a,b,along,across){
  if(Math.abs(along)>5.75||Math.abs(across)>5.75)return null;
  const length=2.675,width=1.035;
  let nx,ny,overlap=Infinity;
  if(Math.max(Math.abs(a.yaw),Math.abs(b.yaw))<.086){
    const nose=2*length-Math.abs(along),flank=2*width-Math.abs(across);
    overlap=Math.min(nose,flank);
    if(overlap<=0)return null;
    nx=nose<flank?(Math.sign(along)||1):0;ny=nx?0:Math.sign(across)||1;
  }else{
    const ax=Math.cos(a.yaw),ay=Math.sin(a.yaw);
    const bx=Math.cos(b.yaw),by=Math.sin(b.yaw);
    for(const [x,y] of [[ax,ay],[-ay,ax],[bx,by],[-by,bx]]){
      const reach=length*(Math.abs(x*ax+y*ay)+Math.abs(x*bx+y*by))+
        width*(Math.abs(y*ax-x*ay)+Math.abs(y*bx-x*by));
      const projected=along*x+across*y;
      const depth=reach-Math.abs(projected);
      if(depth<=0)return null;
      if(depth<overlap){
        overlap=depth;
        const sign=Math.sign(projected)||1;nx=x*sign;ny=y*sign;
      }
    }
  }
  const [x1,y1]=trackVelocity(a),[x2,y2]=trackVelocity(b);
  const lever=.5*(across*nx-along*ny);
  const closing=Math.max(0,(x2-x1)*nx+(y2-y1)*ny-(a.rate+b.rate)*lever);
  const panel=(car,dir)=>{
     const co=Math.cos(car.yaw),si=Math.sin(car.yaw);
     const front=dir*(co*nx+si*ny),side=dir*(co*ny-si*nx);
     return Math.abs(front)>.61?[front>0?'front':'rear',0]:['body',Math.sign(side)];
  };
  return {nx,ny,closing,overlap,lever,x1,y1,x2,y2,a:panel(a,-1),b:panel(b,1)};
}
export function exchangeMomentum(a,b,touch){
  const {nx,ny,closing,overlap,lever,x1,y1,x2,y2}=touch;
  const correction=.5*(overlap+.002);
  a.s=Math.max(0,a.s+nx*correction);b.s=Math.max(0,b.s-nx*correction);
  a.x+=ny*correction;b.x-=ny*correction;
  if(closing<=0)return;
  // Cars in a class use equal reference masses. Lose relative impact
  // speed to deformation, never the velocity of their shared centre.
  const inertia=c=>c.rig?1.13+.087*c.rig.span**2:2.12;
  const ia=inertia(a),ib=inertia(b);
  const impulse=1.12*closing/(2+lever*lever*(1/ia+1/ib));
  a.rate=clamp(a.rate+impulse*lever/ia,-4.65,4.65);
  b.rate=clamp(b.rate+impulse*lever/ib,-4.65,4.65);
  fromTrack(a,x1+impulse*nx,y1+impulse*ny);
  fromTrack(b,x2-impulse*nx,y2-impulse*ny);
  for(const car of [a,b])if(!car.retired){
    if(car.v>.5)car.blocked=false;
    if(car.axial>0&&Math.abs(car.lateral)<.025*car.axial&&Math.abs(car.rate)<.75){
      car.v=car.axial;releaseVelocity(car);
    }
  }
}
