import {LEN,clamp,lerp,mod,pitLane,mergeStart,pitExit,pitOffset,ramp,pitCenter,circuit,onCircuit} from './track.js';
import {wheelHubs} from './ground.js';
import {spec} from './vehicles.js';
import {rainfall} from './conditions.js';
import {chassis,damageLevel,rainTyre} from './physics.js';

export {pitLane,pitExit,mergeStart};
export let pitEntry,pitCommit,pitBox,pitLimit;
export const stall=id=>LEN-circuit.stall-id*circuit.pitch;
export const stallOffset=id=>pitOffset(stall(id)-LEN)+circuit.side*5.87;
export const stallNumber=id=>id===0?'16':String(id).padStart(2,'0');
const shiftLength=10.4,headway=7.45,launch=8.4,turnSpeed=8.6;
const parked=car=>car.pit.stage==='box'||car.pit.stage==='waiting';
export function pitState(compound){
  return {planned:false,weatherChoice:null,proposal:null,adviceId:0,weatherLap:-1,fitAt:0,advised:-1,cancelled:-1,next:compound,stage:'',start:0,stop:0,remain:0,duration:0,count:0,queue:false};
}
// Hysteresis keeps one shower near a crossover from producing alternate calls.
export function strategyTyre(c,climate,time,length){
  const bias=c.id?((c.id%5)-2)*.017:0;
  const ahead=climate.dynamic?rainfall(climate.pattern,(time+Math.min(36,climate.duration*.085))/climate.duration):climate.rain;
  const trend=clamp(ahead-climate.rain,-.5,.5);
  const water=climate.line*.71+climate.mean*.29+trend*.19+bias;
  // Do not fit intermediates immediately before a sustained downpour.
  if(ahead>.72&&climate.rain>.28&&water>.31)return 'wet';
  if(water>=(c.compound==='wet'?.49:.61))return 'wet';
  if(water>=(rainTyre(c.compound)?.15:.235))return 'inter';
  return length-c.s>3*LEN?'hard':'medium';
}
export function weatherStop(c,climate,time,length){
  const p=c.pit,lap=Math.floor(c.s/LEN);
  if(p.stage||c.finish||c.retired||time<2)return;
  const next=strategyTyre(c,climate,time,length);
  const changed=next!==c.compound&&(rainTyre(next)||rainTyre(c.compound));
  const eligible=changed&&lap>=0&&(lap+1)*LEN<length&&mod(c.s)<pitCommit;
  const proposal=eligible?next:null;
  if(p.proposal!==proposal){
    p.proposal=proposal;p.since=time;
  }
  if(!proposal){
    if(p.weatherChoice&&!p.chosen)p.next=p.planned?next:c.compound;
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
// Extrapolate each fitted tyre to the next finish line, reserving 5% for traffic.
export function forecastStop(c,length,startOffset=0){
  const pit=c.pit,pos=mod(c.s),lap=Math.floor(c.s/LEN);
  if(!c.wearEnabled||pit.stage||pit.planned||pit.advised===lap||pit.cancelled===lap||
    (lap+1)*LEN>=length||pos<pitCommit-Math.min(1280,LEN*.18)||pos>=pitCommit-75)return;
  const stint=c.s-(pit.count?pit.fitAt:startOffset);
  if(stint<LEN*.45)return;
  const distance=(lap+2)*LEN-c.s;
  const projected=c.wheels.map(t=>t.wear*(1+distance/stint));
  const peak=Math.max(...projected);
  if(peak<.95)return;
  pit.advised=lap;pit.riskWheel=projected.indexOf(peak);
  pit.planned=true;
  if(!pit.chosen)pit.next=pit.weatherChoice||(rainTyre(c.compound)?c.compound:length-(lap+1)*LEN>2*LEN||c.compound!=='soft'||peak>1.55?'hard':'medium');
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
export function enterPit(c,time=0){
  const pit=c.pit;
  const lap=Math.floor(c.s/LEN)*LEN;
  Object.assign(pit,{stage:'entry',start:c.s,from:c.x,stop:lap+stall(c.id),
    planned:false,queue:false,arrival:time,arrivalS:c.s});
  c.angle=c.steer=c.lateral=c.rate=c.side=c.shunt=c.tow=c.turbulence=0;
  c.boost=c.off=c.curb=c.blocked=false;c.skid=0;
}

// Booked cars join the queue on the approach. Do not insert a new car on top
// of a queue that has backed up past the entry line.
export function approachPit(c,cars,time){
  const pos=mod(c.s);
  if(!c.pit.planned||pos<pitCommit||pos>pitEntry+1)return false;
  const {free}=laneGap(c,cars);
  if(free<.01){
    c.pit.queue=true;
    c.v=0;c.gas=0;c.brake=1;
    return false;
  }
  enterPit(c,time);
  return true;
}

// A car owns a private box while stationary. Any car turning into or out of a
// box also reserves the through lane. Pit traffic has priority over a release.
function laneGap(c,cars){
  let free=Infinity,speed=0;
  for(const o of cars){
    if(o===c||o.finish||o.retired||!o.pit.stage||parked(o))continue;
    const d=laneMetres(localStation(o))-laneMetres(localStation(c));
    const sameGate=c.pit.stage==='entry'&&o.pit.stage==='entry'&&Math.abs(d)<1;
    if(!c.pit.stage&&o.pit.stage==='entry'&&Math.abs(d)<headway){free=0;continue}
    const first=o.pit.arrival<c.pit.arrival||
      (o.pit.arrival===c.pit.arrival&&(o.pit.arrivalS>c.pit.arrivalS||
       (o.pit.arrivalS===c.pit.arrivalS&&o.id<c.id)));
    if((sameGate?first:d>0)&&d-headway<free){free=d-headway;speed=o.v}
  }
  return {free:Math.max(0,free),speed};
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

export function stopDuration(c){
  return 2.6+(c.damage.front>0?1.25+5.65*c.damage.front:0);
}
export function service(c,dt,cars=[c]){
  const pit=c.pit;
  pit.queue=false;
  if(pit.stage==='box'){
    c.brake=1;c.gas=0;c.v=0;c.acc=0;
    pit.remain=Math.max(0,pit.remain-dt);
    if(pit.remain===0){
      c.wheels=chassis(pit.next).wheels;
      c.compound=pit.next;
      if(pit.replacingWing)c.damage.front=0;
      pit.fitAt=c.s;pit.chosen=false;pit.weatherChoice=null;pit.proposal=null;
      pit.count++;pit.stage='waiting';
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
  const {free,speed}=laneGap(c,cars);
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
  const desired=Math.min(laneSpeed,Math.sqrt(toStop*19),Math.sqrt(free*27+speed*speed),Math.sqrt(exitGap*27),
    pit.stage==='in'||pit.stage==='out'?turnSpeed:Infinity);
  c.v=clamp(desired,Math.max(0,c.v-dt*29),c.v+dt*launch);
  if(station<circuit.limitEnd&&laneMetres(station)+c.v*dt>=laneMetres(circuit.limitStart)){
    c.v=Math.min(c.v,pitLimit);
  }
  const ds=Math.min(c.v*dt,toStop,room);
  if(ds<c.v*dt)c.v=ds/dt;
  if(room<.04)pit.queue=true;
  c.brake=+(c.v<before||pit.queue);c.gas=+(c.v>before);c.acc=(c.v-before)/dt;
  c.s+=laneStation(laneMetres(station)+ds)-station;
  const pos=localStation(c),lane=pitOffset(pos),side=circuit.side;
  if(pit.stage==='entry'){
    const t=ramp(pit.start,pit.start+(day?74:le?48:26),c.s);
    c.x=lerp(pit.from,lane,t);
    if(pos>=circuit.limitStart-(le?16:0))pit.stage='approach';
  }else if(turningIn){
    const t=clamp(1-(toStop-ds)/shiftLength);
    c.x=lane+side*5.87*ease(t);
    if(pit.stop-c.s<.012){
      c.s=pit.stop;c.x=stallOffset(c.id);c.v=0;c.brake=1;pit.stage='box';
      pit.replacingWing=c.damage.front>0;
      pit.duration=pit.remain=stopDuration(c);
    }else if(t>0)pit.stage='in';
  }else if(pit.stage==='out'){
    const t=clamp((laneMetres(pos)-boxAt)/shiftLength);
    c.x=lane+side*5.87*(1-ease(t));
    if(t>=1)pit.stage='lane';
  }else{
    c.x=lane;
    if(pos>=mergeStart)pit.stage='exit';
    if(pos>=pitExit){
      pit.stage='';c.aim=c.x;c.yaw=0;c.angle=0;c.contact=.25;return;
    }
  }
  const lateral=c.x-oldX-(lane-pitOffset(station));
  const step=Math.hypot(ds,lateral);c.distance+=step;
  const hubs=wheelHubs(c);
  for(let i=0;i<4;i++){const t=c.wheels[i];t.spin+=step/(t.radius||hubs[i][2]);t.surface='apron';t.temp=Math.max(48,t.temp-dt*.205)}
  if(ds>0)c.yaw=Math.atan2(lateral,ds);
  if(pit.stage==='box')c.yaw=0;
  c.angle=c.yaw*.18;
}
