import {formulaLoads} from './formula.js';
// Four contact patches, SI units except pressures (gauge kPa), travel (mm)
// and the presentation angles, which are degrees. The parameters are tunable
// simulation values. They do not specify pressure or setup for a road car.
import {wheelHubs} from './ground.js';
const limit=(x,l,h)=>Math.min(h,Math.max(l,x));
const fraction=x=>limit(x,0,1);
export function installSuspension(b,m){
 const mounts=wheelHubs(m);
 b.span=mounts[0][0]-mounts[2][0];
 b.width=Math.abs(mounts[1][1]-mounts[0][1]);
 b.weight=m.open?.459:m.body==='prototype'?.467:m.body==='coupe'?.453:m.body==='stock'?.505:.514;
 b.cg=m.open?.253:m.body==='prototype'?.319:m.body==='stock'?.422:m.body==='coupe'?.414:.503;
 b.trim=b.trim||0;b.balance=b.balance||0;b.spring=b.spring||0;
 b.frontP=b.frontP||0;b.rearP=b.rearP||0;
 b.stiffness=Math.pow(1.19,b.spring);
 b.rate=(m.open?21.2:m.body==='prototype'?18.7:m.body==='stock'?15.3:13.8)*Math.sqrt(b.stiffness);
 b.pitch=b.roll=b.dive=b.diveV=b.bank=b.bankV=b.squat=b.squatV=b.frontG=b.rearG=0;
}
function damper(b,k,velocity,goal,frequency,dt){
 const error=goal-b[k],v=b[velocity];
 const zeta=(Math.abs(v)<.8?.756:.648)+(v*goal<0?.155:0);
 const acceleration=frequency*frequency*error-2*zeta*frequency*v;
 b[velocity]+=acceleration*dt;
 b[k]+=b[velocity]*dt;
}
export function aeroSetting(b,model){
 // The adjustable component is smaller on relatively low downforce cars.
 const scale=limit(model.aero*1.2,.14,1.);
 const volume=1.+b.trim*.044*scale;
 const centre=(model.category==='f1'?.441:.454)+b.balance*.011*scale;
 const drag=1.+scale*(b.trim*.026+b.trim*b.trim*.00135+.0012*b.balance*b.balance);
 return {volume,centre,drag};
}
export function suspension(c,m,load,normal,frontEff,rearEff,dt){
 const b=c.rig,wing=aeroSetting(b,m);
 const air=m.category==='f1'?formulaLoads(c,m,wing,normal):null;
 const front=(air?air.front:load*wing.volume*wing.centre)*frontEff;
 const rear=(air?air.rear:load*wing.volume*(1-wing.centre))*rearEff;
 b.frontG=front/9.81;b.rearG=rear/9.81;b.aeroDrag=air?air.drag:wing.drag;
 // Pitch transfer comes from the contact forces about the mass centre.
 // A changing body-axis speed also includes yaw and grade, which cannot
 // move normal load to the front axle in this model.
 const acceleration=air?b.contactAX||0:c.acc;
 const pitch=limit(-acceleration*b.cg/b.span,-.29*normal,.37*normal);
 const lateral=c.latAcc*b.cg/Math.max(1.1,b.width);
 // Each transient has a direct geometric component and a sprung component.
 damper(b,'dive','diveV',pitch,b.rate,dt);
 damper(b,'bank','bankV',lateral,b.rate*.88,dt);
 const shift=.26*pitch+.74*b.dive;
 const transfer=.21*lateral+.79*b.bank;
 b.frontLoad=limit(normal*b.weight+front+shift,.074*normal,normal*.926+front+rear);
 b.rearLoad=normal+front+rear-b.frontLoad;
 const share=b.weight+(air?.044:.046);
 b.transferFront=transfer*share;
 b.transferRear=transfer*(1-share);
 const gravity=(air?front+rear:load)*.0013;
 const springRate=b.stiffness*(m.open?.61:m.body==='prototype'?.74:1.24);
 damper(b,'squat','squatV',limit(gravity/springRate*430,0,27.),b.rate*1.46,dt);
 b.roll=limit(-b.bank*.307/springRate,-3.2,3.2);
 b.pitch=limit(-b.dive*.385/springRate,-2.75,2.75);
}
export function tyreState(c,t,index,m,tyre,dt){
 const b=c.rig,water=t.water||0;
 const cold=m.open?(t.front?156:148):m.body==='prototype'?161:m.body==='stock'?177:m.body==='coupe'?197:216;
 const trim=t.front?b.frontP:b.rearP;
 if(t.core==null){t.core=t.temp-5;t.airTemp=25+.479*(t.core-25)}
 // Tread activity, rotor conduction, and carcass heat storage run on
 // separate clocks. Pressure follows absolute temperature at fixed volume.
 const work=limit((t.usage||0)**2+.5*(t.slip||0),0,1.8);
 const flex=1.-.009*trim;
 const rimHeat=Math.max(0,b.disc[index]-t.core)*.00117;
 const ambient=26.-6.*(c.cloud||0)-6.*water;
 const conduction=(t.temp-t.core)*.114;
 const convection=(t.core-ambient)*(.0035+.000042*c.v+water*.0029);
 t.core=limit(t.core+dt*(conduction+rimHeat+flex*work*.146-convection),22.,166.);
 t.airTemp+=dt*((ambient+.51*(t.core-ambient)-t.airTemp)*.083+rimHeat*.069);
 const gauge=(cold+trim+101.325)*(t.airTemp+273.15)/293.15-101.325;
 t.pressure=t.flat?Math.max(0,(t.pressure??gauge)*Math.exp(-dt*10.7)):gauge;
 t.targetPressure=(cold+101.325)*(25+.48*(tyre.opt-25)+273.15)/293.15-101.325;
 const error=limit((t.pressure-t.targetPressure)/23,-1.5,1.5);
 t.inflation=t.flat?.1:1.-Math.min(.154,error*error*.057);
 t.rollingLoss=t.flat?0:.0075*Math.max(0,-error)*(1+.00031*c.v*c.v);
 t.stiffness=t.flat?.35:limit(1.+error*.068,.88,1.11);
 t.coreFlux=-conduction*.193+.063*work*flex;
}
export function loadPatch(c,t,axle,dt){
 const b=c.rig;
 const transfer=limit(t.front?b.transferFront:b.transferRear,-.413*axle,.413*axle);
 const phase=(t.onRoadS||0)*5.62;
 const input=t.surface==='curb'?7.2+3.3*Math.cos(phase):t.surface==='gravel'?
  2.7*Math.cos(phase*1.75)+1.18*Math.sin(phase*.93):t.surface==='grass'?1.4*Math.sin(phase*.65):0;
 if(!Number.isFinite(t.bump)){t.bump=0;t.bumpV=0}
 damper(t,'bump','bumpV',input,58.,dt);
 const pulse=limit((input-t.bump)*.032+t.bumpV*.00064,-.19,.19)*fraction(c.v/12.);
 const normal=limit((axle*.5-t.side*transfer)*(1.+pulse),.08,axle*.98);
 const load=(t.front?b.frontG:b.rearG)*9.81;
 const motion=(load*.68+5.87*(normal-axle*.5))/b.stiffness;
 t.travel=limit(motion+t.bump,-43.,57.);
 return normal;
}

// Keep the same axle state while the pit crew takes charge. New carcasses
// replace the four tyre records; the brake heat and garage setup are retained.
export function inService(c,m,tyre,dt){
 const b=c.rig;
 const settle=Math.exp(-dt*6.2);
 for(const name of ['squat','pitch','roll','dive','bank','bankV','diveV','squatV'])b[name]*=settle;
 for(let k=0;k<4;k++){
    const t=c.wheels[k];
    t.usage=t.slip=t.kappa=t.travel=t.bump=t.bumpV=0;
    if(m.category==='f1'){t.rollSpeed=c.v;t.fx=t.fy=t.drive=t.relax=t.contactAngle=0;}
    t.locked=false;t.load=9.81*(t.front?b.weight:1.-b.weight)*.5;
    tyreState(c,t,k,m,tyre,dt);
 }
 const setup=aeroSetting(b,m);
 if(m.category==='f1'){
    const air=formulaLoads(c,m,setup,9.81);
    b.drawKW=b.regenKW=b.axleNm=b.axleKW=b.reqKW=b.leftNm=b.rightNm=b.tcMod=b.tcHold=b.absMod=b.deploy=b.diff=0;
    b.frontG=air.front/9.81*(1-.735*c.damage.front)*(1-.23*c.damage.nose);
    b.rearG=air.rear/9.81*(1-.47*c.damage.rear);
 }else{
    b.frontG=setup.volume*setup.centre*.00465*m.aero*c.v*c.v/9.81*(1.-.735*c.damage.front);
    b.rearG=setup.volume*(1.-setup.centre)*.00465*m.aero*c.v*c.v/9.81*(1.-.47*c.damage.rear);
 }
}
