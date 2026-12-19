// F1 wheel model. Forces and wheel inertia at the contact are divided by
// vehicle mass. Changes in the steering angle never request extra drive torque.
// All parameters here describe the game, not confidential team measurements.
const limit=(v,a=0,b=1)=>Math.max(a,Math.min(b,v));
const xPeak=.108;
// Pressure-limited wheel torque, expressed per unit mass at the tread.
// Aerodynamic load changes how much of the request the tyre can support.
export const brakeLimit=35.2;

function sideScale(t){
 const load=limit((t.load||2.45)/2.45,.23,6);
 // A more heavily loaded carcass needs a slightly larger angle at its peak.
 return (t.stiffness||1)/((t.front?.097:.093)*Math.pow(load,.063));
}
// Magnitude = 2u-u² up to the peak, then a continuous transition to sliding.
// The same combined deformation is used for both components of the force.
function curve(u){
 if(u<=1)return 2-u;
 const t=limit((u-1)*.43);
 return (1-.19*t*t*(3-2*t))/u;
}
// Deflection relative to the same peak as racingPatch. The tyre's lateral
// aligning arm shortens before full sliding. Combined braking also uses it.
export function deformation(t){
 const across=(t.relax||0)*sideScale(t),along=(t.kappa||0)/xPeak;
 return Math.sqrt(across*across+along*along);
}
function capacity(t,alpha){
 const y=Math.abs(alpha)*sideScale(t);
 const force=Math.min(1,y)*curve(Math.min(1,y));
 return Math.sqrt(Math.max(.034,1-force*force));
}
export function racingPatch(c,t,alpha,cap,request,brake,offset,dt){
 const b=c.rig;
 const slot=(t.front?0:2)+(t.side>0?1:0);
 const hubSpeed=c.v-c.rate*offset;
 // Project front hub velocity onto the rolling axis for braking and spin.
 const forward=t.front?hubSpeed*Math.cos(c.angle)+(c.lateral+c.rate*b.span*(1-b.weight))*Math.sin(c.angle):hubSpeed;
 const speed=Math.max(0,forward),reference=Math.max(5.2,speed);
 const response=1-Math.exp(-dt*Math.max(10,speed)*(t.stiffness||1)/(t.front?.42:.47));
 t.relax=(t.relax||0)+(alpha-(t.relax||0))*response;
 const side=limit(t.relax,-1.35,1.35)*sideScale(t);
 const heat=b.disc[slot],fade=1-.21*limit((heat-890)/320);
 const braked=brake*(t.front?b.bias:100-b.bias)*.005*fade;
 let demand=request-braked;
 if(b.abs&&braked>0&&speed>2.2){
   const usable=cap*.979*capacity(t,t.relax);
   if(-demand>usable){
     b.absMod=Math.max(b.absMod,limit(1-usable/(-demand)));
     demand=-usable;
   }
 }
 // Backward Euler for wheel angular momentum, solved directly in
 // dimensionless longitudinal deformation. A fixed slip target would
 // manufacture thrust as the lateral contact load increases.
 const inertia=t.front?.0135:.0235;
 const before=t.rollSpeed??speed;
 const free=(before-speed+dt*demand/inertia)/(reference*xPeak);
 const sigma=dt*Math.max(0,cap)/(inertia*reference*xPeak);
 const sign=free<0?-1:1,bound=Math.abs(free);
 let lo=0,hi=bound;
 let x=bound/(1+sigma*curve(Math.sqrt(side*side+(t.kappa||0)**2/(xPeak*xPeak))));
 for(let k=0;k<7;k++){
   const n=Math.sqrt(x*x+side*side),s=curve(n);
   const residual=x*(1+sigma*s)-bound;
   if(Math.abs(residual)<1e-7)break;
   if(residual>0)hi=x;else lo=x;
   let slope;
   if(n<=1)slope=s-x*x/Math.max(1e-8,n);
   else{
     const z=limit((n-1)*.43),fall=-.19*6*.43*z*(1-z);
     slope=s+(fall-s)*x*x/(n*n);
   }
   const trial=x-residual/Math.max(.1,1+sigma*slope);
   x=trial>lo&&trial<hi?trial:.5*(lo+hi);
 }
 x=limit(sign*x,-speed/(reference*xPeak),2./xPeak);
 const n=Math.sqrt(x*x+side*side),scale=curve(n);
 const fx=cap*x*scale,fy=cap*side*scale;
 t.kappa=x*xPeak;
 t.rollSpeed=Math.max(0,speed+t.kappa*reference);
 t.locked=t.rollSpeed<.07*speed&&speed>6;
 // Integrate the resolved (end-of-step) speed, matching the slip value
 // reported by this tick and the wheel renderer's measured angular rate.
 if(!t.locked)t.spin+=t.rollSpeed*dt/t.radius;
 t.usage=limit(n*scale);
 t.slip=limit(Math.max(Math.abs(t.kappa)-.087,(Math.abs(side)-.85)*.41)*1.35)*limit(speed/6);
 t.fx=fx;t.fy=fy;
 const service=limit(request-demand,0,braked);
 // Applied rotor torque also slows the spinning mass. Integrate against
 // wheel travel over this step and respect the zero-speed constraint.
 const travel=.5*(before+t.rollSpeed);
 const resisting=Math.max(0,(before-t.rollSpeed)*inertia/dt-fx);
 const work=Math.min(service,Math.max(0,resisting+request))*travel;
 if(!t.front){
    t.rotorWork=work;
    t.coastWork=Math.max(0,Math.min(-request,resisting))*travel;
 }
 b.disc[slot]=limit(heat+dt*((t.front?work*.525:0)-(heat-32)*(.023+.00131*c.v)),30,1350);
 return [fx,fy];
}

// A representative 2026-era power budget. This is an estimated car, not
// a homologation model. The extra energy gauge remains a player control.
const mass=784,efficiency=.956;
export const formulaRatio=(model,gear)=>gear===model.gears.length?368:model.gears[gear-1];
const smooth=t=>{const x=limit(t);return x*x*(3-2*x)};
export function wheelPace(c){
 const a=c.wheels[2],b=c.wheels[3];
 if(a.rollSpeed==null||b.rollSpeed==null)return c.v;
 // Radius cancels when both tyres have the normal size.
 return (a.rollSpeed*b.radius+b.rollSpeed*a.radius)/(a.radius+b.radius);
}
export function axleRequest(c,model,deploy,engagement,handoff){
 const b=c.rig;
 const red=model.redline*Math.PI/30;
 const gearSpeed=formulaRatio(model,b.ratio)/3.6;
 const driveSpeed=wheelPace(c);
 const shaft=Math.max(driveSpeed/gearSpeed,b.rpm/model.redline);
 const angular=red*Math.max(shaft,.33);
 const pedal=b.pedal;
 const output=pedal*(.34+.66*pedal);
 const speed=c.v*3.6;
 const ice=Math.min(400000/angular,367*(.64+.36*smooth((shaft-.24)/.44)));
 const limitKW=Math.max(0,Math.min(350,1800-5*speed,6900-20*speed));
 // Fade output near depletion. Save a portion of the charge for the
 // driver's explicit request and keep the top-speed taper in both modes.
 // The game tapers high-speed delivery smoothly below the maximum
 // permitted envelope. The same map applies on every circuit.
 const availableKW=Math.min(limitKW,350-195*smooth((speed-268)/54));
 const normalKW=Math.min(205,availableKW*.69)*smooth((c.power-.20)/.29);
 const assistKW=deploy?availableKW*smooth(c.power/.086):normalKW;
 const electric=Math.min(302,1000*assistKW/angular);
 // Extra deployment is progressive with pedal travel. Gear reduction is
 // angular velocity per metre per second, yielding a force at the axle.
 const atWheel=engagement*handoff*efficiency*red/(gearSpeed*mass);
 const traction=atWheel*(ice*output+electric*pedal*pedal);
 const coast=engagement*(1-smooth(pedal/.27))*(.56+1.45*limit(shaft))*(.52+.48*26.67/gearSpeed)*limit(c.v/7);
 b.coast=coast;b.coupling=engagement;
 b.electricShare=traction>1e-6?limit(atWheel*electric*pedal*pedal/traction):0;
 b.extra=deploy?atWheel*(electric-Math.min(302,1000*normalKW/angular))*pedal*pedal:0;
 b.reqKW=traction*driveSpeed*mass*.001;
 return traction-coast;
}

// An adjustable, passive clutch LSD. Resist the *measured* rear wheel-speed
// difference, never shift torque to a faster wheel. No steering assistance
// or circuit position enters the calculation.
export function splitDrive(c,demand,dt){
 const a=c.wheels[2],b=c.wheels[3],p=c.rig;
 const ra=a.radius,rb=b.radius;
 const leftV=a.rollSpeed??a.rolling,rightV=b.rollSpeed??b.rolling;
 const diff=(leftV/ra-rightV/rb)*.355;
 const power=demand>0;
 const setting=(power?p.diffDrive??35:p.diffCoast??25)*.01;
 const transfer=.46*setting*Math.tanh(diff/2.85);
 const leftShare=.5-(power?1:-1)*transfer;
 const rightShare=1-leftShare;
 // The TC game assist acts on the engine, not on the player's steering.
 // Clip the shared request before distributing it and account for current
 // cornering use. With TC off, surplus torque spins the wheel.
 let drive=demand;
 if(power&&p.tc){
   // Under very low adhesion a small change of wheel speed can exhaust
   // lateral support before a large slide is detected. Budget a reserve by
   // compound and surface grip, independent of normal load or car position.
   const wheel=t=>{
      const adhesion=t.mu/loadResponse(t);
      const reserve=1.-.38*smooth((1.45-adhesion)/.90);
      return t.mu*t.load*capacity(t,t.contactAngle)*.982*reserve;
   };
   const room=Math.min(wheel(a)/leftShare,wheel(b)/rightShare);
   const cut=limit(1-room/Math.max(.001,demand));
   const recent=p.tcHold||0;
   p.tcHold=recent+(cut-recent)*(1-Math.exp(-dt*(cut>recent?85:24)));
   const reduction=Math.max(cut,p.tcHold);
   drive*=1-reduction;
   p.tcMod=Math.max(p.tcMod,reduction);
 }else p.tcHold=0;
 // Equal hub torque on an open differential, including a deflated tyre.
 const effectiveRadius=2*ra*rb/(ra+rb);
 const torque=effectiveRadius*drive*mass;
 p.axleNm=torque;p.leftNm=torque*leftShare;p.rightNm=torque-p.leftNm;
 p.axleKW=.001*(p.leftNm*leftV/ra+p.rightNm*rightV/rb);
 a.drive=p.leftNm/(mass*ra);b.drive=p.rightNm/(mass*rb);
 p.diff=transfer;
 p.deploy=power&&p.extra>0?limit(p.extra*drive/demand*mass*Math.max(8,c.v)/155000):0;
}

// A bounded game approximation of the 2026 hybrid system. Use a single
// 4 MJ working window for standard delivery and the driver's extra request.
// A standard 8.5 MJ harvesting ceiling is used across our three circuits.
const windowKJ=4000;
export function settleBattery(c,dt){
 const b=c.rig,lr=c.wheels[2],rr=c.wheels[3];
 if(b.recoveredKJ==null||b.energyLap!==(c.lapMark??0)){b.energyLap=c.lapMark??0;b.recoveredKJ=0}
 const rotorWork=lr.rotorWork+rr.rotorWork;
 const coastWork=lr.coastWork+rr.coastWork;
 const accepted=mass*.001*b.coupling*(rotorWork+.62*coastWork);
 const left=Math.max(0,8500-b.recoveredKJ);
 const battery=limit(c.power)*windowKJ;
 b.drawKW=Math.min(350,battery/dt,Math.max(0,b.axleKW)*b.electricShare/efficiency);
 const available=Math.min(350,(windowKJ-battery)/dt,left/dt);
 const kinetic=b.drawKW>0?0:Math.min(available,accepted*.887);
 const charging=b.coupling*limit((c.v-10)/18)*limit(1-c.brake*4)*limit(1-b.pedal*1.38)*limit(1-c.power*1.3);
 // At low state of charge the ICE can use part of its unrequested
 // power to drive the generator at partial load. Never motor and generate
 // on the same shaft simultaneously. No external source at standstill.
 const engine=b.drawKW>0||c.boost?0:Math.min(available-kinetic,charging*175);
 b.regenKW=kinetic+engine;
 b.recoveredKJ+=b.regenKW*dt;
 c.power=limit(c.power+(b.regenKW-b.drawKW)*dt/windowKJ);
 // Regeneration replaces existing rear brake torque. Only friction work
 // heats the discs. A locked wheel has no generator work.
 const friction=1-b.coupling*kinetic/(.887*Math.max(.001,accepted));
 b.disc[2]=limit(b.disc[2]+lr.rotorWork*friction*dt*.525,30,1350);
 b.disc[3]=limit(b.disc[3]+rr.rotorWork*friction*dt*.525,30,1350);
 c.boost=b.deploy>.002&&b.drawKW>3;
}

// Aero platform map. Wings close under braking. Floor efficiency falls if
// the car crests a rise, bottoms out, rolls heavily or sees a large sideslip.
// No desired line or path error is used. Constants are SI per unit mass.
export const cornerCoefficient=.00372;
export function formulaLoads(c,m,setup,normal){
 const b=c.rig,open=limit(c.aero||0);
 const beta=Math.atan2(Math.abs(c.lateral),c.axial??Math.max(8,c.v));
 const pitch=b.pitch||0,roll=Math.abs(b.roll||0);
 const ride=(b.squat||0)+(normal-9.81)*.41;
 const air=platform(cornerCoefficient*m.aero*setup.volume*c.v*c.v,setup,open,ride,pitch,roll,beta);
 b.floor=air.floor;b.airAngle=beta;
 return air;
}
export function platform(scale,setup,open,ride,pitch,roll,beta){
 const scrape=smooth((ride-21)/10),high=smooth((4-ride)/10);
 const yawLoss=smooth((beta-.042)/.21);
 const floor=1-.095*scrape-.042*high-.033*smooth((roll-1.2)/2.)-.078*yawLoss-.025*smooth((Math.abs(pitch)-.85)/1.68);
 const centre=setup.centre-limit(pitch,-1.4,1.4)*.005;
 // Two independently opening wings plus a more yaw-sensitive floor.
 const front=scale*centre*(.52*floor+.48*(1-.46*open))*(1-.025*yawLoss);
 const rear=scale*(1-centre)*(.55*floor+.45*(1-.54*open))*(1-.04*yawLoss);
 const drag=setup.drag*(1-.345*open)*(1+.28*yawLoss+.045*scrape);
 return {front,rear,drag,floor};
}
export function loadResponse(t){return loadScale(t.load,t.front)}
export function loadScale(load,front){
 // Sublinear total force: moving load to the outside wheel does not give
 // back all of the cornering force lost at the inside wheel.
 return (front?.985:1.002)*Math.pow(limit(load/2.45,.42,7),-.130);
}

export function clearRunningGear(c,m){
 const b=c.rig;
 for(const name of ['axleNm','axleKW','reqKW','leftNm','rightNm','diff','contactAX','tcHold','tcMod','absMod',
  'deploy','coast','extra','drawKW','regenKW','electricShare','coupling','frontG','rearG','master','pedal','bank','bankV','dive','diveV','squat','squatV','roll','pitch',
  'transferFront','transferRear','cut','lockout','blip','clutch','airAngle'])b[name]=0;
 b.ratio=1;b.rpm=m.idle;
 c.gas=c.brake=c.skid=c.wheelSlip=c.flap=c.aero=0;c.boost=false;
 for(const t of c.wheels){
   t.lastSpin=t.spin;t.locked=false;
   t.rotorWork=t.coastWork=t.kappa=t.relax=t.rollSpeed=t.rolling=t.drive=t.fx=t.fy=t.slip=t.usage=t.contactAngle=t.bump=t.bumpV=t.travel=0;
 }
}
// Only the open telemetry panel needs individual force vectors.
export function tractionView(c){
 const b=c.rig,load=b.frontG+b.rearG;
 const side=t=>Math.abs(t.relax||0)>(t.front?.093:.099)&&c.v>3;
 const spin=t=>!t.front&&t.kappa>.139&&c.v>3;
 const wheels=c.wheels.map(t=>{
    const cap=Math.max(.01,t.load*t.mu);
    return [(t.fx||0)/cap,(t.fy||0)/cap,t.kappa||0,t.relax||0,+(!!t.flat||!!t.locked||spin(t)||side(t))];
 });
 const use=t=>limit(t.usage||0);
 const front=Math.max(use(c.wheels[0]),use(c.wheels[1]));
 const rear=Math.max(use(c.wheels[2]),use(c.wheels[3]));
 return {wheels,front,rear,load,frontFraction:load>.001?b.frontG/load:0,
    lat:c.latAcc/9.81,ax:c.acc/9.81,torque:b.axleNm||0,power:b.axleKW||0,draw:b.drawKW||0,recovered:b.regenKW||0,
    left:b.leftNm||0,right:b.rightNm||0,angle:Math.atan2(c.lateral,c.axial??Math.max(c.v,2))*180/Math.PI,
    locked:c.wheels.some(t=>t.locked),flat:c.wheels.some(t=>t.flat),
    tail:side(c.wheels[2])||side(c.wheels[3]),
    lock:b.diff||0,spinning:spin(c.wheels[2])||spin(c.wheels[3]),
    sliding:side(c.wheels[0])||side(c.wheels[1])};
}
