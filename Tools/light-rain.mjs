// Compare the three tyre families using identical car, position, fuel and brake inputs.
import assert from 'node:assert/strict';
import {writeFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import {Race} from '../Simulation/race.js';
import {skyLabel} from '../Simulation/conditions.js';
import {paceBand,tyres,waterGrip} from '../Simulation/physics.js';
import {strategyTyre} from '../Simulation/pit.js';
import {planForModel} from '../Simulation/sprint.js';
import {starPlan} from '../Simulation/optimal.js';
import {useCircuit,LEN} from '../Simulation/track.js';
import {vehicles} from '../Simulation/vehicles.js';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const report=[];
for(const track of ['spa','sarthe','daytona']){
 useCircuit(track);
 const start={weather:'drizzle',track,manual:false,laps:3,opponents:11};
 const r=new Race('race',start);
 assert.equal(r.options.weather,'drizzle');
 assert.equal(skyLabel(r.climate),'小雨');
 assert.equal(r.climate.dynamic,false);assert.ok(r.climate.line>.28&&r.climate.line<.42);
 assert.ok(r.cars.every(c=>c.compound==='inter'));
 const info={track,water:r.climate.mean,rain:r.climate.rain,braking:{},allPlans:0};
 for(const compound of ['soft','medium','inter','wet']){
    const run=new Race('time',{...start,compound}),car=run.me;
    assert.equal(strategyTyre(car,run.climate,48,3*LEN),'inter');
    run.state='running';run.count=0;
    Object.assign(car,{v:60,s:track==='spa'?1441:track==='sarthe'?2667:2552,x:0,aim:0,yaw:0});
    for(const wheel of car.wheels)wheel.temp=tyres[compound].opt;
    for(let k=0;k<1200&&car.v>20;k++)run.step({brake:1,gas:0,steer:0});
    assert.ok(car.v<=20&&car.distance>10);
    info.braking[compound]=+car.distance.toFixed(2);
    if(compound!=='inter')for(const v of [5,35,75,92])assert.ok(waterGrip(compound,run.climate.mean,v)*tyres[compound].peak<waterGrip('inter',run.climate.mean,v));
 }
 for(const c of ['wet','soft','medium'])assert.ok(info.braking.inter<info.braking[c],JSON.stringify(info));
 for(const model of Object.values(vehicles)){
    const times=['clear','drizzle','rain'].map(kind=>[starPlan(model,kind).duration,planForModel(model,kind).time]);
    for(let j=0;j<2;j++)assert.ok(times[0][j]<times[1][j]&&times[1][j]<times[2][j],JSON.stringify({track,id:model.key,times}));
    if(model.key==='ferrari')info.references=times;
    info.allPlans++;
 }
 const demo=new Race('demo',{...start,compound:'soft'});
 assert.equal(demo.me.compound,'inter');
 assert.ok(paceBand(demo.me)<1);
 report.push(info);console.log(JSON.stringify(info));
}
writeFileSync('Checks/light-rain.json',JSON.stringify(report,null,2));
