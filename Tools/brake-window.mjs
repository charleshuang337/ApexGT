// Compare an explicitly prescribed pedal schedule across builds. This is a
// calibration case. Brembo's reference is a simulation, not an on-car sensor.
import {run} from './grip-bench.mjs';
import assert from 'node:assert/strict';
import {writeFileSync,mkdirSync} from 'node:fs';
const baseline=process.argv.includes('--baseline');
const threshold=86/3.6;
function trial(setup,hold=false,start=68){
 let prior=null,gate=null,max=0,abs=0;
 const trace=[];
 run(start,246,285,(c,time)=>{
    if(!gate){
      const status={time,s:c.s-start,v:c.v,max:-c.acc/9.81};
      max=Math.max(max,status.max);abs=Math.max(abs,c.rig.absMod);
      if(c.v<=threshold){
        const portion=(prior.v-threshold)/(prior.v-c.v);
        const read=k=>prior[k]+portion*(status[k]-prior[k]);
        gate={time:read('time'),distance:read('s'),max};
      }
      prior=status;
      if(trace.length===0||time-trace.at(-1)[0]>.049)trace.push([time,c.s-start,c.v*3.6,-c.acc/9.81,c.rig.frontG+c.rig.rearG,c.rig.absMod]);
    }
    return {gas:0,brake:hold?1:Math.min(1,.12+.88*(c.v*3.6/285)**2.35)};
 },setup);
 return {gate,trace,abs,startKmh:285,endKmh:86};
}
const stats={tapered:trial({}),full:trial({},true),lock:trial({abs:false},true)};
for(const [key,q] of Object.entries(stats))console.log(key,q.gate,'peak ABS',q.abs);
if(!baseline){
 const a=stats.tapered.gate;
 assert(a&&Math.abs(a.time-3.32)<.23&&Math.abs(a.distance-145)<9&&Math.abs(a.max-3.6)<.45);
 assert(stats.full.gate.distance<a.distance&&stats.full.abs>.15&&stats.lock.abs===0);
}
mkdirSync('Checks',{recursive:true});
writeFileSync('Checks/brake-window-'+(baseline?'220':'230')+'.json',JSON.stringify(stats,(_,v)=>typeof v==='number'?+v.toFixed(4):v,2)+'\n');
