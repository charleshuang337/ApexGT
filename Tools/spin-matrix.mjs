// High-angle cases, signed velocity & recovery. The reference populations
// use the actual catalogue, circuit corridors and four tyre contacts.
import {Race,STEP,drive} from '../Simulation/race.js';
import {spec,vehicles} from '../Simulation/vehicles.js';
import {tuneOptions,equip} from './dynamics.mjs';
import {frame,wallAt} from '../Simulation/track.js';
import {speedOverGround,axial} from '../Simulation/slide.js';
import {mkdirSync,writeFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const d=Math.PI/180,tests=[],bad=[];
for(const [track,station] of [['spa',1510],['sarthe',2528],['daytona',1192]]){
 const field=new Race('practice',{track,wear:true,damage:true});
 for(const vehicle of Object.keys(vehicles))for(const sim of [false,true])for(const rain of [false,true]){
  for(const [beta,rot] of [[-76,-2.1],[36,1.55],[12,.7]]){
    field.reset('practice',{vehicle,track,weather:rain?'rain':'clear',manual:true,compound:'soft',wear:true,damage:false});
    const c=field.me,m=spec(c);
    field.state='running';field.time=41;field.count=0;
    const q=tuneOptions({sim,shift:true,tc:false,abs:false});
    field.options.tuning=q;equip(c,m,q);
    const v=Math.min(67,m.max/3.7);
    Object.assign(c,{s:station,v:v*Math.cos(beta*d),lateral:-v*Math.sin(beta*d),yaw:beta*d,rate:rot,gear:4,rpm:8000});
    (c.rig||c.box).ratio=Math.min(4,m.gears.length);
    let before=v,worstFree=0,worstGain=0,worstContact=0,collision=0,min=v,reverse=0,inside=Infinity;
    for(let i=0;i<285;i++){
      const old=c.contact;
      field.step({gas:0,brake:0,steer:0,wheel:true,handwheel:0});
      const now=speedOverGround(c),edge=wallAt(c.s,Math.sign(c.x)||1);
      assert(Number.isFinite(now+c.rate+c.yaw+c.x+c.s+c.v+c.power)&&c.wheels.every(w=>Number.isFinite(w.spin+w.temp+w.wear+w.mu+w.slip+w.usage+w.water)),[track,vehicle,sim,rain,i].join('/'));
      const margin=edge-Math.abs(c.x);
      inside=Math.min(inside,margin);
      if(c.contact>old||margin<=1.23+1.56*Math.abs(Math.sin(c.yaw)))collision++;
      const delta=3.6*(before-now);
      if(collision)worstContact=Math.max(worstContact,delta);
      else worstFree=Math.max(worstFree,delta);
      worstGain=Math.max(worstGain,-delta);
      if(axial(c)<0)reverse++;
      min=Math.min(min,now);
      if(before>12&&now<.1)bad.push({track,vehicle,sim,rain,beta,i,reason:'sudden stop',before,now});
      before=now;
    }
    const row={track,vehicle,sim,rain,beta,worstFree,worstContact,worstGain,collision,reverse,min,inside};
    if(worstFree>3.8||inside<1.08||worstGain>1.45||c.retired)bad.push(row);
    tests.push(row);
  }
 }
}
mkdirSync('Checks',{recursive:true});
const stats={total:tests.length,backwards:tests.filter(r=>r.reverse).length,withContact:tests.filter(r=>r.collision).length};
for(const k of ['worstFree','worstContact','worstGain'])stats[k]=Math.max(...tests.map(t=>t[k]));
stats.margin=Math.min(...tests.map(t=>t.inside));
const pack={stats,bad,tests};
writeFileSync('Checks/spin-matrix-260.json',JSON.stringify(pack,(_,x)=>typeof x==='number'?+x.toFixed(5):x,2)+'\n');
console.log(stats,'unexpected',bad.length,bad.slice(0,3));
assert.equal(tests.length,37*2*2*3*3);
assert.equal(bad.length,0,'unexpected momentum or boundary error');
