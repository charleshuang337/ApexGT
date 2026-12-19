// Physical measurements are taken through the same 120 Hz solver as the HUD.
// A high-load patch has less friction per unit normal load, and no branch
// can add positive drive torque to the faster rear wheel via the diff.
import {fileURLToPath,pathToFileURL} from 'node:url';
import {resolve} from 'node:path';
import {writeFileSync} from 'node:fs';
import assert from 'node:assert/strict';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const old=process.argv.includes('--baseline');
const load=s=>import(pathToFileURL(resolve(old?'Intermediate/Stage220':'.',s)).href);
const {Race,STEP}=await load('Simulation/race.js');
const {spec}=await load('Simulation/vehicles.js');
const {advanceVehicle,tyres}=await load('Simulation/physics.js');
const {advanceCasing}=await load('Simulation/ground.js');
const {equip,tuneOptions}=await load('Tools/dynamics.mjs');
const {frame}=await load('Simulation/track.js');
const gates=[],stats={};
function test(label,run){
 try{run();gates.push({label,ok:true})}
 catch(e){gates.push({label,ok:false,error:e.message})}
}
const ok=(a,label)=>assert.ok(a,label);
const fixed=4666;
function bench({km=120,gear=2,gas=.4,brake=0,clutch=0,boost=false,sec=.8,x=0,setup={},rate=0,angle=0,water=0}={}){
 const r=new Race('time',{track:'spa',manual:true,vehicle:'ferrari',compound:'soft',wear:false});
 const c=r.me,m=spec(c);equip(c,m,tuneOptions({sim:true,shift:true,tc:false,abs:false,...setup}));
 c.rig.ratio=c.gear=gear;c.rpm=c.rig.rpm=km/m.gears[gear-1]*m.redline;c.v=km/3.6;
 c.rig.pedal=brake?0:gas;c.rig.master=brake;
 c.wheels.forEach(w=>w.temp=tyres.soft.opt);c.water=water;
 const data=[];
 for(let i=0;i<Math.round(120*sec);++i){
   c.v=km/3.6;c.x=x;c.s=fixed;c.lateral=c.yaw=0;c.rate=rate;c.angle=angle;
   advanceCasing(c,STEP);
   advanceVehicle(c,{gas,brake,steer:0,clutch,boost},STEP,angle,null,frame(fixed));
   data.push({ax:c.acc,slip:Math.max(...c.wheels.slice(2).map(w=>w.kappa)),tc:c.rig.tcMod,
    rev:c.rig.rpm,power:c.power,wl:c.wheels[2].spin,wr:c.wheels[3].spin,
    drive:c.rig.axleNm,left:c.rig.leftNm,right:c.rig.rightNm,pkw:c.rig.axleKW});
 }
 return {...data.at(-1),data,c};
}
test('short shifting reduces part-throttle drive at a fixed road speed',()=>{
 const series=[1,2,3].map(gear=>bench({km:83,gas:.39,gear}).ax);
 stats.shortShift=series;ok(series[0]>series[1]*1.08&&series[1]>series[2]*1.06,'gears '+series.join(' / '));
});
test('rotational inertia prevents instantaneous wheel-speed changes',()=>{
 const b=bench({gas:.3,km:125});
 const before=b.c.wheels[2].spin;
 const c=b.c;
 advanceCasing(c,STEP);
 const prev=c.rig.pedal;c.rig.pedal=0;
 advanceVehicle(c,{gas:0,brake:0,steer:0,clutch:1},STEP,0,null,frame(c.s));
 ok(prev>.28&&c.wheels[2].spin>before&&c.wheels[2].kappa>0,'driven wheel came abruptly to rest');
});
test('a driver-opened clutch decouples the engine on overrun',()=>{
 const inGear=bench({km:130,gear:3,gas:0}),open=bench({km:130,gear:3,gas:0,clutch:1});
 stats.overrun=[inGear.ax,open.ax];
 ok(open.ax>inGear.ax+.55,'engine braking still reaches the road through an open clutch');
});
test('steady output reflects hybrid power and road speed',()=>{
 const base=bench({km:222,gear:5,gas:1}),boosted=bench({km:222,gear:5,gas:1,boost:true});
 const high=bench({km:340,gear:8,gas:1,boost:true});
 stats.power=[base.pkw,boosted.pkw,high.pkw];
 ok(boosted.ax>base.ax+.6&&boosted.power<base.power,'deployment does not reach the rear wheels');
 ok(boosted.pkw>=575&&boosted.pkw<=750&&high.pkw<boosted.pkw*.9,'nonphysical sustained power');
});
test('rear axle has a passive locking response on split grip',()=>{
 const left=bench({gas:.73,km:104,sec:.47,x:-7.22,setup:{diffDrive:70}});
 const right=bench({gas:.73,km:104,sec:.47,x:7.22,setup:{diffDrive:70}});
 const open=bench({gas:.73,km:104,sec:.47,x:-7.22,setup:{diffDrive:0}});
 const summary=x=>[x.wl-x.wr,x.drive,x.left,x.right,x.ax,x.c.wheels[2].surface,x.c.wheels[3].surface];
 stats.split=[left,right,open].map(summary);
 ok(left.c.wheels[2].surface!=='track'&&left.c.wheels[3].surface==='track','setup must straddle asphalt and runoff');
 ok(left.wl>left.wr&&right.wr>right.wl,'wrong corner spins');
 ok(left.right>left.left+15&&right.left>right.right+15,'no opposing friction torque');
 ok(Math.abs(open.left-open.right)<.05&&Math.abs(open.wl-open.wr)>Math.abs(left.wl-left.wr),'open diff cannot spin freely');
 for(const b of [left,right,open])for(const d of b.data)ok(Math.abs(d.left+d.right-d.drive)<.001&&Math.min(d.left,d.right)>-1e-6,'axle adds or reverses torque');
});
test('on coast a closed differential resists speed difference',()=>{
 const scenarios=[0,70].map(diffCoast=>bench({km:132,gear:3,gas:0,brake:0,rate:.68,setup:{diffCoast}}));
 stats.coast=scenarios.map(q=>[q.left,q.right,q.wl-q.wr]);
 ok(scenarios[1].left<scenarios[1].right-1&&Math.abs(scenarios[0].left-scenarios[0].right)<.1,'coasting lock or direction');
});
test('load transfer: the loaded tyre gains force and loses efficiency',()=>{
 const s=bench({km:210,gear:5,gas:.5,angle:.045,rate:.44});
 const [a,b]=s.c.wheels;
 stats.mu=[a.load,b.load,a.mu,b.mu];
 ok(a.load>b.load&&a.mu<b.mu&&a.load*a.mu>b.load*b.mu,'load sensitivity reversed or lost');
});
test('rear locking does not steer a straight car',()=>{
 const a=bench({km:134,gear:3,gas:.6,setup:{diffDrive:85}});
 ok(Math.abs(a.c.rate)<1e-8&&Math.abs(a.c.lateral)<1e-8&&Math.abs(a.wl-a.wr)<1e-7,'unbalanced wheel torque');
});
test('a fixed pedal does not create extra brake pressure at high speed',()=>{
 const front=km=>bench({km,gear:km<170?3:7,brake:.19,gas:0,sec:.26}).c.wheels[0];
 const light=front(110),fast=front(270);
 stats.brake=[light.fx,fast.fx];
 ok(Math.abs(fast.fx-light.fx)<.085&&Math.abs(fast.fx)>1.1,'same pressure, very different force '+stats.brake);
});
test('brake bias, ABS and cold wet tires affect locking',()=>{
 const locked=bench({km:137,gear:3,gas:0,brake:1,water:.89,sec:.9}),abs=bench({km:137,gear:3,gas:0,brake:1,water:.89,sec:.9,setup:{abs:true}});
 stats.lock=[locked.c.wheels.map(w=>w.kappa),abs.c.wheels.map(w=>w.kappa)];
 ok(locked.c.wheels.some(w=>w.locked)&&abs.c.wheels.every(w=>!w.locked)&&abs.c.rig.absMod>.1,'brake lock not distinguished');
});
console.log(JSON.stringify(stats,(_,v)=>typeof v==='number'?+v.toFixed(3):v));
for(const g of gates)console.log(g.ok?'PASS':'FAIL',g.label,g.error||'');
writeFileSync('Checks/axle-'+(old?'220':'230')+'.json',JSON.stringify({stats,gates},null,2));
if(gates.some(t=>!t.ok))process.exitCode=1;
