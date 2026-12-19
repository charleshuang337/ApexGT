import {releaseVelocity} from './slide.js';
import {COOL_SECONDS,coolingJob,fixCooling} from './failures.js';
import {LEN,clamp,lerp,mod,pitLane,mergeStart,pitExit,pitOffset,ramp,pitCenter,pitFrame,frame,vehicleFrame,point,circuit,onCircuit} from './track.js';
import {wheelHubs} from './ground.js';
import {spec} from './vehicles.js';
import {rainfall} from './conditions.js';
import {dryByService,waterOutlook} from './radar.js';
import {chassis,damageLevel,rainTyre} from './physics.js';

export {pitLane,pitExit,mergeStart};
export let pitEntry,pitCommit,pitBox,pitLimit;
export const stall=id=>LEN-circuit.stall-id*circuit.pitch;
export const stallOffset=id=>pitOffset(stall(id)-LEN)+circuit.side*5.87;
export const stallNumber=id=>id===0?'16':String(id).padStart(2,'0');
const shiftLength=10.4,stallSnap=.012,headway=7.45,launch=8.4,turnSpeed=8.6;
const boxBrake=9.5,entryBrake=29;
const parked=car=>car.pit.stage==='box'||car.pit.stage==='waiting';
export function pitState(compound){
  return {planned:false,strategyLap:0,wingRequested:false,unscheduled:false,phase:'',delay:0,join:0,weatherChoice:null,proposal:null,adviceId:0,weatherLap:-1,fitAt:0,advised:-1,cancelled:-1,next:compound,stage:'',start:0,stop:0,remain:0,duration:0,count:0,queue:false};
}
// Hysteresis keeps one shower near a crossover from producing alternate calls.
export function strategyTyre(c,climate,time,length){
  const dryChoice=length-c.s>3*LEN?'hard':'medium';
  if(climate.dynamic&&climate.rain<.2){
     const toGate=mod(pitCommit-c.s);
     const inLane=Math.max(0,laneMetres(stall(c.id)-LEN)-laneMetres(-circuit.commit));
     const lead=clamp(toGate/Math.max(25,c.v)+inLane/Math.max(12,pitLimit),8,45);
     if(dryByService(climate,time,lead))return dryChoice;
  }
  const bias=c.id?((c.id%5)-2)*.017:0;
  const ahead=climate.dynamic?rainfall(climate.sequence??climate.pattern,(time+Math.min(36,climate.duration*.085))/climate.duration):climate.rain;
  const trend=clamp(ahead-climate.rain,-.5,.5);
  const water=climate.line*.71+climate.mean*.29+trend*.19+bias;
  // Do not fit intermediates immediately before a sustained downpour.
  if(ahead>.72&&climate.rain>.28&&water>.31)return 'wet';
  if(water>=(c.compound==='wet'?.49:.61))return 'wet';
  if(water>=(rainTyre(c.compound)?.15:.235))return 'inter';
  return dryChoice;
}
// Time a weather stop against the next *reachable* pit entry. Estimate
// each fitting on the racing line, not the instant rain hits the visor.
export const tyreFamily=key=>rainTyre(key)?key:'dry';
function needed(water,current){
  if(water>=(current==='wet'?.49:.61))return 'wet';
  if(water>=(rainTyre(current)?.15:.235))return 'inter';
  return 'dry';
}
export function weatherWindow(c,climate,time,length){
  const remaining=climate.sessionSeconds?Math.max(0,climate.sessionSeconds-time):Infinity;
  const lap=Math.max(0,Math.floor(c.s/LEN)),pos=Math.max(0,c.s)-lap*LEN;
  const current=tyreFamily(c.compound);
  const now=needed(.85*climate.line+.15*climate.mean,current);
  const nominal=climate.nominalLap||120;
  const pace=c.lastLap>nominal*.58&&c.lastLap<nominal*1.75?c.lastLap:nominal;
  const gate=pitCommit-pos;
  // A confirmed stop already owns the approach. Do not move its
  // fitting to the next lap when it reaches the final decision metres.
  const missed=gate<=0||!c.pit.planned&&gate<=Math.max(45,c.v*.9);
  const service=Math.max(3,(laneMetres(-circuit.stall)-laneMetres(-circuit.commit))/pitLimit+1.5);
  const atPit=c.pit.stage;
  const state={current,now,next:now,laps:null,missed:false,lap:lap+1};
  if(atPit&&atPit!=='entry'&&atPit!=='approach'&&atPit!=='in')return {...state,reason:'locked'};
  const forecast=waterOutlook(climate,time);
  const choose=seconds=>{
    const soon=Math.min(25,.22*pace,Math.max(0,remaining-seconds));
    const after=.57*forecast(seconds)+.43*forecast(seconds+soon);
    return needed(after,current);
  };
  if(atPit){
    const eta=Math.max(0,laneMetres(-circuit.stall)-laneMetres(mod(c.s)-LEN))/pitLimit;
    return {...state,next:choose(eta),reason:'service',laps:0};
  }
  const left=Number.isFinite(remaining)?Math.min(99,Math.ceil(remaining/pace)):Math.ceil(length/LEN)-lap-1;
  let possible=false;
  const first=missed?1:0;
  for(let n=first;n<left;n++){
    const metres=gate+n*LEN;
    const eta=metres/LEN*pace;
    const entry=metres<650&&c.v>15?.55*eta+.45*metres/c.v:eta;
    const fit=entry+service;
    if(fit+4>=remaining)break;
    possible=true;
    const target=choose(fit);
    // A booked repair takes priority. Do not suggest skipping a necessary
    // stop even when the current tyre type will remain appropriate.
    if(n===first&&c.pit.planned)return {...state,next:target,laps:n,missed,reason:'booked'};
    if(target!==current)return {...state,next:target,laps:n,missed:missed&&n===1,reason:'change'};
    if(!climate.dynamic)break;
  }
  if(!possible)return {...state,reason:'finish'};
  return {...state,next:current,reason:'keep'};
}

export function weatherStop(c,climate,time,length){
  const p=c.pit,lap=Math.floor(c.s/LEN);
  if(p.stage||c.finish||c.retired||time<2)return;
  let next=strategyTyre(c,climate,time,length);
  if(!c.id&&climate.dynamic){
    // Avoid suggesting one compound in the radio and selecting a different
    // one at the pit entry. Revisit at 2 Hz and after a lap or rewind.
    if(!p.wxCheck||time<p.wxCheck||time-p.wxCheck>=.5||p.wxLap!==lap){
      const plan=weatherWindow(c,climate,time,length);
      p.wxCheck=time;p.wxLap=lap;
      p.wxTarget=plan.laps===0?plan.next:null;
    }
    const live=tyreFamily(next)!==tyreFamily(c.compound);
    const near=pitCommit-mod(c.s)<Math.max(1050,c.v*23);
    if(p.wxTarget&&(live||near))next=p.wxTarget==='dry'?(length-c.s>3*LEN?'hard':'medium'):p.wxTarget;
    else next=c.compound;
  }
  const changed=next!==c.compound&&(rainTyre(next)||rainTyre(c.compound));
  const eligible=changed&&lap>=0&&(lap+1)*LEN<length&&mod(c.s)<pitCommit;
  const proposal=eligible?next:null;
  if(p.proposal!==proposal){
    p.proposal=proposal;p.since=time;
  }
  if(!proposal){
    if(p.weatherChoice&&!p.chosen&&!p.planned)p.next=c.compound;
    p.weatherChoice=null;
    return;
  }
  if(time-p.since<2.5||p.cancelled===lap)return;
  if(c.id){
    p.weatherChoice=next;
    p.next=next;
    return;
  }
  if(mod(c.s)>pitCommit-120)return;
  if(p.weatherChoice!==next||p.weatherLap!==lap){
    p.weatherChoice=next;if(!p.chosen)p.next=next;
    p.weatherLap=lap;p.adviceId++;
  }
}
export function stintTyre(family,remaining){
  // A single lap at Le Mans is almost two laps at Spa. Do not put
  // the same short-stint soft back on after its wear forecast failed.
  if(family!=='dry')return family;
  const metres=remaining*LEN;
  return metres>21500?'hard':metres>7500?'medium':'soft';
}
// A future selection belongs to its lap. A puncture, an extra front wing,
// or driving straight into the lane should not put rain tyres on dry asphalt.
function holdFuture(c){
  const p=c.pit,lap=1+Math.floor(c.s/LEN);
  if(!(p.strategyLap>lap))return;
  p.followLap=p.strategyLap;p.followTyre=p.next;
  p.strategyLap=0;p.chosen=false;p.planChoice=false;
  p.next=p.weatherChoice||stintTyre(tyreFamily(c.compound),p.followLap-lap);
}
export function bookService(c,climate,time,length){
  const p=c.pit;
  holdFuture(c);
  if(!p.chosen&&climate){
    const q=weatherWindow(c,climate,time,length);
    const family=q.laps===0?q.next:q.current;
    const left=Math.ceil((length-c.s)/LEN)-1;
    const span=Math.min(left,p.followLap?p.followLap-q.lap:Infinity,q.laps>0?q.laps:Infinity);
    p.next=stintTyre(family,span);
  }
  p.planned=true;
}
// A cooling lap can make a set look safer than it is on a second flyer.
export function tyreWearRate(c,t,stint){
 const average=t.wear/Math.max(1,stint);
 const flying=c.q?.phase==='hot'?c.s-c.q.flyStart:0;
 if(!(flying>=.45*LEN&&Number.isFinite(t.flyWear)))return average;
 return Math.max(average,(t.wear-t.flyWear)/flying);
}
// Extrapolate each fitted tyre to the next finish line, reserving 5% for traffic.
export function forecastStop(c,length,startOffset=0,climate=null,time=0){
  const pit=c.pit,pos=mod(c.s),lap=Math.floor(c.s/LEN);
  if(!c.wearEnabled||pit.stage||pit.planned||pit.advised===lap||pit.cancelled===lap||
    (lap+1)*LEN>=length||pos<pitCommit-Math.min(1280,LEN*.18)||pos>=pitCommit-75)return;
  const stint=c.s-(pit.count?pit.fitAt:startOffset);
  if(stint<LEN*.45)return;
  const distance=(lap+2)*LEN-c.s;
  const projected=c.wheels.map(t=>t.wear+distance*tyreWearRate(c,t,stint));
  const peak=Math.max(...projected);
  if(peak<.95)return;
  pit.advised=lap;pit.riskWheel=projected.indexOf(peak);
  bookService(c,climate,time,length);
  if(!climate&&!pit.chosen&&!pit.followLap)pit.next=pit.weatherChoice||(rainTyre(c.compound)?c.compound:length-(lap+1)*LEN>2*LEN||c.compound!=='soft'||peak>1.55?'hard':'medium');
}
const ease=t=>t*t*(3-2*t);
const gap=(a,b)=>mod(b.s-a.s+LEN*.5)-LEN*.5;
// Pit cars take the shorter, inside arc. Queue separation and speed must use
// physical lane metres rather than the centreline station around La Source.
let pathLength;
onCircuit(()=>{
  pitEntry=LEN-circuit.entry;pitCommit=LEN-circuit.commit;pitBox=circuit.box;pitLimit=circuit.limit/3.6;
  pathLength=[0];
  for(let i=-circuit.commit;i<pitExit;i++){
    const a=pitCenter(i),b=pitCenter(i+1);
    pathLength.push(pathLength.at(-1)+Math.max(.05,Math.hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2])));
  }
  const zero=pathLength[circuit.commit];
  pathLength=pathLength.map(d=>d-zero);
});
export function laneMetres(s){
  if(s<=-circuit.commit)return pathLength[0]+s+circuit.commit;
  if(s>=pitExit)return pathLength.at(-1)+s-pitExit;
  const i=Math.floor(s),j=i+circuit.commit;return lerp(pathLength[j],pathLength[j+1],s-i);
}
function laneStation(m){
  if(m<pathLength[0])return -circuit.commit+m-pathLength[0];
  if(m>=pathLength.at(-1))return pitExit+m-pathLength.at(-1);
  let a=0,b=pathLength.length-1;
  while(b-a>1){const mid=(a+b)>>1;if(pathLength[mid]>m)b=mid;else a=mid}
  return a+(m-pathLength[a])/(pathLength[b]-pathLength[a])-circuit.commit;
}
const localStation=c=>mod(c.s+1000)-1000;
export function pitFollow(s,metres){
  const local=mod(s+1000)-1000;
  const behind=laneStation(laneMetres(local)-metres);
  return pitCenter(behind);
}
// The painted pit mouths are continuous surfaces. Decode the player's actual
// position against the pit centre, not the centreline metadata (the two paths
// use different chord lengths at Ford). Stations are relative to the line.
const mouths={
  spa:{from:-359,to:-342,floor:4.45,span:16,reach:10.4},
  sarthe:{from:-687,to:-502,floor:6.18,span:46,reach:11.38},
  daytona:{from:-422,to:-281,floor:6.52,span:48,reach:12.37}
};
export function pitSteeringMargin(s){
  const a=mouths[circuit.id],local=mod(s)-LEN;
  return a.reach*ramp(a.from-52,a.from,local)*(1-ramp(a.to,a.to+9,local));
}
export function inPitMouth(c){
  if(c.id||c.retired||c.finish||c.v<.08||c.pit.stage)return false;
  const a=mouths[circuit.id],s=mod(c.s)-LEN;
  if(s<a.from||s>a.to||c.x*circuit.side<a.floor)return false;
  const p=frame(s),q=pitFrame(s),v=point(s,c.x);
  const cross=q.dx*(v[2]-q.z)-q.dz*(v[0]-q.x);
  const heading=Math.atan2(p.dx*q.dz-p.dz*q.dx,p.dx*q.dx+p.dz*q.dz);
  return Math.abs(cross)<2.67&&Math.cos(c.yaw-heading)>.54;
}
// One draw per stop. Hash simulation ticks so a replay across the gate sees
// the same service interval, including a rewind before the original call.
function crewDelay(c,time){
  let x=Math.round(time*120)^Math.imul(c.pit.count+1,0x9e3779b9)^LEN;
  x=Math.imul(x^(x>>>16),0x7feb352d);x=Math.imul(x^(x>>>15),0x846ca68b);
  return 1+((x^(x>>>16))>>>0)%2001/1000;
}
export function enterPit(c,time=0,direct=false){
  const pit=c.pit;
  const lap=Math.floor(c.s/LEN)*LEN;
  const join=direct?mouths[circuit.id].span:0,late=direct&&!pit.planned;
  if(!c.id)holdFuture(c);
  Object.assign(pit,{stage:'entry',strategyLap:0,activated:false,start:c.s,from:c.x,stop:lap+stall(c.id),
    planned:false,queue:false,afterBox:0,previousCompound:c.compound,arrival:time,arrivalS:c.s,join,entryYaw:c.yaw,
    // Predicted crossing order at a common merge point. The value has
    // units of metres and is fixed for the life of the reservation.
    ticket:laneMetres(localStation(c))+.86*c.v+.25*circuit.side*c.x-45*time,blending:false,
    unscheduled:late,delay:late?crewDelay(c,time):0,phase:'',replacingWing:false,duration:0,remain:0});
  // Take ownership of the visual steering axis at the actual gate.
  c.handwheel=clamp(c.handwheel??c.angle*6.8,-1.31,1.31);
  if(c.axial!=null)releaseVelocity(c);
  c.lateral=c.rate=c.side=c.shunt=c.tow=c.turbulence=0;
  c.boost=c.off=c.curb=c.blocked=false;c.skid=0;
  if(direct)c.yaw=0;
}

// Booked stops use the approach aid. A driver may also cross into the marked
// lane naturally. In either case the same traffic and release checks apply.
export function approachPit(c,cars,time){
  const pos=mod(c.s);
  const scheduled=c.pit.planned&&pos>=pitCommit&&pos<=pitEntry+1;
  const direct=!scheduled&&inPitMouth(c);
  if(!scheduled&&!direct)return false;
  // A booked gate cannot rescue a sideways car. Continue on the tyre
  // solver until the chassis and the direction of motion can both turn in.
  if(c.blocked||c.axial!=null&&(c.axial<c.v*.86||Math.abs(c.rate)>1.3)||Math.cos(c.yaw)<.54)return false;
  enterPit(c,time,direct);
  return true;
}

// A car owns a private box while stationary. Any car turning into or out of a
// box also reserves the through lane. Pit traffic has priority over a release.
function laneGap(c,cars){
  let free=Infinity,speed=0,opening=false,parallel=Infinity;
  for(const o of cars){
    if(o===c||o.finish||o.retired||!o.pit.stage||parked(o))continue;
    const d=laneMetres(localStation(o))-laneMetres(localStation(c));
    // Adjacent cars may still be on parallel paths. A fixed ordering
    // covers three-abreast arrivals as well as two cars sharing a gate.
    const both=c.pit.stage==='entry'&&o.pit.stage==='entry';
    if(both&&Math.abs(d)<15){
      parallel=Math.min(parallel,Math.abs(d));
      const first=o.pit.ticket>c.pit.ticket||o.pit.ticket===c.pit.ticket&&o.id<c.id;
      if(d< -12||d<12&&!first){
        if(-d<headway+1.6)opening=true;
        continue;
      }
    }else if(d<=0)continue;
    if(d-headway<free){
      free=d-headway;
      speed=Math.max(0,o.v-(both?Math.max(0,headway+1.65-d)*1.9:0));
    }
  }
  return {free:Math.max(0,free),speed,opening,parallel};
}
export function releaseConflict(c,cars){
  // Reserve enough space to finish the turn AND accelerate to the lane limit.
  // A stationary leader must clear the whole merge corridor. A following car
  // is assumed to keep its speed without braking for the car leaving the box.
  const mergeTime=turnSpeed/launch+(shiftLength-turnSpeed**2/(2*launch))/turnSpeed;
  for(const o of cars){
    if(o===c||o.finish||o.retired||parked(o))continue;
    if(!o.pit.stage&&o.x*circuit.side<12.5)continue; // separated by the concrete wall
    const d=laneMetres(localStation(o))-laneMetres(localStation(c));
    if(d>=0&&d<=shiftLength+headway+2.15)return 'front';
    const closing=Math.max(o.v,pitLimit);
    const catchUp=Math.max(0,closing-turnSpeed)**2/(2*launch);
    const rearDistance=closing*(mergeTime+.19)-shiftLength+catchUp+headway+1;
    if(d<0&&-d<=rearDistance)return 'rear';
  }
  return '';
}
function mergeBusy(c,cars){
  return cars.some(o=>{
    if(o===c||o.finish||o.retired||o.pit.stage||o.x*circuit.side<(circuit.id==='sarthe'?-1.2:2.85))return false;
    const d=gap(c,o),closing=Math.max(0,o.v-c.v);
    const launchDelay=Math.max(0,pitLimit-c.v)**2/(2*launch);
    return d>-(closing*3.55+launchDelay+12)&&d<Math.max(12,(c.v-o.v)*4.6+8);
  });
}

export const AUTO_WING=.25,TYRE_SECONDS=2.6,WING_SECONDS=7.8;
export const wingService=c=>!!c.pit.wingRequested||c.damage.front>=AUTO_WING;
export function stopDuration(c){
  return TYRE_SECONDS+(wingService(c)?WING_SECONDS:0)+(coolingJob(c)?COOL_SECONDS:0)+(c.pit.stage?c.pit.delay||0:0);
}
export function servicePhase(p){
  const work=p.duration-p.remain-(p.delay||0);
  if(work<0)return 'waitingCrew';
  if(p.cooling&&work>=TYRE_SECONDS+(p.replacingWing?WING_SECONDS:0))return 'cooling';
  if(!p.replacingWing||work<TYRE_SECONDS)return 'tyres';
  if(work<5.45)return 'remove';
  return work<8.97?'replace':'lock';
}

// Evaluate the path rendered by vehicleFrame, including the curved physical
// pit-mouth join and the lateral offset to the team's stationary work bay.
function lanePath(c,metres,depart){
  const p=c.pit,station=laneStation(metres);
  const s=c.s+station-localStation(c);
  const box=laneMetres(mod(p.stop+1000)-1000),lane=pitOffset(station);
  let x=lane;
  if(p.stage==='entry'){
    const distance=p.join||(circuit.id==='daytona'?74:circuit.id==='sarthe'?48:26);
    x=lerp(p.from,lane,ramp(p.start,p.start+distance,s));
  }else{
    const u=clamp(1-(depart?metres-box:box-metres)/shiftLength);
    x+=circuit.side*5.87*ease(u);
  }
  return vehicleFrame({s,x,pit:p});
}
function centreWheel(c){
  c.angle=0;c.steer=0;
  if(!c.id||c.handwheel!=null)c.handwheel=0;
}
function laneWheel(c,dt){
  const p=c.pit;
  if(p.stage==='box'||p.stage==='waiting'||!p.stage){centreWheel(c);return}
  const m=laneMetres(localStation(c));
  const depart=p.stage==='out'||p.stage==='lane'||p.stage==='exit';
  const look=clamp(.7+.025*c.v,.75,2.1);
  const a=lanePath(c,m-1.9,depart),b=lanePath(c,m+look*.36,depart),d=lanePath(c,m+2.6+look,depart);
  const ux=b.x-a.x,uz=b.z-a.z,vx=d.x-b.x,vz=d.z-b.z;
  const divisor=Math.max(.03,Math.hypot(ux,uz)*Math.hypot(vx,vz)*Math.hypot(ux+vx,uz+vz));
  const k=2*(ux*vz-uz*vx)/divisor;
  const mounts=wheelHubs(c),span=mounts[0][0]-mounts[2][0];
  const s=localStation(c);
  const stop=laneMetres(mod(p.stop+1000)-1000)-m;
  const unwind=depart?1-ramp(pitExit-12,pitExit-2,s):ramp(.18,2.65,stop);
  const road=clamp(Math.atan(span*k),-.372,.372)*unwind;
  const target=clamp(road*6.8,-1.31,1.31);
  const prev=c.handwheel??clamp(c.angle*6.8,-1.31,1.31);
  const ease=1-Math.exp(-dt*17.);
  c.handwheel=prev+clamp((target-prev)*ease,-8.9*dt,8.9*dt);
  c.angle+=clamp((road-c.angle)*ease,-2.3*dt,2.3*dt);
  c.steer=clamp(c.angle/.37,-1,1);
}
// This is a fixed world-space service location. The pit crew must not move
// with the car while the driver is approaching the stall or pulling away.
export function pitStopView(c){
  const p=c.pit;
  if(c.id||!p.stage)return;
  const stop=mod(p.stop+1000)-1000,centre=laneMetres(stop);
  const remaining=centre-laneMetres(localStation(c));
  const distance=Math.max(0,remaining);
  const arriving=p.stage==='in'||p.stage==='approach'||p.stage==='entry';
  // Integrate the same speed envelope as service(). The approach is
  // already braking at turn-in, then takes a short distance to reach the
  // lower turning speed. Treating either transition as instantaneous made
  // the runners change pace for a few frames as the driver entered the box.
  const slowing=turnSpeed**2/(2*boxBrake);
  const atTurn=Math.min(pitLimit,Math.sqrt(2*boxBrake*shiftLength));
  const before=Math.max(0,distance-shiftLength);
  const approach=Math.min(pitLimit,Math.sqrt(atTurn**2+2*boxBrake*before));
  const cruise=Math.max(0,before-(pitLimit**2-atTurn**2)/(2*boxBrake));
  const into=Math.min(distance,shiftLength);
  const turning=Math.sqrt(Math.max(turnSpeed**2,atTurn**2-2*entryBrake*(shiftLength-into)));
  const seconds=cruise/pitLimit+(approach-atTurn)/boxBrake+
    turnSpeed/boxBrake+(into-slowing)/turnSpeed-(turning-turnSpeed)**2/(2*entryBrake*turnSpeed);
  // Parking snaps the final few millimetres to the wheel marks. Subtract
  // that remaining brake time from the approach so the crew clock cannot
  // skip a step on the frame the car stops. Track stations are not metres.
  const finalMetres=Math.max(0,centre-laneMetres(stop-stallSnap));
  const eta=Math.max(0,(distance<=slowing?Math.sqrt(2*distance/boxBrake):seconds)-Math.sqrt(2*finalMetres/boxBrake));
  const elapsed=arriving?-eta:p.stage==='box'?p.duration-p.remain:p.duration+(p.afterBox||0);
  const work=elapsed-p.delay;
  // Stage the crew beyond the close camera's range even without a booking.
  // The delay changes when they run out, never when they become visible.
  if(arriving?distance>132:p.stage!=='box'&&work>6.1&&remaining< -66)return;
  const b=vehicleFrame({pit:{stage:'box'},s:p.stop,x:stallOffset(0)});
  return {work,approach:arriving,distance,xyz:[-b.z*100,b.x*100,b.y*100+.8],pose:[Math.atan2(b.dx,-b.dz),Math.atan(b.grade),b.bank,0]};
}

export function service(c,dt,cars=[c]){
  const pit=c.pit;
  pit.queue=false;
  if(['waiting','out','lane','exit'].includes(pit.stage))pit.afterBox=(pit.afterBox||0)+dt;
  if(pit.stage==='box'||pit.stage==='waiting')centreWheel(c);
  if(pit.stage==='box'){
    c.brake=1;c.gas=0;c.v=0;c.acc=0;
    pit.remain=Math.max(0,pit.remain-dt);
    pit.phase=servicePhase(pit);
    if(pit.remain===0){
      c.wheels=chassis(pit.next).wheels;
      c.compound=pit.next;
      if(pit.replacingWing)c.damage.front=0;
      if(pit.cooling)fixCooling(c);
      pit.fitAt=c.s;pit.chosen=false;pit.planChoice=false;pit.weatherChoice=null;pit.proposal=null;
      pit.count++;pit.stage='waiting';pit.phase='';pit.wingRequested=false;
      if(pit.followLap){
        if(pit.followLap>1+Math.floor(c.s/LEN)){
           pit.strategyLap=pit.followLap;pit.next=pit.followTyre;pit.chosen=true;pit.planChoice=true;
        }
        pit.followLap=0;pit.followTyre='';
      }
    }
    return;
  }
  if(pit.stage==='waiting'){
    pit.conflict=releaseConflict(c,cars);
    if(pit.conflict){pit.queue=true;return}
    pit.stage='out';
  }
  const before=c.v,oldX=c.x;
  const turningIn=pit.stage==='approach'||pit.stage==='in';
  const {free,speed,parallel,opening}=laneGap(c,cars);
  const station=localStation(c);
  const onExit=pit.stage==='lane'||pit.stage==='exit';
  const hold=mergeStart-4;
  const day=circuit.id==='daytona',le=circuit.id==='sarthe';
  const exitGap=onExit&&station>hold-(day?225:74)&&station<=hold+.01&&mergeBusy(c,cars)?
    Math.max(0,laneMetres(hold)-laneMetres(station)):Infinity;
  const room=Math.min(free,exitGap);
  const boxAt=laneMetres(mod(pit.stop+1000)-1000);
  const toStop=turningIn?Math.max(0,boxAt-laneMetres(station)):Infinity;
  let laneSpeed=pitLimit;
  if(station<circuit.limitStart){
    const toLine=laneMetres(circuit.limitStart)-laneMetres(station);
    laneSpeed=Math.min(day?86:le?44:26,Math.sqrt(pitLimit**2+2*(day?15:11)*toLine));
    if(le)laneSpeed=Math.min(laneSpeed,44-27*ramp(-543,-466,station)*(1-ramp(-375,-278,station))-
      23*ramp(-275,-235,station)*(1-ramp(-183,-139,station)));
    if(!day&&!le)laneSpeed-=10*ramp(-377,-346,station)*(1-ramp(-320,-270,station));
  }else if(onExit&&station>circuit.limitEnd){
    if(day)laneSpeed=Math.min(spec(c).speedLimit*.91,49+29*ramp(1360,1740,station));
    else if(le)laneSpeed+=21*ramp(circuit.limitEnd,pitExit,station);
    else laneSpeed+=14*ramp(mergeStart,pitExit,station)-11.7*ramp(161,214,station)*(1-ramp(248,288,station));
  }
  if(opening&&station<circuit.limitStart){
    const toLimit=laneMetres(circuit.limitStart)-laneMetres(station);
    laneSpeed=Math.max(laneSpeed,Math.min(c.v,Math.sqrt(pitLimit**2+2*entryBrake*Math.max(0,toLimit-2))));
  }
  const desired=Math.min(laneSpeed,Math.sqrt(toStop*2*boxBrake),Math.sqrt(free*27+speed*speed),Math.sqrt(exitGap*27),
    pit.stage==='in'||pit.stage==='out'?turnSpeed:Infinity);
  c.v=clamp(desired,Math.max(0,c.v-dt*entryBrake),c.v+dt*launch);
  if(station<circuit.limitEnd&&laneMetres(station)+c.v*dt>=laneMetres(circuit.limitStart)){
    c.v=Math.min(c.v,pitLimit);
  }
  // In the fan-in, headway is a target for the brake controller. The
  // single-file lane becomes a hard stop constraint only after the merge.
  const ds=Math.min(c.v*dt,toStop,pit.stage==='entry'?Infinity:room);
  if(ds<c.v*dt)c.v=ds/dt;
  if(room<.04&&(pit.stage!=='entry'||c.v<.6))pit.queue=true;
  c.brake=+(c.v<before||pit.queue);c.gas=+(c.v>before);c.acc=(c.v-before)/dt;
  const joining=pit.join&&pit.stage==='entry'&&c.s-pit.start<pit.join;
  if(joining){
    // Advance in physical metres on the joining curve. At the Bus Stop
    // hairpin the main track stations compress sharply towards the inside.
    const scale=Math.max(.05,vehicleFrame(c).stationScale||1);
    const left=pit.start+pit.join-c.s;
    if(ds/scale<=left)c.s+=ds/scale;
    else c.s+=laneStation(laneMetres(station+left)+ds-left*scale)-station;
  }else c.s+=laneStation(laneMetres(station)+ds)-station;
  const pos=localStation(c),lane=pitOffset(pos),side=circuit.side;
  if(pit.stage==='entry'){
    const t=ramp(pit.start,pit.start+(pit.join||(day?74:le?48:26)),c.s);
    const target=lerp(pit.from,lane,t);
    if(!pit.join&&(Number.isFinite(parallel)||pit.blending)){
      // Track separation in the local lane frame. On the Ford split
      // and Bus Stop the main track itself turns away from the lane.
      const base=oldX+(lane-pitOffset(station));
      const move=dt*11*ramp(6,9.3,parallel);
      c.x=clamp(target,base-move,base+move);
      pit.blending=Math.abs(c.x-target)>.01;
    }else c.x=target;
    if(pos>=circuit.limitStart-(le?16:0))pit.stage='approach';
  }else if(turningIn){
    const t=clamp(1-(toStop-ds)/shiftLength);
    c.x=lane+side*5.87*ease(t);
    if(pit.stop-c.s<stallSnap){
      c.s=pit.stop;c.x=stallOffset(c.id);c.v=0;c.brake=1;pit.stage='box';
      pit.replacingWing=wingService(c);pit.cooling=coolingJob(c);
      pit.duration=pit.remain=stopDuration(c);pit.phase=servicePhase(pit);
    }else if(t>0)pit.stage='in';
  }else if(pit.stage==='out'){
    const t=clamp((laneMetres(pos)-boxAt)/shiftLength);
    c.x=lane+side*5.87*(1-ease(t));
    if(t>=1)pit.stage='lane';
  }else{
    c.x=lane;
    if(pos>=mergeStart)pit.stage='exit';
    if(pos>=pitExit){
      pit.stage='';pit.join=0;pit.delay=0;pit.unscheduled=false;c.aim=c.x;c.yaw=0;centreWheel(c);c.contact=.25;return;
    }
  }
  const lateral=joining?0:c.x-oldX-(lane-pitOffset(station));
  const step=Math.hypot(ds,lateral);c.distance+=step;
  const hubs=wheelHubs(c);
  for(let i=0;i<4;i++){const t=c.wheels[i];t.spin+=step/(t.radius||hubs[i][2]);t.surface='apron';t.temp=Math.max(48,t.temp-dt*.205)}
  if(ds>0)c.yaw=pit.join&&pit.stage==='entry'?0:Math.atan2(lateral,ds);
  if(pit.stage==='box')c.yaw=0;
  laneWheel(c,dt);
}
