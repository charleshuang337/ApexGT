// Virtual level road, not a lap time: reuse the nearly flat centreline strip
// at Spa station 4666 m, preserving pitch, tyre, brake and gearbox state.
import {Race} from '../Simulation/race.js';
import {advanceVehicle} from '../Simulation/physics.js';
import {spec} from '../Simulation/vehicles.js';
import {frame} from '../Simulation/track.js';
import {equip} from './dynamics.mjs';
import {writeFileSync} from 'node:fs';
import assert from 'node:assert/strict';
const dt=1/120,station=4666;
const expected=[
 ['gt3rs',3.2,10.6],['918',2.6,7.3],['m5',3.3,10.8],['rs7',3.6,12.0],
 ['gt86',null,null],['s2000',null,null],['ferrari',null,null],['mustang',null,null],['499p',null,null]
];
const run=(vehicle,sim,tyre='medium')=>{
 const r=new Race('time',{vehicle,track:'spa',compound:tyre,manual:true,weather:'clear'});
 const c=r.me,v=spec(c);
 assert.ok(Math.abs(frame(station).grade)<.0002&&Math.abs(frame(station).k)<.0001);
 equip(c,v,{sim,abs:true,tc:true,shift:false,bias:58});c.s=station;
 const res={vehicle,model:sim?'sim':'classic'};
 const steps=(brake,limit)=>{
   for(let i=0;i<limit;i++){
     c.s=station;c.yaw=0;c.x=0;
     const prev=c.v;r.step({gas:brake?0:1,brake:brake?1:0,steer:0,boost:!brake});
     if(brake){if(c.v<=.1)return;continue}
     for(const k of [100,160,200,300])if(!res['t'+k]&&c.v>=k/3.6)
        res['t'+k]=+((i+(k/3.6-prev)/(c.v-prev))*dt).toFixed(3);
   }
 };
 r.state='running';r.count=0;
 steps(false,1920);res.v16=+(c.v*3.6).toFixed(2);
 if(process.argv.includes('--speed')&&sim&&expected.find(q=>q[0]===vehicle)[1]){
   const initial=r.time;let plateau=0;
   for(let j=0;j<7200;j++){
     c.s=station;c.yaw=0;c.x=0;
     r.step({gas:1,brake:0,steer:0,boost:true});
     plateau=Math.abs(c.acc)<.003&&!c.rig.cut?plateau+1:0;
     if(r.time-initial>18&&plateau>=120)break;
   }
   res.top=+(c.v*3.6).toFixed(1);res.terminalError=Math.round((res.top/v.max-1)*10000)/100;
 }
 // Start the brake measurement at a known speed with the throttle released.
 c.v=100/3.6;c.acc=0;c.distance=0;c.gas=0;
 if(c.rig){c.rig.ratio=v.gears.findIndex(n=>n>=100)+1;c.rig.pedal=0;c.rig.lockout=c.rig.cut=0}
 c.wheels.forEach(t=>t.kappa=0);
 steps(true,960);res.m100_0=+c.distance.toFixed(2);
 assert.ok(c.v<=.1&&res.m100_0>13&&res.m100_0<49&&res.t100<10);
 return res;
};
const data=expected.flatMap(([k])=>[run(k,true),run(k,false)]);
console.table(data);
writeFileSync(new URL('../Checks/dyno-'+(process.argv[2]||'150')+'.json',import.meta.url),JSON.stringify(data,null,2));
for(const [vehicle,a,b] of expected){
 if(a===null)continue;
 const line=data.find(t=>t.vehicle===vehicle&&t.model==='sim');
 assert.ok(Math.abs(line.t100-a)<.13,vehicle+' 100 km/h '+line.t100);
 if(line.top)assert.ok(Math.abs(line.terminalError)<2.5,vehicle+' top speed '+line.top);
 assert.ok(Math.abs(line.t200-b)<.23,vehicle+' 200 km/h '+line.t200);
}
console.log('Acceleration and braking checks passed for both driving models');
