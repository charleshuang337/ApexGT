// Check the start procedure with each selectable car on each circuit.
// Drive from the real start to the first timing crossing (short) or pit
// exit (standard). Also check mapping of the old single-lap profile.
import './drive.mjs';
import {vehicles} from '../Simulation/vehicles.js';
import {LEN} from '../Simulation/track.js';
import {writeFileSync,mkdirSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';
process.chdir(fileURLToPath(new URL('..',import.meta.url)));
const results=[],r=apex.race;
const screen=(actions=[])=>JSON.parse(apexFrame(JSON.stringify({actions})));
const idle={brake:0,gas:0,steer:0};
for(const track of ['spa','sarthe','daytona']){
 for(const vehicle of Object.keys(vehicles))for(const full of [false,true]){
   const weather=full?'rain':'clear',compound=full?'wet':'soft';
   const profile={mode:full?'qualifying':'time',introVersion:1,options:{vehicle,track,opponents:0,level:'normal',weather,compound,manual:false,tuning:{sim:full},qualFormat:full?'full':'short'}};
   apex.init(profile,true);
   let f=screen(['W','start']);
   assert.equal(f.state,'ready');assert.equal(f.mode,'qualifying');assert.equal(f.cars[0].vehicle,vehicle);
   f=screen(['prepare','modes','choose:qualifying','start']);
   assert.equal(f.state,'countdown');assert.equal(f.qual.round,1);assert.equal(f.qual.count,4);
   assert.equal(f.qual.short,!full);assert(f.qual.minutes[0]===(full?18:track==='sarthe'?9:6));
   assert.equal(new Set(r.cars.map(c=>c.number)).size,4);
   const c=r.me,start=c.s,cap=120*(full?92:32);
   let i=0;
   while(i++<cap&&(r.state==='countdown'||(full?c.pit.stage:c.q.phase==='out'))){
     r.step(r.state==='running'&&!c.pit.stage?{...r.robot(c,apex.step),steer:0}:idle);
   }
   f=screen(['Tab']);
   assert.equal(f.state,'running');assert.equal(f.qual.rows.length,4);
   assert.equal(c.q.phase,full?'out':'hot');assert.equal(c.q.best,0);
   assert(!c.pit.stage&&!c.retired&&c.v>0&&c.s>start&&c.s>=0&&c.s<(full?LEN:LEN+2),[vehicle,track,full,c.s]);
   assert(f.qual.rows.every(c=>!c.best&&c.number));
   assert(c.compound===compound);
   results.push({track,vehicle,weather,full,steps:i,time:+r.time.toFixed(3),station:+c.s.toFixed(3),kmh:+(c.v*3.6).toFixed(2),phase:c.q.phase});
 }
 console.log(track,results.length,'starts');
}
assert.equal(results.length,222);
mkdirSync('Checks',{recursive:true});
writeFileSync('Checks/qualifying-fleet-260.json',JSON.stringify(results,null,2)+'\n');
console.log('Verified',results.length,'real starts,',results.reduce((a,c)=>a+c.steps,0),'simulation steps');
