// Check the F1 battery at the DC bus against the measured rear-wheel work.
// No instrumentation is shipped in the player's controller.
import {racingPatch} from '../Simulation/formula.js';
import {prepare} from './corner-driver.mjs';
import {advanceVehicle} from '../Simulation/physics.js';
import {advanceCasing} from '../Simulation/ground.js';
import {frame} from '../Simulation/track.js';
import assert from 'node:assert/strict';
import {writeFileSync,mkdirSync} from 'node:fs';
const results=[],stats={};
const tick=1/120;
function check(label,fn){
 try{fn();results.push({label,ok:true})}
 catch(e){results.push({label,ok:false,why:e.message})}
}
function run(kmh,power,gas,brake,boost,sec,opts={}){
 const {c}=prepare({v:kmh,tuning:{shift:true,tc:opts.tc??true,abs:opts.abs??true}});
 c.power=power;c.rig.pedal=gas;c.rig.master=brake;
 let draw=0,regen=0,highest=0,low=1,high=0,tc=0,locked=0;
 for(let j=0;j<Math.round(sec/tick);j++){
   c.s=4666;c.x=c.yaw=0;c.v=kmh/3.6;
   advanceCasing(c,tick);
   advanceVehicle(c,{gas,brake,steer:0,boost,clutch:opts.clutch||0},tick,0,null,frame(c.s));
   const r=c.rig;
   draw+=r.drawKW*tick;regen+=r.regenKW*tick;highest=Math.max(highest,r.drawKW,r.regenKW);
   low=Math.min(low,c.power);high=Math.max(high,c.power);tc=Math.max(tc,r.tcMod);
   if(c.wheels[2].locked||c.wheels[3].locked)locked++;
 }
 return {draw,regen,highest,low,high,delta:4000*(c.power-power),end:c.power,tc,locked,active:c.boost,rear:c.rig.axleKW,disc:c.rig.disc[2]};
}
check('opening the clutch isolates the battery from wheel power',()=>{
 const d=stats.disconnected=run(188,.5,0,.8,false,1.5,{clutch:1});
 assert.equal(d.end,.5);assert.equal(d.regen,0);
});
check('sustained pedal is limited by battery state',()=>{
 const empty=stats.empty=run(220,0,1,0,true,2),full=stats.full=run(220,1,1,0,true,2);
 assert(empty.rear<394&&full.rear>670&&!empty.active&&full.active,'empty '+empty.rear+' / charged '+full.rear);
 assert(full.draw>620&&full.draw<=700.001&&Math.abs(full.delta+full.draw)<1e-6);
 const dry=stats.dry=run(220,.2,1,0,true,20);
 assert(dry.end<.005&&dry.draw<=800.001&&dry.rear<397&&!dry.active);
});
check('the automatic programme keeps a usable driver reserve',()=>{
 const normal=stats.base=run(218,1,1,0,false,42);
 assert(normal.draw>2400&&normal.end>=.14&&normal.end<.35&&!normal.active);
 const manual=stats.useReserve=run(218,normal.end,1,0,true,1);
 assert(manual.draw>300&&manual.end<normal.end);
});
check('rear brake blending depends on actual work, axle locks and free capacity',()=>{
 const fast=stats.fast=run(241,.04,0,.68,false,1),crawl=stats.crawl=run(22,.04,0,.68,false,1);
 const full=stats.fullBrake=run(241,1,0,.68,false,1),lock=stats.lock=run(85,.04,0,1,false,1,{abs:false});
 assert(fast.end>crawl.end+.018&&fast.regen<=350.001&&Math.abs(fast.delta-fast.regen)<1e-6);
 assert(full.regen===0&&full.disc>fast.disc&&lock.locked>80&&lock.regen<fast.regen*.14);
});
check('requested but cut torque cannot discharge a full motor load',()=>{
 const launch=stats.tcLaunch=run(69,.61,1,0,true,1);
 assert(launch.tc>.2&&launch.draw>1&&launch.draw<240,'unexpected launch '+launch.draw+' kJ');
});
check('brake work includes wheel inertia until the axle stops',()=>{
 const {c}=prepare({v:108,tuning:{tc:false,abs:false}});
 const t=c.wheels[2],before=c.v;
 t.rollSpeed=before;t.load=2.5;t.radius=.355;
 const brake=30,share=(100-c.rig.bias)*.005;
 racingPatch(c,t,0,2,0,brake,-.739,tick);
 const work=brake*share*(before+t.rollSpeed)*.5;
 assert(t.rollSpeed>0&&t.rollSpeed<before&&Math.abs(t.rotorWork-work)<.01,'rotor work omitted wheel deceleration');
 for(let i=0;i<40;i++)racingPatch(c,t,0,2,0,brake,-.739,tick);
 assert(t.locked&&t.rotorWork===0,'locked disc cannot continuously heat from road speed');
});
check('lap recharge bound survives battery use and resets only at crossing',()=>{
 const {c}=prepare({v:164});
 c.rig.energyLap=c.lapMark=0;c.rig.recoveredKJ=8499.91;c.power=.2;c.rig.master=.59;
 const step=()=>{c.s=4666;advanceCasing(c,tick);advanceVehicle(c,{gas:0,brake:.59,steer:0},tick,0,null,frame(c.s))};
 for(let j=0;j<25;j++)step();
 assert(Math.abs(c.power-.2-.09/4000)<.000001&&c.rig.recoveredKJ===8500);
 c.lapMark++;step();
 assert(c.rig.regenKW>50&&c.rig.recoveredKJ<3&&c.power>.2001);
});
check('DC bus and state-of-charge invariants',()=>{
 for(const a of Object.values(stats)){
   assert(a.low>=0&&a.high<=1&&a.highest<=350.001&&Math.abs(a.delta-a.regen+a.draw)<.001);
 }
});
console.table(results);
mkdirSync('Checks',{recursive:true});
writeFileSync('Checks/energy-230.json',JSON.stringify({stats,results},null,2)+'\n');
if(results.some(k=>!k.ok))process.exitCode=1;
