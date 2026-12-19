// Compare wiper/radar ETAs with the complete 15-lane water grid, without
// advancing a car in the UI. A deterministic moving field displaces water.
import {Race} from '../Simulation/race.js';
import {advanceClimate} from '../Simulation/conditions.js';
import {mod,LEN} from '../Simulation/track.js';
import {offset} from '../Simulation/sprint.js';
import {radarView} from '../Simulation/radar.js';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
import {mkdirSync,writeFileSync} from 'node:fs';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const results=[];
const round=v=>+v.toFixed(4);
for(const track of ['spa','sarthe','daytona'])for(const pattern of ['shower','front','clearing'])for(const seconds of [90,300,720]){
 const r=new Race('practice',{track,weather:'dynamic',pattern,laps:4,minutes:5}),c=r.climate;
 r.sessionTime=c.duration=seconds;
 const field=Array.from({length:seconds===300?12:seconds===90?1:5},(_,i)=>({s:i*103,x:0,compound:'medium',pit:{stage:''},v:34+i*3}));
 const start=radarView(r);
 const unmodified=c.grid.slice();
 for(let n=0;n<50;n++)assert.deepEqual(radarView(r),start);
 assert.deepEqual(unmodified,c.grid);
 const samples=[],actual={};
 for(let step=1;step<=seconds*4;step++){
   const t=r.time=step*.25;
   const last=c.rain,old=c.line;
   for(const [i,car] of field.entries()){
     car.s+=car.v*.25;
     car.x=offset[Math.floor(mod(car.s))]+1.4*Math.sin(car.s*.007+2*i);
     car.compound=c.line>.56?'wet':c.line>.19?'inter':'medium';
   }
   advanceClimate(c,t,field,offset);
   for(const [key,a,b,u,d] of [['on',last,c.rain,.015,1],['off',last,c.rain,.015,-1],['heavy',last,c.rain,.68,1],['damp',old,c.line,.12,1],['deep',old,c.line,.55,1],['dry',old,c.line,.085,-1]]){
     if(d*(a-u)<0&&d*(b-u)>=0&&!actual[key])actual[key]=t;
   }
   if(step%16===0)samples.push([t,radarView(r)]);
 }
 const max={sky:0,road:0,start:0};let observed=0;
 for(const [t,q] of [[0,start],...samples]){
   for(const key of ['on','off','heavy','damp','deep','dry']){
     if(q[key]<0)continue;
     assert(actual[key]!==undefined,key+' false event in '+[track,pattern,seconds,t,q[key]]);
     const err=Math.abs(t+q[key]-actual[key]);
     if(['on','off','heavy'].includes(key))max.sky=Math.max(max.sky,err);
     else if(t===0)max.start=Math.max(max.start,err);
     else if(q[key]<=120){max.road=Math.max(max.road,err);observed++}
   }
 }
 results.push({track,pattern,seconds,vehicles:field.length,actual,max,observed});
 console.log(track,pattern,seconds,...Object.values(max).map(round),actual.on||0,actual.damp||0,actual.off||0,actual.dry||0);
}
mkdirSync('Checks',{recursive:true});
writeFileSync('Checks/radar-window-250.json',JSON.stringify(results,(_,v)=>typeof v==='number'?round(v):v,2));
assert(results.length===27);
for(const r of results){
 assert(r.max.sky<.26);
 assert(r.max.road<7.5,'surface exceeds seven and a half seconds within two minutes '+JSON.stringify(r));
 assert(r.observed>0);
}
console.log('Verified 27 timing scenarios');
