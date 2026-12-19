import {frame,wallAt} from './track.js';
import {criticalDamage,direction} from './physics.js';
import {speedOverGround,trackVelocity,fromTrack,setVelocity,railContact} from './slide.js';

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
    startSpeed:speedOverGround(c),wheel:wheels.indexOf(part),rpm:c.rpm};
  c.gas=0;c.brake=1;c.boost=false;c.blocked=true;c.steer=0;
  fromTrack(c,...trackVelocity(c));
  c.pit.planned=c.pit.queue=false;c.pit.stage='';
  c.tow=c.turbulence=c.skid=c.shunt=c.side=c.latAcc=0;
}

// Run-out retains the post-impact direction. Subsequent contact can still
// change the disabled car's velocity; the incident point determines results.
export function runOut(c,dt){
 const r=c.retired,previous=r.elapsed;
 r.elapsed=Math.min(CUTSCENE,r.elapsed+dt);
 const old=speedOverGround(c),p=frame(c.s);
 const [vx,vy]=trackVelocity(c);
 const drag=7.1+.00165*old*old;
 const duration=Math.max(dt,CUTSCENE-previous);
 const v=Math.max(0,old-Math.max(drag,old/duration)*dt);
 const ratio=old>.00001?v/old:0;
 const mid=.5*(1+ratio);
 const s=Math.max(0,c.s+dt*mid*vx/Math.max(.23,1-p.k*c.x*Math.cos(p.bank)));
 const q=frame(s),turn=direction(p)-direction(q);
 const crossed=dt*mid*vy;
 const x=(vx*Math.cos(turn)-vy*Math.sin(turn))*ratio;
 const y=(vx*Math.sin(turn)+vy*Math.cos(turn))*ratio;
 const angle=c.yaw+c.rate*dt+turn;
 c.yaw=Math.atan2(Math.sin(angle),Math.cos(angle));
 c.rate*=Math.exp(-dt*(old>1?1.4:8));
 c.x+=crossed;c.s=s;
 fromTrack(c,x,y);
 const sign=Math.sign(c.x),edge=wallAt(s,sign)-1.19-1.56*Math.abs(Math.sin(c.yaw));
 if(Math.abs(c.x)>edge){
   c.x=sign*(edge-.006);
   const slope=(wallAt(s+.5,sign)-wallAt(s-.5,sign))/Math.max(.27,1-q.k*c.x*Math.cos(q.bank));
   const rest=railContact(c,sign,slope,2.12);
   if(rest){
     fromTrack(c,rest.along,rest.side);
     c.rate=rest.omega;
     if(c.v>v&&c.v>0)setVelocity(c,c.axial*v/c.v,c.lateral*v/c.v);
   }
 }
 if(!v||r.elapsed===CUTSCENE){setVelocity(c,0,0);c.rate=c.side=0}
 c.acc=(c.v-old)/dt;
 c.rpm=Math.round(r.rpm*Math.max(0,1-r.elapsed/.84)**2);
 for(const wheel of c.wheels){
   wheel.lastSpin=wheel.spin;
   wheel.spin+=(c.axial-c.rate*wheel.side*.82)*dt/(wheel.radius||.369);
 }
}
