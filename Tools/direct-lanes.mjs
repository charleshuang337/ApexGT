// Audit positions, headings and contacts over a moving, full steering pass.
// There is no booking in this script except for the explicit control group.
import {fileURLToPath} from 'node:url';
import {writeFileSync} from 'node:fs';
import assert from 'node:assert/strict';
import {Race} from '../Simulation/race.js';
import {useCircuit,LEN,circuit,vehicleFrame,frame,pitFrame} from '../Simulation/track.js';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const results=[];
const rect=(v,w)=>Math.atan2(Math.sin(v-w),Math.cos(v-w));
const pose=c=>{
 const p=vehicleFrame(c);
 return [p.x,p.y,p.z,Math.atan2(p.dx,-p.dz)+c.yaw];
};
for(const [track,gate,target,pace] of [['spa',-351,5.6,18],['sarthe',-647,7.5,45],['daytona',-373,-8.66,59]]){
 useCircuit(track);
 const trials=[];
 for(const vehicle of ['ferrari','499p','gt3rs']){
  for(const delta of [-.7,0,.72]){
   const race=new Race('time',{track,manual:true,vehicle,wear:false,laps:3});
   const c=race.me;
   race.state='running';race.count=0;race.time=77;
   Object.assign(c,{s:LEN+gate,x:target+delta,aim:target+delta,v:pace});
   const p=frame(gate),q=pitFrame(gate);c.yaw=Math.atan2(p.dx*q.dz-p.dz*q.dx,p.dx*q.dx+p.dz*q.dz);
   let old=pose(c),dmax=0,aMax=0,radius=0;
   for(let k=0;k<800&&c.s<LEN+gate+(track==='spa'?22:58);k++){
      race.step({gas:.23,brake:0,steer:0});
      const v=pose(c);
      assert.ok(c.pit.stage==='entry'&&c.pit.unscheduled&&!c.blocked&&!c.retired&&c.damage.body===0,JSON.stringify({track,vehicle,delta,x:c.x}));
      const d=Math.hypot(...v.slice(0,3).map((p,j)=>p-old[j]));
      const yaw=Math.abs(rect(v[3],old[3]))*180/Math.PI;
      const factor=d/Math.max(.01,c.v/120);
      if(yaw>aMax)radius=+(c.s-LEN).toFixed(3);
      dmax=Math.max(dmax,factor);aMax=Math.max(aMax,yaw);old=v;
   }
   trials.push({vehicle,delta,dmax:+dmax.toFixed(3),aMax:+aMax.toFixed(3),radius});
  }
 }
 const assists=[];
 for(const vehicle of ['ferrari','499p','gt3rs']){
  const start=track==='spa'?-401:track==='sarthe'?-755:-508;
  let success=null;
  for(const speed of [pace*.68,pace*.45,pace*.9])for(const offset of [0,1.5,2.8,3.9]){
    if(success)continue;
    const r=new Race('time',{track,manual:false,vehicle,wear:false,laps:3});
    const c=r.me;
    r.state='running';r.count=0;r.time=60;
    Object.assign(c,{s:LEN+start,x:offset*circuit.side,aim:offset*circuit.side,v:speed});
    for(let i=0;i<2500&&c.s<LEN+gate+32&&!c.pit.stage;i++){
      const steer=c.aim*circuit.side<Math.abs(target)+.35?circuit.side:0;
      r.step({gas:.22,brake:0,steer});
    }
    if(c.pit.unscheduled&&!r.lastHit)success={vehicle,offset,speed,gate:+(c.s-LEN).toFixed(1)};
  }
  assists.push(success);
 }
 const info={track,passes:trials.length,assists,travelRatio:Math.max(...trials.map(t=>t.dmax)),highestYaw:Math.max(...trials.map(t=>t.aMax)),worst:trials.sort((a,b)=>b.aMax-a.aMax)[0]};
 results.push(info);console.log(JSON.stringify(info));
}
writeFileSync('Checks/service-lanes.json',JSON.stringify(results,null,2));
assert.ok(results.every(r=>r.assists.every(Boolean)&&r.travelRatio<1.13&&r.highestYaw<3.5));
