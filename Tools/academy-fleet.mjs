// Drive all models through the same objectives. No profile or hardware I/O.
import {fileURLToPath} from 'node:url';
import {writeFileSync} from 'node:fs';
import assert from 'node:assert/strict';
import {vehicles} from '../Simulation/vehicles.js';
import './drive.mjs';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const results=[],errors=[],r=apex.race;
const frame=(actions=[],dt=0,input={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...input})));
for(const track of ['spa','sarthe','daytona']){
 for(const [vehicle,model] of Object.entries(vehicles)){
  const options={track,vehicle,wear:true,opponents:7,manual:true,weather:'overcast',tuning:{sim:true,shift:true}};
  apex.init({introVersion:1,mode:'practice',options});
  const wheel={wheelConnected:track==='sarthe',wheel:0};
  let ui=frame(['U','K'],0,wheel);
  const hasERS=!!model.manualERS&&model.category==='f1';
  assert.equal(ui.chapters.length,hasERS?10:9);
  assert.equal(ui.chapters.some(z=>z.id==='ers'),hasERS);
  for(const [ix,item] of ui.chapters.entries()){
    const id=item.id;
    let f=frame(['chapter:'+ix,'Enter'],0,wheel);
    const start=f.t;
    if(!f.drill.waiting||f.feedback||f.drill.id!==id||f.options.tuning.shift||f.options.manual||f.options.vehicle!==vehicle)throw Error('bad start '+id+' '+vehicle);
    let ok=false;
    for(let j=0;j<(id==='box'?540:82)&&!f.drill.done;j++){
       let actions=[],gas=0,brake=0,boost=false;
       if(id==='sight'&&!j)actions=['C'];
       if(id==='grip'&&!r.me.goal.step)brake=.78;
       if(id==='ers'){gas=1;boost=true}
       if(id==='aero'){if(!j)actions=['H'];gas=.94}
       if(id==='tow')gas=.87;
       if(id==='data'&&!j)actions=['H'];
       if(id==='radio'&&!j)actions=['T','3'];
       if(id==='damage'&&!j)actions=['T','6'];
       if(id==='weather'&&j<2)actions=['V'];
       if(id==='box'){gas=.68;if(!j)actions=['V','B']}
       f=frame(actions,id==='box'?.2:.1,{...wheel,gas,brake,boost});
    }
    ok=f.drill.done&&f.state==='paused'&&!f.summary&&!f.recordSet&&!f.feedback;
    const row={vehicle,track,id,ok,seconds:+(f.t-start).toFixed(2)};
    if(!ok){errors.push({...row,goal:r.me.goal,stage:r.me.pit.stage,sp:r.me.v});console.error(errors.at(-1))}
    results.push(row);
    ui=frame(['K'],0,wheel);
    if(ok)assert.ok(ui.chapters[ix].passed);
  }
  const home=frame(['home'],0,wheel);
  assert.equal(home.mode,'practice');
  assert.equal(home.options.weather,'overcast');
  assert.equal(home.options.opponents,7);
  assert.equal(home.options.vehicle,vehicle);
 }
 console.log(track,results.length,'tested,',errors.length,'unresolved');
}
writeFileSync('Checks/academy-fleet.json',JSON.stringify({results,errors},null,2));
assert.equal(errors.length,0);
console.log('All',results.length,'model/track/lesson combinations verified');
