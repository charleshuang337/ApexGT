import {beginSlide,flowEfficiency,slidingPatch,advanceSlide,fromTrack,railContact,releaseVelocity} from './slide.js';
import {nativePatches} from './fast-formula.js';
import {axleRequest,splitDrive,loadResponse,brakeLimit,settleBattery} from './formula.js';
import {fracture} from './failures.js';
import {suspension,tyreState,loadPatch} from './chassis.js';
import {roadWheel} from './control-profiles.js';
import {surfaces,surfaceAt,rolling,placeContact,wheelHubs} from './ground.js';
export {surfaces,surfaceAt};
import {powertrain,patch} from '../Tools/dynamics.mjs';
// All forces are divided by vehicle mass. Units are metres, seconds and radians.
// Tuned for this game, not telemetry or manufacturer tyre coefficients.
import {clamp,frame,gradeAt,mod,halfRoad,wall,isPit,hasCurb,lerp,ramp,gravelStart,t1Runoff,wallAt,pitMerge,circuit,onCircuit} from './track.js';
import {waterAt,wetStart,drizzleStart,drizzlePlan} from './conditions.js';
import {spec} from './vehicles.js';

export const tyres={
  soft:   {name:'软胎',letter:'S',color:'#ff3448',peak:1.072,warm:1.39,wear:1.72,opt:88},
  medium: {name:'中性胎',letter:'M',color:'#ffda2d',peak:1,warm:1,wear:1,opt:93},
  hard:   {name:'硬胎',letter:'H',color:'#f2f6ff',peak:.949,warm:.8,wear:.6,opt:97},
  inter: {name:'半雨胎',letter:'I',color:'#38e787',peak:1,warm:1.12,wear:1.07,opt:77,tread:1},
  wet:   {name:'全雨胎',letter:'W',color:'#379aff',peak:1,warm:1.05,wear:1.02,opt:66,tread:2}
};
export let LIMIT=wall-1.19;
onCircuit(()=>{LIMIT=wall-1.19});
export const AERO=.00465;
const frontArm=1.92,rearArm=1.63,base=frontArm+rearArm,frontFraction=rearArm/base;
export function chassis(compound){
  return {compound,wheels:[-1,1,-1,1].map((side,i)=>({
    front:i<2,side,surface:'track',temp:74,flat:false,wear:0,damage:0,mu:0,load:0,usage:0,slip:0,spin:0
  })),damage:{front:0,nose:0,rear:0,body:0},lateral:0,latAcc:0,rate:0,angle:0,
    distance:0,curb:false,blocked:false,wheelSlip:0,tow:0,turbulence:0};
}
export const wheelNames=['左前','右前','左后','右后'];
export function checkFailure(c,t){
  if((c.wearEnabled!==false&&t.wear>=1)||(c.damageEnabled!==false&&t.damage>=.64))t.flat=true;
}
// Surface effects are separate from the tyre condition reported by the engineer.
export const wetGrip=.71;
export const waterDrag=v=>.08+.00017*v*v;
export const weatherNames={clear:'晴天',overcast:'阴天',drizzle:'小雨',rain:'雨天',dynamic:'动态'};
const wetSurfaces=Object.fromEntries(Object.entries(surfaces).map(([name,s])=>[name,s.wet]));
export const roadGrip=(weather,surface='track')=>typeof weather==='number'?weather:weather==='drizzle'?drizzlePlan*waterGrip('inter',drizzleStart,53,surface)/waterGrip('inter',drizzleStart,53):weather==='rain'?(wetSurfaces[surface]??wetGrip):1;
// Normalized water controls drainage, rubber contact and high-speed water lift.
export const rainTyre=key=>key==='inter'||key==='wet';
export function waterGrip(compound,water,speed=0,surface='track'){
  const intermediate=compound==='inter',full=compound==='wet';
  if(!water&&!intermediate&&!full)return 1;
  const w=clamp(water);
  const base=full?.615+.248*ramp(0,.65,w)-.036*ramp(.84,1,w):
    intermediate?.77+.184*ramp(0,.27,w)-.386*ramp(.38,.98,w):
    1-.44*w-.176*ramp(.32,.91,w);
  const lift=ramp(full?.82:intermediate?.54:.32,1,w)*ramp(27,88,speed)*(full?.07:intermediate?.21:.36);
  const surfaceFactor=1+w*((wetSurfaces[surface]??wetGrip)/wetGrip-1);
  return base*surfaceFactor*(1-lift);
}
export const filmAt=(car,field,s,x)=>field?waterAt(field,s,x):car.water??(car.weather==='drizzle'?drizzleStart:car.weather==='rain'?wetStart:0);
export const paceGrip=c=>waterGrip(c.compound,c.water??0,53);
// Bounded plan cache: dry, drizzle, damp, wet and two deep-water speed profiles.
export function paceBand(c){
  const g=paceGrip(c);
  if(c.weather==='drizzle'&&c.compound==='inter')return drizzlePlan;
  return g>.94?1:g>.81?.86:g>.63?.71:g>.43?.52:.34;
}
export function gripLoss(tyre,t){
  return Math.round(100*(1-tyreGrip(tyre,t)/(surfaces[t.surface].mu*tyre.peak)));
}
export function tyreGrip(tyre,t){
  if(t.flat)return surfaces[t.surface].mu*tyre.peak*.12;
  const diff=t.temp-tyre.opt;
  const heat=1-clamp((Math.max(0,Math.abs(diff)-6)**2)*(diff>0?.00031:.000143),0,.33);
  const life=1-.145*t.wear-.26*t.wear**3;
  return surfaces[t.surface].mu*tyre.peak*life*heat*(1-.52*t.damage);
}
export function damageLevel(car){
  return Math.max(...Object.values(car.damage),...car.wheels.map(t=>t.damage));
}
export function criticalDamage(car){
  return Math.max(car.damage.nose||0,car.damage.body,car.damage.rear,...car.wheels.map(t=>t.damage));
}
// Front wing elements are replaceable. The crash structure behind them is not.
export function frontEfficiency(c){
  const wing=spec(c).open?.735:.44;
  return (1-wing*c.damage.front)*(1-.23*(c.damage.nose||0))*(1-.39*c.turbulence);
}
export function hit(c,part,speed,side=0){
  const amount=clamp((speed-1.35)/37);
  if(c.damageEnabled===false)return amount;
  if(!amount)return 0;
  const wheel=c.wheels[(part==='rear'?2:0)+(side>0?1:0)];
  if(part==='front'){
    const d=c.damage,protectedSpeed=31-14*d.front;
    const crush=clamp((speed-protectedSpeed)/16.5);
    d.front=clamp(d.front+amount*1.25);
    d.nose=clamp((d.nose||0)+crush**1.15);
    // Only energy beyond the sacrificial structure reaches the cell.
    d.body=clamp(d.body+clamp((speed-46)/40)*.58);
  }else{
    c.damage[part]=clamp(c.damage[part]+amount*(part==='body'?.58:1.25));
    c.damage.body=clamp(c.damage.body+amount**1.5*.58);
  }
  if(side){
    wheel.damage=clamp(wheel.damage+amount*(part==='body'?1.15:.74));
    if(part==='body'){
      const rear=c.wheels[side>0?3:2];
      rear.damage=clamp(rear.damage+amount*.59);
    }
  }else{
    for(const t of c.wheels)if(t.front===(part==='front'))t.damage=clamp(t.damage+amount*.38);
  }
  fracture(c,part,speed,side);
  for(const t of c.wheels)checkFailure(c,t);
  return amount;
}
export function steeringRange(speed){
  return Math.min(.418,.039+79/(speed*speed+50));
}
export function direction(p){return Math.atan2(p.dx,-p.dz)}
const wrap=a=>Math.atan2(Math.sin(a),Math.cos(a));

// Used only by opponents and when the driver explicitly opts in to steering assistance.
export function pursuit(c,aim,p=frame(c.s)){
  const look=clamp(4.7+.51*c.v,8.7,48),q=frame(c.s+look);
  const dx=q.x-aim*q.dz-(p.x-c.x*p.dz),dz=q.z+aim*q.dx-(p.z+c.x*p.dx);
  const single=!!c.rig&&spec(c).category==='f1';
  const yaw=direction(p)+c.yaw+(single?.56:.44)*Math.atan2(c.lateral,Math.max(c.v,6));
  const curve=2*(dx*Math.cos(yaw)+dz*Math.sin(yaw))/Math.max(20,dx*dx+dz*dz);
  return clamp(Math.atan((c.rig?.span||base)*curve)+curve*c.v*c.v*(single?.00044:.00031)+(curve*c.v-c.rate)*.032,-.44,.44);
}

const sharedWheelData=new Float64Array(96);
function contacts(c,p,throttle,braking,dt,field){
  const v=c.v,v2=v*v,tyre=tyres[c.compound],model=spec(c);
  const formula=!!c.rig&&model.category==='f1';
  const cos=Math.cos(c.yaw),sin=Math.sin(c.yaw),hubs=wheelHubs(model);
  // Dynamic axle loads include downforce, pitch and roll transfer.
  const flow=flowEfficiency(c);
  const aero=flow*AERO*v2*model.aero*(1-(c.rig&&c.aero ? .18*c.aero:0)),pitch=clamp(-c.acc*.06,-1.35,2.25);
  const verticalCurve=(gradeAt(c.s+17)-gradeAt(c.s-17))/(34*(1+p.grade**2)**1.5);
  const bank=circuit.id==='daytona'&&c.x< -halfRoad?0:p.bank;
  // Project gravity and centripetal acceleration onto the cross slope.
  const normal=Math.max(3.25,9.81*Math.cos(bank)/Math.sqrt(1+p.grade**2)+
    clamp(verticalCurve*v2,-6.5,18.5)-v2*p.k*Math.sin(bank));
  const nf=normal*frontFraction+aero*.454*frontEfficiency(c)+pitch;
  const nr=normal*(1-frontFraction)+aero*.546*(1-.47*c.damage.rear)*(1-.18*c.turbulence)-pitch;
  const armF=c.rig?c.rig.span*(1-c.rig.weight):frontArm,armR=c.rig?c.rig.span*c.rig.weight:rearArm;
  if(c.rig){
    const factor=formula?flow:1;
    suspension(c,model,aero,normal,frontEfficiency(c)*factor,(1-.47*c.damage.rear)*(1-.18*c.turbulence)*factor,dt);
  }
  const frontSlip=c.angle-Math.atan2(c.lateral+armF*c.rate,Math.max(6,v));
  const rearSlip=-Math.atan2(c.lateral-armR*c.rate,Math.max(6,v));
  const brakeForce=braking*(formula?brakeLimit*model.brake:18.8*model.brake+v2*.0048*model.aero);
// The optional ABS/TC model tracks angular momentum in the alternate solver.
if(c.axial==null&&!c.rig&&globalThis.apexContact&&c.wheels.length===4){
  const d=sharedWheelData;
  d[0]=v;d[1]=c.angle;d[2]=c.rate;d[3]=c.latAcc;d[4]=nf;d[5]=nr;
  d[6]=frontSlip;d[7]=rearSlip;d[8]=throttle;d[9]=brakeForce;
  d[10]=model.awd?1:0;
  d[11]=model.kw&&!model.awd?1+(model.body==='coupe'?.23:.095)*(1-ramp(25,44,v)):1;
  d[12]=dt;d[13]=model.grip;d[14]=tyre.opt;d[15]=tyre.peak;d[16]=tyre.warm;
  d[17]=tyre.wear;d[18]=model.wear;d[19]=c.cloud??(c.weather==='clear'?0:1);
  d[20]=c.wearEnabled!==false?1:0;d[21]=tyre.tread||0;d[22]=frontArm;d[23]=rearArm;
  c.curb=false;
  let dragYaw=0;
  for(let i=0;i<4;i++){
    const t=c.wheels[i],base=32+16*i;
    checkFailure(c,t);
    const off=hubs[i][1];
    placeContact(t,c,hubs[i],p.k,cos,sin,field);
    const road=surfaces[t.surface],drag=rolling(road,v);
    dragYaw+=off*(drag*(1+v2*.00022)+(t.water?waterDrag(v)*t.water:0))*.25;
    d[base]=t.temp;d[base+1]=t.wear;d[base+2]=t.spin;d[base+3]=t.damage;d[base+4]=+t.flat;
    d[base+5]=road.mu;d[base+6]=drag;d[base+7]=(wetSurfaces[t.surface]??wetGrip)/wetGrip;
    d[base+8]=+(t.surface==='grass');d[base+9]=t.water;d[base+14]=off;d[base+15]=t.radius;
  }
  globalThis.apexContact(d.buffer);
  for(let i=0;i<4;i++){
    const t=c.wheels[i],base=32+16*i;
    t.temp=d[base];t.wear=d[base+1];t.spin=d[base+2];
    t.load=d[base+10];t.mu=d[base+11];t.usage=d[base+12];t.slip=d[base+13];
    checkFailure(c,t);
  }
  c.skid=d[28];c.wheelSlip=d[29];
  return {fx:d[24],fy:d[25]/Math.cos(bank)-9.81*Math.tan(bank)*clamp(v/7),moment:d[26]+dragYaw,resist:d[27]};
}

  if(c.axial==null&&formula&&globalThis.apexFormula&&c.wheels.length===4){
    const forces=nativePatches(c,c.rig,model,tyre,hubs,armF,armR,throttle,brakeForce,p.k,cos,sin,field,dt,checkFailure);
    forces.fy=forces.fy/Math.cos(bank)-9.81*Math.tan(bank)*clamp(v/7);
    return forces;
  }
  let fx=0,fy=0,moment=0,slip=0,resist=0,burnout=0;
  c.curb=false;
  for(let i=0;i<4;i++){
    const t=c.wheels[i];
    checkFailure(c,t);
    placeContact(t,c,hubs[i],p.k,cos,sin,field);
    const axle=c.rig?(t.front?c.rig.frontLoad:c.rig.rearLoad):(t.front?nf:nr);
    if(c.rig)tyreState(c,t,i,model,tyre,dt);
    const transfer=clamp(c.latAcc*.055,-.34*axle,.34*axle);
    t.load=c.rig?loadPatch(c,t,axle,dt):axle*.5-transfer*t.side;
    t.mu=tyreGrip(tyre,t)*waterGrip(c.compound,t.water,v,t.surface)*model.grip*
      (formula?loadResponse(t):clamp(1-.014*(t.load-2.45),.84,1.04));
    if(formula){
      t.rolling=(c.axial??v)-c.rate*hubs[i][1];
      t.contactAngle=(t.front?c.angle:0)-Math.atan2(c.lateral+(t.front?armF:-armR)*c.rate,Math.max(6,t.rolling));
    }
    if(c.rig&&!t.flat)t.mu*=t.inflation;
  }
  if(formula)splitDrive(c,throttle,dt);
  for(let i=0;i<4;i++){
    const t=c.wheels[i],ax=t.front?armF:-armR,offset=hubs[i][1];
    const road=surfaces[t.surface],alpha=formula?t.contactAngle:t.front?frontSlip:rearSlip;
    const cap=t.mu*t.load;
    // Rear drive, front-biased brakes. The force vector cannot exceed the patch budget.
    const distribution=model.awd?(t.front?.19:.31):(t.front?0:.5);
    const longitudinal=throttle*distribution-brakeForce*(t.front?.29:.21);
    const traction=longitudinal>0&&model.kw&&!model.awd?
      1+(model.body==='coupe'?.23:.095)*(1-ramp(25,44,v)):1;
    let x,y;
    if(c.axial!=null){
      [x,y]=slidingPatch(c,t,model,ax,offset,formula?(t.front?0:t.drive):throttle*distribution,brakeForce,dt);
      slip=Math.max(slip,t.slip);
      if(!t.front)burnout=Math.max(burnout,clamp(t.kappa-.095));
    }else if(c.rig){[x,y]=patch(c,t,model,alpha,cap,formula?(t.front?0:t.drive):throttle,formula?1:distribution,brakeForce,traction,offset,dt);slip=Math.max(slip,t.slip);if(!t.front)burnout=Math.max(burnout,clamp(t.kappa-.095));}else{const ratio=longitudinal/(cap*traction);
    const corner=Math.tanh(alpha*(t.front?17:21))*(t.front?.963:1)*(1-.14*clamp((Math.abs(alpha)-.15)*2.3));
    const drive=clamp(ratio,-1,1)*Math.sqrt(1-corner*corner*(t.front?.38:.97));
    const norm=Math.hypot(drive,corner);
    const scale=cap/Math.max(1,norm);
    x=drive*scale*traction;y=corner*scale;
    t.usage=Math.min(1,norm);
    t.slip=clamp(Math.max((Math.abs(alpha)-.077)*5.4,(norm-1)*1.55,(Math.abs(ratio)-1)*.83))*clamp(v*.16);
    slip=Math.max(slip,t.slip);
    if(!t.front&&ratio>1)burnout=Math.max(burnout,clamp((ratio-1)*.8));
    t.spin+=(v-c.rate*offset)*dt/t.radius*(1+clamp(ratio-1)*.48-clamp(-ratio-1)*.52);
    }
    if(t.front){
      const a=Math.cos(c.angle),b=Math.sin(c.angle);
      [x,y]=[a*x-b*y,b*x+a*y];
    }
    // Collapsed carcass scrubs on the road and pulls toward the failed corner.
    if(t.flat&&c.axial==null)x-=clamp(v/4)*(.42*t.load+.0024*v2);
    fx+=x;fy+=y;moment+=ax*y-offset*x;
    if(t.water)resist+=waterDrag(v)*t.water*.25;
    const drag=rolling(road,v)*(1+v2*.00022)*.25+(c.rig?t.rollingLoss:0);
    resist+=drag;
    moment+=offset*(drag+(t.water?waterDrag(v)*t.water*.25:0));
    conditionTyre(c,t,v,tyre,dt);
  }
  c.skid=slip;c.wheelSlip=burnout;
  if(c.axial!=null){
    // Banking is fixed to the road, even through a 90 or 180 degree spin.
    const cross=fx*sin+fy*cos;
    const banking=cross*(1/Math.cos(bank)-1)-9.81*Math.tan(bank)*clamp(v/7);
    return {fx:fx+sin*banking,fy:fy+cos*banking,moment,resist};
  }
  return {fx,fy:fy/Math.cos(bank)-9.81*Math.tan(bank)*clamp(v/7),moment,resist};
}

// Thermal energy and abrasion evolve separately on each corner.
export function conditionTyre(c,t,v,tyre,dt){
    const rate=clamp(v/46,0,1.6);
    const work=t.usage**2*(.7+.3*t.load/4);
    const water=t.water??filmAt(c);
    const dryStress=tyre.tread?1-ramp(.04,tyre.tread===2?.59:.26,water):0;
    const heating=(1+dryStress*(tyre.tread===2?1.33:.89))*(.377+work*1.07+t.slip*1.19)*rate*tyre.warm;
    const ambient=27-5*(c.cloud??(c.weather==='clear'?0:1))-5*water;
    const cooling=(t.temp-ambient)*(.0046+v*.000092)*(t.surface==='grass'?1.6:1)
      +Math.max(0,t.temp-tyre.opt)*.047+water*(t.temp-17)*.0076*rate;
    t.temp=clamp(t.temp+dt*(heating-cooling+(c.rig?t.coreFlux||0:0)),25,154);
    if(!t.flat&&c.wearEnabled!==false)t.wear=clamp(t.wear+dt*(1+dryStress*(tyre.tread===2?3:1.9))*tyre.wear*spec(c).wear*rate*(.00053+.0018*work+.0037*t.slip)*(1+Math.max(0,t.temp-108)*.032));
    checkFailure(c,t);
}

export function propulsion(model,v,deploy){
  if(model.kw){
    const launch=27.778/model.launch*1.034+.18;
    const output=model.kw*(model.hybrid&&!deploy?.914:1);
    return Math.min(launch,output/Math.max(1,v));
  }
  const electric=model.hybrid&&deploy?(model.manualERS?5.7-4.26*ramp(81,100,v):2.2):0;
  return (15.3-.062*v+electric)*model.power;
}
export function dragForce(model,v,tow){
  const vmax=model.max/3.6;
  const drag=model.kw?(model.thrust-.2*(1+vmax*vmax*.00022))/(vmax*vmax):.00099*model.drag;
  const packageDrag=circuit.id==='daytona'&&model.body==='stock'?.807:1;
  return drag*packageDrag*v*v*(1-.23*tow);
}
export function advanceVehicle(c,input,dt,autoAngle=null,field=null,p=frame(c.s)){
  if(c.blocked){c.boost=false;c.brake=1;c.gas=0;c.skid=0;return 0}
  const sliding=beginSlide(c);
  const v=c.v,model=spec(c);
  c.contact=Math.max(0,c.contact-dt);
  c.gas=input.brake?0:clamp(input.gas);c.brake=clamp(input.brake);
  const requested=model.manualERS?!!input.boost:model.hybrid&&c.gas>.78;
  const engagement=1-clamp(input.clutch||0);
  const deploy=!!(engagement&&requested&&c.gas&&c.power>0&&v>10&&!c.off);
  c.boost=model.manualERS&&deploy;
  const recovery=v>5?(c.brake?.14:!c.gas?.038:requested?0:.005):0;
  const roadHybrid=c.rig&&model.kw&&model.hybrid&&!model.manualERS;
  // Effective battery draw in road-car simulation. Racing ERS retains its shorter duty cycle.
  const draw=roadHybrid?(model.key==='918'?.0088:.015):.04;
  const regen=roadHybrid?recovery*.36*clamp(v/26):recovery;
  const formula=!!c.rig&&model.category==='f1';
  if(!formula)c.power=model.hybrid?clamp(c.power+dt*(deploy?-draw:regen)):0;
  // In manual mode this is the only source of steering angle. No track data.
  const manual=autoAngle===null;
  const wheel=manual&&input.wheel===true;
  const desired=wheel?roadWheel(input.steer,model,steeringRange(v)):
    manual?clamp(input.steer,-1,1)*steeringRange(v)*model.steering:autoAngle;
  const response=wheel?38:manual?(Math.abs(desired)>Math.abs(c.angle)?7.5:14):18;
  if(wheel)c.handwheel=(c.handwheel??c.angle*6.8)+(input.handwheel-(c.handwheel??c.angle*6.8))*(1-Math.exp(-dt*response));
  else if(c.handwheel!=null)c.handwheel=null;
  c.angle=lerp(c.angle,desired,1-Math.exp(-dt*response));
  c.steer=clamp(c.angle/steeringRange(v),-1,1);
  const ratio=powertrain(c,model,dt);
  const output=formula?axleRequest(c,model,deploy,engagement,ratio):
     engagement*(c.rig?c.rig.pedal:c.gas)*ratio*propulsion(model,v,deploy);
  const drive=output*(1-.43*c.damage.body)*(1-(c.mechanical?.reduction||0));
  const forces=contacts(c,p,drive,c.rig?c.rig.master:c.brake,dt,field);
  const {fx,fy,moment,resist}=forces;
  if(formula){
    c.rig.contactAX=fx-resist;
    settleBattery(c,dt);
  }
  const airDrag=dragForce(model,v,c.tow)*(formula?.95:1)*(c.rig?c.rig.aeroDrag:1)*(1+.42*c.damage.body+.23*(c.damage.nose||0)+.064*c.damage.front)*(1-(!formula&&c.rig&&c.aero ? .088*c.aero:0));
  const inertia=c.rig?1.13+.087*c.rig.span*c.rig.span:2.12;
  let forward,rotation;
  if(sliding){
    const motion=advanceSlide(c,p,forces,airDrag,inertia,dt);
    forward=motion.forward;c.side=motion.side;rotation=motion.rotation;
  }else{
    const drag=airDrag+resist+(formula||c.gas?0:.72)+p.grade*9.81;
    const dynamic=clamp((v-5)/6);
    const kinematicRate=v*Math.tan(c.angle)/(c.rig?.span||base);
    const yawAcc=moment/inertia-.37*c.rate;
    const angular=clamp(c.rate+yawAcc*dt,-2.6,2.6);
    const sideways=c.lateral+(fy-v*c.rate)*dt;
    c.rate=lerp(kinematicRate,angular,dynamic);
    c.lateral=lerp(kinematicRate*(c.rig?c.rig.span*c.rig.weight:rearArm),sideways,dynamic);
    c.latAcc=lerp(c.latAcc,fy,1-Math.exp(-dt*11));
    const acc=fx-drag+c.lateral*c.rate*dynamic;
    c.acc=lerp(c.acc,acc,1-Math.exp(-dt*12));
    // A tow reduces actual drag. Only the final-drive rev limit bounds wheel speed.
    const limit=(model.category==='f1'?390:model.max*1.052)/3.6;
    c.v=clamp(v+dt*acc,0,limit);
    if(c.v<.1&&!c.gas)c.v=0;

    // Project the free vehicle velocity into circuit coordinates. Subtract the exact
    // road heading change so an unsteered vehicle preserves its world heading.
    const heading=c.yaw+c.rate*dt*.5;
    forward=c.v*Math.cos(heading)-c.lateral*Math.sin(heading);
    c.side=c.v*Math.sin(heading)+c.lateral*Math.cos(heading);
    rotation=c.rate*dt;
  }
  c.shunt*=Math.exp(-dt*6);
  const ds=forward*dt/Math.max(.23,1-p.k*c.x*Math.cos(p.bank));
  const end=Math.max(0,c.s+ds),q=frame(end);
  c.yaw=wrap(c.yaw+rotation+direction(p)-direction(q));
  c.x+=dt*(c.side+c.shunt);
  c.s=end;c.distance+=c.v*dt;
  c.blocked=false;
  let impact=0;
  const sideSign=Math.sign(c.x);
  let edge=wallAt(c.s,sideSign)-1.19-1.56*Math.abs(Math.sin(c.yaw));
  if(circuit.id==='sarthe'&&Math.abs(c.x)>5){
    // Sample both ends against narrowing runoffs, even when the centre is clear.
    const reach=2.84*Math.cos(c.yaw),swing=sideSign*2.84*Math.sin(c.yaw);
    edge=Math.min(edge,wallAt(c.s+reach,sideSign)-1.17-swing,wallAt(c.s-reach,sideSign)-1.17+swing);
  }
  if(Math.abs(c.x)>edge){
    const side=sideSign;
    c.x=side*(edge-.006);
    // At the La Source runoff, Ford split or Dunlop merge the wall is not
    // parallel to the road. The contact normal follows its actual slope.
    const span=Math.max(.27,1-q.k*c.x*Math.cos(q.bank));
    const slope=(wallAt(c.s+.5,side)-wallAt(c.s-.5,side))/span;
    const touch=railContact(c,side,slope,inertia);
    if(touch){
      if(c.contact<=0&&touch.closing>.5){
        impact=hit(c,touch.part,touch.closing,side);
        c.contact=.33;
      }
      fromTrack(c,touch.along,touch.side);
      c.rate=touch.omega;
      // Report a pinned car only after it has actually come to rest.
      if(touch.facing>.82&&c.v<.36&&Math.abs(c.rate)<.25){
        c.v=c.lateral=c.rate=0;releaseVelocity(c);c.blocked=true;
      }
    }
  }
  c.off=Math.abs(c.x)>halfRoad+.7;
  return impact;
}
