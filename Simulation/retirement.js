import {clamp,wallAt} from './track.js';
import {criticalDamage} from './physics.js';

export const CAUTION=.70, RETIRE=.90, CUTSCENE=4.8;
const wheels=['左前轮','右前轮','左后轮','右后轮'];

// Mechanical damage only. Thermal degradation and normal tread wear are serviceable.
export function retireIfNeeded(c,time){
  if(c.finish||c.retired||!c.damageEnabled)return;
  const d=c.damage;
  const failure=c.mechanical?.failed&&criticalDamage(c)<RETIRE;
  if(!failure&&criticalDamage(c)<RETIRE)return;
  const parts=[['车头',d.nose||0],['车身',d.body],['后翼',d.rear],
    ...c.wheels.map((t,i)=>[wheels[i],t.damage])];
  const [part,loss]=failure?['动力单元',1]:parts.reduce((a,b)=>a[1]>=b[1]?a:b);
  const side=c.x>0?-1:1;
  c.retired={part,loss,time,s:c.s,x:c.x,yaw:c.yaw,side,elapsed:0,
    startSpeed:c.v,wheel:wheels.indexOf(part),rpm:c.rpm};
  c.gas=0;c.brake=1;c.boost=false;c.blocked=true;c.steer=0;
  c.pit.planned=c.pit.queue=false;c.pit.stage='';
  c.tow=c.turbulence=c.skid=c.shunt=c.side=c.latAcc=0;
}

// Only the damaged car's run-out is animated. Classification uses the impact point.
export function runOut(c,dt){
  const r=c.retired;
  const t=r.elapsed=Math.min(CUTSCENE,r.elapsed+dt);
  const duration=clamp(.32+r.startSpeed*.027,.32,2.45);
  const remaining=Math.max(0,1-t/duration);
  const v=r.startSpeed*remaining*remaining;
  const step=(v+c.v)*.5*dt;
  c.acc=(v-c.v)/dt;c.v=v;
  c.rpm=Math.round(r.rpm*Math.max(0,1-t/.84)**2);
  c.s+=step*Math.max(0,Math.cos(c.yaw));
  const yaw=r.yaw-r.side*.24*(1-Math.exp(-t*3))*(r.startSpeed/65);
  c.yaw=yaw;
  const edge=wallAt(c.s,Math.sign(c.x))-1.19-1.56*Math.abs(Math.sin(yaw));
  c.x=clamp(c.x+step*Math.sin(yaw),-edge,edge);
  for(const wheel of c.wheels)wheel.spin+=step/(wheel.radius||.369);
}
