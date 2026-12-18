// Replay a normal stop for each car at the same six speed bands as the driver aid.
// Compute once during authoring, never stall a live frame for a future pit simulation.
import {vehicles} from '../Simulation/vehicles.js';
import {useCircuit,circuits,LEN,circuit,pitExit,mod} from '../Simulation/track.js';
import {planForModel} from '../Simulation/sprint.js';
import {chassis,propulsion,dragForce} from '../Simulation/physics.js';
import {service,pitState,pitCommit,enterPit} from '../Simulation/pit.js';
import {writeFileSync} from 'node:fs';
import assert from 'node:assert/strict';
const result={};
for(const name of Object.keys(circuits)){
 useCircuit(name);
 for(const v of Object.values(vehicles)){
  const losses={};
  for(const band of [1,.954,.86,.71,.52,.34]){
   const {speeds}=planForModel(v,band);
   const c={...chassis('medium'),id:0,vehicle:v.key,s:pitCommit,x:0,v:speeds[pitCommit],pit:pitState('medium')};
   enterPit(c);
   let steps=0;
   while(c.pit.stage&&++steps<20000)service(c,1/120);
   assert.ok(steps<20000&&c.pit.count===1,'No stop at '+name);
   let main=0;
   for(let m=pitCommit;m<LEN+pitExit;m++)main+=1/speeds[mod(m)];
   let exit=0,speed=c.v;
   for(let i=pitExit;i<pitExit+200&&speed<speeds[mod(i)];i++){
     const force=Math.min(9*band,propulsion(v,speed,false)-dragForce(v,speed,0));
     speed=Math.sqrt(Math.max(4,speed*speed+2*force));
     exit+=Math.max(0,1/speed-1/speeds[mod(i)]);
   }
   const loss=steps/120+exit-main;
   assert.ok(Number.isFinite(loss),v.key);
   losses[band]=Math.round(Math.max(2.6,loss)*100)/100;
  }
  result[circuit.id+'/'+v.key]=losses;
 }
 console.log(circuit.id,result[circuit.id+'/ferrari'],result[circuit.id+'/499p']);
}
writeFileSync(new URL('../Simulation/pit-loss.json',import.meta.url),JSON.stringify(result,null,2));
