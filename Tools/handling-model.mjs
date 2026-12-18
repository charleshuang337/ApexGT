// Repeated constant conditions on a known flat segment. These tests
// exercise the live mass-normalized force model and 120 Hz integrator.
import {Race} from '../Simulation/race.js';
import {spec,vehicles} from '../Simulation/vehicles.js';
import {frontEfficiency,advanceVehicle,tyres} from '../Simulation/physics.js';
import {frame} from '../Simulation/track.js';
import {equip,tuneOptions} from './dynamics.mjs';
import {wheelHubs} from '../Simulation/ground.js';
import {writeFileSync,mkdirSync} from 'node:fs';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
mkdirSync('Checks',{recursive:true});
const dt=1/120,S=4666;
function car(tuning={},vehicle='ferrari',speed=58,weather='clear',compound='medium'){
 const r=new Race('time',{track:'spa',manual:true,vehicle,weather,compound,laps:5});
 r.state='running';r.count=0;r.time=61;
 const c=r.me,m=spec(c);
 equip(c,m,tuneOptions({sim:true,...tuning}));
 c.s=S;c.v=speed;c.rpm=9500;
 c.wheels.forEach((t,i)=>{t.radius=wheelHubs(m)[i][2]});
 c.rig.ratio=Math.max(1,1+m.gears.findIndex(k=>k>speed*3.6));
 return r;
}
const report={};
const pass=(r,input={},steady=false)=>{
 const c=r.me,model=spec(c),speed=c.v;
 c.s=S;c.x=0;c.yaw=0;
 advanceVehicle(c,{gas:0,brake:0,steer:0,...input},dt,null,r.climate,frame(S));
 if(steady)c.v=speed;
 return c;
};
const cfg=tuneOptions({sim:true,trim:9,balance:-99,spring:.1,frontP:777,rearP:-777});
assert.deepEqual([cfg.trim,cfg.balance,cfg.spring,cfg.frontP,cfg.rearP],[4,-3,0,20,-20]);
for(const key of Object.keys(vehicles)){
 const r=car({},key),c=r.me,points=wheelHubs(spec(c));
 const bench=pass(r,{gas:.4});
 const span=points[0][0]-points[2][0];assert.ok(Math.abs(c.rig.span-span)<.0001,key+' axle span');
 for(let j=0;j<96;j++){
    pass(r,{gas:j<45?.32:0,brake:j<45?0:.62,steer:Math.sin(j*.073)*.08});
    for(const t of c.wheels){
      assert.ok(Number.isFinite(t.pressure)&&t.pressure>=90&&t.pressure<=410,key+' pressure');
      assert.ok(t.load>0&&t.load<44&&Math.abs(t.travel)<80&&Number.isFinite(t.core),key+' contact');
    }
    assert.ok(c.rig.frontG>=0&&c.rig.rearG>=0&&Math.abs(c.rig.roll)<3.25);
 }
}
report.cars=Object.keys(vehicles).length;
function packageTest(tuning,wing=0,dirty=0,tow=0){
 const r=car(tuning,'ferrari',81),c=r.me;c.damage.front=wing;c.turbulence=dirty;c.tow=tow;
 for(let k=0;k<72;k++)pass(r,{gas:0},true);
 return {drag:+(-c.acc).toFixed(3),front:+c.rig.frontG.toFixed(3),rear:+c.rig.rearG.toFixed(3)};
}
const high=packageTest({trim:4}),low=packageTest({trim:-4}),zero=packageTest({}),lost=packageTest({},1),
   dirty=packageTest({},0,.87),tow=packageTest({},0,0,.88),neutral=packageTest({balance:3});
assert.ok(high.front>zero.front&&zero.front>low.front&&high.drag>zero.drag&&zero.drag>low.drag,'trim trade-off');
assert.ok(lost.front<zero.front*.43&&dirty.front<zero.front&&dirty.rear<zero.rear&&tow.drag<zero.drag,'damage/wake');
assert.ok(neutral.front>zero.front&&neutral.rear<zero.rear,'balance');
report.aero={high,zero,low,lost,dirty,tow,neutral};
function lateral(value){
 const r=car({spring:value},'gt3rs',41),c=r.me;
 let highest=0,start=0,drift=0,compression=0;
 for(let j=0;j<148;j++){
  pass(r,{gas:.44,steer:j<73?.066:0},true);
  if(j===17)start=Math.abs(c.rig.roll);
  highest=Math.max(highest,Math.abs(c.rig.roll));
  compression=Math.max(compression,Math.abs(c.wheels[0].travel-c.wheels[1].travel));
  if(j===147)drift=Math.abs(c.rig.roll);
 }
 return {highest,start,drift,compression};
}
const hard=lateral(2),soft=lateral(-2);
assert.ok(soft.highest>hard.highest+.012&&soft.compression>hard.compression&&soft.drift<soft.highest*.6,JSON.stringify({hard,soft}));
report.roll={hard,soft};
const machine=car(),t=machine.me.wheels[0];
pass(machine,{gas:.7});const cold=t.pressure;
for(let j=0;j<2100;j++)pass(machine,{brake:.38,steer:.035*Math.sin(j*.042)},true);
// A sustained brake application can heat the inner liner above the tread.
assert.ok(t.pressure>cold+2&&machine.me.rig.disc[0]>800&&t.core>t.temp&&t.wear>0);
const cooled=car();
for(let j=0;j<2100;j++)pass(cooled,{brake:0,gas:.35,steer:.035*Math.sin(j*.042)},true);
assert.ok(t.core>cooled.me.wheels[0].core+2&&t.pressure>cooled.me.wheels[0].pressure);
const fresh=machine.me.wheels[1];fresh.flat=true;for(let j=0;j<65;j++)pass(machine,{gas:.2},true);
assert.ok(fresh.pressure<4&&t.pressure>120);
report.heat={initial:cold,settled:t.pressure,tread:t.temp,core:t.core,punctured:fresh.pressure};
const nominal=pass(car()).wheels[0],under=pass(car({frontP:-20})).wheels[0],over=pass(car({frontP:20})).wheels[0];
assert.ok(nominal.mu>under.mu&&nominal.mu>over.mu&&under.pressure<nominal.pressure&&over.pressure>nominal.pressure);
report.pressure=[under,nominal,over].map(t=>[+t.pressure.toFixed(2),+t.mu.toFixed(4)]);
console.log(JSON.stringify(report));
writeFileSync('Checks/handling-model.json',JSON.stringify(report,null,2));
