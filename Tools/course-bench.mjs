// Endurance and limit cases for the manual steering model. This test driver
// uses the same controller axes as a player. No lane-following code in the car.
import {lap} from './corner-driver.mjs';
import {vehicles} from '../Simulation/vehicles.js';
import {writeFileSync,mkdirSync} from 'node:fs';
import assert from 'node:assert/strict';
const all=process.argv.includes('--matrix');
const noAids={tc:false,abs:false};
const base={"low":1.88,"air":0.0069,"margin":1.002,"stop":0.84,"line":0.6,"progressive":true,"tuning":{"tc":false,"abs":false},"pickup":2.35,"minimum":0.35,"ramp":0.018,"exit":0.54,"pressure":0.425};
const conditions=[['clear','soft',1],['overcast','medium',.97],['drizzle','inter',.90],['rain','wet',.77]];
const tracks=['spa','sarthe','daytona'];
const models=Object.keys(vehicles).filter(k=>vehicles[k].category==='f1');
function testLap(vehicle,track,weather,compound,grip,aids,caution,counterDelay=0,minimum=.48){
 const options={...base,vehicle,track,weather,compound,grip,wear:true,caution,counterDelay,
    pressure:base.pressure*grip,minimum:caution?base.minimum*grip:minimum,exit:caution?base.exit:.39,ramp:base.ramp*grip,
    brakeMap:.000094*grip,tuning:aids?{tc:true,abs:true}:noAids};
 const q=lap(options);
 return {vehicle,track,weather,compound,aids,caution,counterDelay,minimum:options.minimum,ok:q.complete&&!q.off,off:q.off,blocked:q.blocked,retired:q.retired,time:q.lap||null,
    peak:q.peak,metres:q.metres,maxSideslip:q.maxBeta,maxX:q.maxX,maxG:q.maxG,temp:q.hot,
    peakTC:Math.max(...q.traces.map(r=>r[14])),peakABS:Math.max(...q.traces.map(r=>r[15]))};
}
const matrix=[],controls=[],reaction=[];
for(const [t,c] of [[0,0],[1,3]]){
 const hurry=testLap('ferrari',tracks[t],...conditions[c],false,false);
 const smooth=testLap('ferrari',tracks[t],...conditions[c],false,true);
 controls.push(hurry,smooth);
 console.log('No TC/ABS',tracks[t],hurry.weather,'aggressive pickup',hurry.maxSideslip.toFixed(2),'degrees at most, stop',hurry.retired?'retired':hurry.blocked?'blocked':hurry.off,'settle first',smooth.maxSideslip.toFixed(2),'degrees, time',smooth.time);
 // The original v2.3--2.5 check conflated crossing peak lateral grip with
 // leaving the circuit. Keep that input and publish the old outcome. Check
 // the excursion separately with identical throttle policy and late steering,
 // and with the prompt pilot asking for more power at the same exit.
 const lost=q=>!q.ok&&(q.retired||q.blocked||q.off>250)&&q.maxSideslip>7;
 const delayed=testLap('ferrari',tracks[t],...conditions[c],false,false,.25);
 const earlier=testLap('ferrari',tracks[t],...conditions[c],false,false,.20);
 const morePower=testLap('ferrari',tracks[t],...conditions[c],false,false,0,.52);
 reaction.push({track:tracks[t],legacyExitLost:lost(hurry),hurry,earlier,delayed,morePower,smooth});
 assert.ok(hurry.maxSideslip>7&&hurry.maxSideslip>smooth.maxSideslip*2,'hasty application must lose lateral grip');
 assert.ok(lost(delayed)&&delayed.maxSideslip>70&&lost(earlier)&&lost(morePower),'delayed recovery and larger throttle must still exceed the limit');
 if(t===0)assert.ok(hurry.ok&&hurry.maxSideslip<13,'prompt feedback can catch the Spa slide');
 else assert.ok(lost(hurry),'prompt feedback is insufficient on the wet exit');
 console.log('reaction: old excursion',lost(hurry),'0.20s',earlier.off,'0.25s',delayed.off,'larger throttle',morePower.off);
 assert.ok(smooth.ok&&smooth.maxSideslip<7,'patient exit should stay on track');
}
for(const [i,vehicle] of (all?models:['ferrari']).entries()){
 for(const track of tracks)for(const conditionsNow of conditions)for(const aids of [false,true]){
    const q=testLap(vehicle,track,...conditionsNow,aids,true);
    if(!q.ok||q.maxSideslip>7)console.error('unstable',q);
    matrix.push(q);
 }
 console.log(vehicle, matrix.filter(m=>m.vehicle===vehicle&&m.ok).length,'clean laps');
}
mkdirSync('Checks',{recursive:true});
const rounded=(_,n)=>typeof n==='number'?Math.round(n*1e4)/1e4:n;
writeFileSync('Checks/formula-'+(all?'matrix':'fleet')+'-230.json',JSON.stringify({controls,reaction,matrix},rounded,2)+'\n');
assert.ok(matrix.every(q=>q.ok&&q.peak>285&&q.peak<350&&q.maxX<6&&q.maxSideslip<7&&q.maxG<6.6&&q.temp<137));
assert.ok(matrix.every(q=>q.aids||!q.peakTC&&!q.peakABS));
for(const v of (all?models:['ferrari']))for(const venue of tracks)for(const aids of [false,true]){
 const [dry,cloud,drizzle,rain]=matrix.filter(k=>k.vehicle===v&&k.track===venue&&k.aids===aids);
 assert.ok(dry.time<drizzle.time&&cloud.time<drizzle.time&&drizzle.time<rain.time,'weather pace '+JSON.stringify([v,venue,aids,dry.time,cloud.time,drizzle.time,rain.time]));
}
console.log('All',matrix.length,'full laps finished. Dry and wet reaction-time controls exercised both recovery and loss of grip.');
