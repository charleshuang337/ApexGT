import {fileURLToPath} from 'node:url';
import {Race} from '../Simulation/race.js';
import {actuate} from './wing.mjs';
import {spec,vehicles} from '../Simulation/vehicles.js';
import {equip,tuneOptions} from './dynamics.mjs';
import assert from 'node:assert/strict';
const tests=[];
function zone(s,{wet=false,track='spa',vehicle='ferrari',assist=false,angle=0,braking=false}={}){
 const r=new Race('time',{vehicle,track,weather:wet?'rain':'clear'});
 const c=r.me;equip(c,spec(c),tuneOptions({sim:!assist}));
 c.v=71;c.s=s;c.angle=angle;c.gas=1;
 for(let i=0;i<42;i++)actuate(c,spec(c),1/120,{gas:1,brake:0});
 if(braking)for(let i=0;i<17;i++)actuate(c,spec(c),1/120,{gas:0,brake:.2});
 return c.aero||0;
}
for(const [id,active] of [[94,true],[232,false],[340,false],[405,true],[785,true],[866,false],[975,false],[1113,false],
  [1305,true],[1425,true],[1878,true],[2330,false],[2704,false],[3421,false],[3640,false],[4100,false],[5400,true],[6250,true],[6392,true],[6902,true]]){
 const ok=active?zone(id)>.99:zone(id)<.01;
 if(!ok)tests.push([id,active]);
}
for(const settings of [{wet:true},{vehicle:'prema'},{angle:.035},{braking:true}]){
 assert.equal(zone(1665,settings),0,JSON.stringify(settings));
}
assert.equal(zone(2665,{assist:true}),1,'classic replay zones');
for(const [track,x] of [['sarthe',2731],['daytona',1895]])assert.equal(zone(x,{track}),1);
for(const m of Object.values(vehicles).filter(t=>t.category==='f1'))assert.equal(zone(1665,{vehicle:m.key}),1);
assert.deepEqual(tests,[],'unmatched straight sections '+JSON.stringify(tests));
console.log('Spa: five straight sections, closed through the esses, matching release for legacy demos and other tracks.');
