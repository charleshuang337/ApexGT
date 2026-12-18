// Simple thermal model for a damaged radiator circuit. A bare nose cone
// does not by itself imply a leak. Values are simulation controls in °C.
import {clamp,frame,point,wallAt} from './track.js';
export const COOL_SECONDS=4.2;
export const coolingJob=c=>!!(c.mechanical?.leak>.08);
export const coolingSystem=()=>({temp:86,leak:0,reduction:0,stress:0,notice:0});

export function fracture(c,part,impact,side){
 if(impact<7.4||!c.damageEnabled)return;
 const speed=c.v;
 const seed=Math.round(11*c.s+91*impact+c.id*349)&65535;
 // The event stays in track coordinates. Its age and birth state rewind
 // with the car, including when the wheels or body are no longer visible.
 if(!c.shatter||c.shatter.age>.23||impact>c.shatter.impact)
   c.shatter={part,impact,speed,side,seed,s:c.s,x:c.x,yaw:c.yaw,age:0};
 const m=c.mechanical;
 if(!m)return;
 const overload=part==='body'?(impact-10.5)/23:part==='rear'?(impact-13)/17:
      c.damage.nose>.19?(impact-22)/38:0;
 if(overload>.08)m.leak=clamp(m.leak+overload);
}
export function thermalStep(c,dt){
 if(c.shatter&&(c.shatter.age+=dt)>3.2)c.shatter=null;
 const m=c.mechanical;
 if(!m||!c.damageEnabled||c.retired||m.failed)return;
 const drive=c.pit.stage?0:clamp(c.gas);
 const air=clamp(c.v*.017),wash=clamp(c.rain||0);
 const heating=drive*(17+3*(c.boost?1:0));
 const obstruction=m.leak*(14+51*drive);
 const stable=87+heating+obstruction+2*clamp(c.turbulence||0)-4*air-5*wash;
 const rate=(c.pit.stage?.115:.045+.024*air+.018*wash);
 m.temp+=(stable-m.temp)*dt*rate;
 m.reduction=.52*clamp((m.temp-110)/28);
 if(m.temp>=132)m.stress=clamp(m.stress+dt*(.09+.013*(m.temp-132)));
 else m.stress=Math.max(0,m.stress-dt*(m.temp<121?.18:.032));
 if(m.stress>=1)m.failed=true;
 if(m.notice===2&&m.temp<105)m.notice=1;
}
export function fixCooling(c){
 const m=c.mechanical;
 if(!m||m.failed)return;
 m.temp=Math.min(96,m.temp);
 m.leak=m.reduction=m.stress=m.notice=0;
}

// Reconstruct each free piece from impact state. No display-frame integration
// or client randomness: viewing the same simulation tick twice is identical.
export function scatter(q){
 const age=q.age,shards=[],strong=clamp((q.impact-6)/27);
 let seed=q.seed|0;
 const random=()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296);
 const front=q.part==='front',end=front?2.33:q.part==='rear'?-1.98:0;
 const count=6+Math.round(strong*8);
 const g=9.81;
 for(let k=0;k<count;k++){
   const side=q.side||((k&1)?-1:1);
   const lateral=(.13+random()*.74)*side;
   const spread=side*(random()*2.8+.56)*(1.+strong);
   const speed=q.speed*(.53+.38*random());
   const height=front?.22+.14*random():end<0?.82+.19*random():.43;
   const vertical=1.76+random()*(1.43+strong*2.);
   const first=Math.sqrt(vertical*vertical+2*g*height);
   const landing=(first+vertical)/g;
   const rebound=first*(.22+random()*.19);
   const after=Math.max(0,age-landing),second=2*rebound/g;
   const h=age<landing?height+age*(vertical-.5*g*age):
       after<second?after*(rebound-.5*g*after):Math.max(0,(after-second)*(.29*rebound-.5*g*(after-second)));
   const airborne=Math.min(age,landing),slide=after/(1.+1.45*after);
   const movement=airborne/(1+.28*airborne)+.42*slide;
   const dist=end+speed*movement;
   const s=q.s+Math.cos(q.yaw)*dist-Math.sin(q.yaw)*lateral;
   const raw=q.x+lateral*Math.cos(q.yaw)+Math.sin(q.yaw)*dist+spread*movement;
   const edge=wallAt(s,Math.sign(raw)||1)-.17;
   const x=clamp(raw,-edge,edge);
   const rest=clamp((after-second+.02)/.25),location=point(s,x,.028+h);
   const road=frame(s),spin=(2*random()-1)*30*movement;
   const yaw=Math.atan2(road.dx,-road.dz)+spin+q.yaw;
   const pitch=Math.atan(road.grade)+(1-rest)*Math.sin(spin*3.1)*1.2;
   const roll=road.bank+(1-rest)*(spin+random());
   const size=(k===0?17+strong*12:3.4+random()*(7+strong*7))*clamp((3.2-age)/.36);
   shards.push([-100*location[2],100*location[0],100*location[1],yaw,pitch,roll,size,
     size*(.25+random()*.42),k%4,(random()-.5)*.56]);
 }
 return shards;
}
