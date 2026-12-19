// Close arrivals at the same pit mouth. Physical speed should change from
// braking, even while the normal through-lane clearance is not yet open.
import {Race, STEP} from '../Simulation/race.js';
import {vehicleFrame,circuit,LEN,mod,frame} from '../Simulation/track.js';
import {pitCommit,pitEntry,pitLimit,enterPit,laneMetres} from '../Simulation/pit.js';
import {writeFileSync,mkdirSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';
process.chdir(fileURLToPath(new URL('..',import.meta.url)));
const tag=process.argv[2]||'check';
assert(/^[a-z0-9_-]+$/i.test(tag));
const report=[],bad=[];
const idle={steer:0,gas:0,brake:0};
const step=(r)=>r.step(idle);
const round=n=>+n.toFixed(3);
function gates(track,v1,v2,diff,side=1){
 const r=new Race('race',{track,vehicle:'ferrari',opponents:1,laps:3,manual:true,wear:false,damage:true});
 const [c,o]=r.cars;
 r.state='running';r.time=55;r.count=0;
 Object.assign(c,{s:pitCommit-.1,v:v1,x:-side*circuit.side*2.9,aim:0});c.pit.planned=true;
 Object.assign(o,{s:pitCommit+diff,v:v2,x:side*circuit.side*2.9,aim:0});
 enterPit(o,r.time-diff/v2);
 let loss=0,clearance=100,near=100,low=100,overspeed=0,pause=0,merged=0,first=null,stopped=false,maxMove=0;
 const trace=[];
 for(let n=0;n<120*75;n++){
   const v=[c.v,o.v],p=[vehicleFrame(c),vehicleFrame(o)];
   step(r);
   const next=[vehicleFrame(c),vehicleFrame(o)];
   const d=Math.hypot(next[0].x-next[1].x,next[0].z-next[1].z);
   const meanX=next[0].dx+next[1].dx,meanZ=next[0].dz+next[1].dz,k=Math.hypot(meanX,meanZ);
   const dx=next[0].x-next[1].x,dz=next[0].z-next[1].z;
   const along=Math.abs((dx*meanX+dz*meanZ)/k),lateral=Math.abs((dx*meanZ-dz*meanX)/k);
   if(merged&&n-merged>900)break;
   for(const [i,car] of r.cars.entries()){
     const station=mod(car.s+1000)-1000;
     if(v[i]>12&&!['box','in'].includes(car.pit.stage))loss=Math.max(loss,(v[i]-car.v)*3.6);
     if(station>=circuit.limitStart+2&&station<circuit.limitEnd)overspeed=Math.max(overspeed,car.v-pitLimit);
     if(n<42)low=Math.min(low,car.v);
     if(car.pit.queue)pause++;
     if(car.v<.01&&v[i]>10)stopped=true;
     if(n<235)maxMove=Math.max(maxMove,Math.hypot(next[i].x-p[i].x,next[i].z-p[i].z));
   }
   if(n===0)first=round(c.v*3.6);
   if(r.cars.every(v=>v.pit.stage==='approach')&&!merged)merged=n;
   if(!merged||n-merged<12){
     clearance=Math.min(clearance,d);
     near=Math.min(near,Math.max(along/5.5,lateral/2.08));
   }
   if(n%12===0&&n<=600)trace.push([n,c.s-pitCommit,o.s-pitCommit,c.v,o.v,c.x,o.x,along,lateral,d].map(round));
   if(r.cars.every(v=>v.pit.count>0))break;
 }
 const key=track+'-'+[v1,v2,diff,side].join('-');
 const ok=!!merged&&!stopped&&loss<1.65&&low>5&&overspeed<.25&&near>.99&&maxMove<1.4;
 const result={key,ok,first,merged,stopped,loss:round(loss),minimum:round(low),overspeed:round(overspeed),near:round(near),clearance:round(clearance),maxMove:round(maxMove),pause};
 if(!ok)bad.push(key);
 console.log(key,ok?'PASS':'FAIL',merged,first,round(loss),round(near),round(overspeed),round(maxMove));
 report.push({...result,trace});
}
for(const track of ['spa','sarthe','daytona']){
 for(const [v1,v2,d] of [[52,45,2],[45,45,.6],[33,43,.6],[42,39,5],[38,38,8],[62,61,8.5],[34,22,10]])for(const side of [1,-1])gates(track,v1,v2,d,side);
}
mkdirSync('Checks/Incidents',{recursive:true});
writeFileSync('Checks/Incidents/paired-entry-'+tag+'.json',JSON.stringify(report)+'\n');
console.log(report.length,'gate tests',bad.length,'failures');
if(bad.length)process.exitCode=1;
