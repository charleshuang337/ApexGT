// A held physical axis must not pin the steering animation once the pit
// controller owns the car. Test both directions without a connected device.
import {Race,STEP} from '../Simulation/race.js';
import {enterPit,service,stall,pitCommit,stallOffset,pitStopView} from '../Simulation/pit.js';
import {advanceCasing} from '../Simulation/ground.js';
import {vehicleFrame,LEN,pitOffset} from '../Simulation/track.js';
import {spec} from '../Simulation/vehicles.js';
import {equip,tuneOptions} from './dynamics.mjs';
import {fileURLToPath} from 'node:url';
import fs from 'node:fs';
import assert from 'node:assert/strict';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const rows=[];
for(const track of ['spa','sarthe','daytona'])for(const direct of [true,false])for(const entryAngle of [-1,1]){
 const race=new Race('race',{track,vehicle:'ferrari',manual:true,laps:4,opponents:0});
 const c=race.me;
 const at=LEN+({spa:-350,sarthe:-563,daytona:-348})[track];
 Object.assign(c,{s:direct?at:pitCommit,x:direct?pitOffset(at-LEN):0,v:19,angle:.135*entryAngle,handwheel:entryAngle,yaw:0});
 equip(c,spec(c),tuneOptions({sim:true}));
 c.pit.planned=!direct;
 enterPit(c,48,direct);
 let max=0,min=0,osc=0,frames=0,park=0,spin=0,out=0,wrong=0,motion=0;
 let prev=c.handwheel,first=null,last=null;
 let reached=false,prevWork,maximumStep=0,cornerStep=0,arrivalFrames=0;
 for(let j=0;j<32000&&c.pit.stage;j++){
    const phase=c.pit.stage;advanceCasing(c,STEP);service(c,STEP,[c]);
    const yaw=vehicleFrame(c);
    if(phase==='in'||phase==='approach'){
       const {work}=pitStopView(c)||{};
       if(prevWork!==undefined&&work+c.pit.delay<-.49&&work+c.pit.delay>-2.4)cornerStep=Math.max(cornerStep,work-prevWork);
       if(prevWork!==undefined&&work+c.pit.delay>-.49){
          maximumStep=Math.max(maximumStep,work-prevWork);
          arrivalFrames++;
       }
       prevWork=work;
    }
    assert(Number.isFinite(c.handwheel+c.angle+c.v+c.x+yaw.dx));
    if(j===48)first=c.handwheel;
    osc=Math.max(osc,Math.abs(c.handwheel-prev));prev=c.handwheel;
    if(phase==='box'||c.pit.stage==='box'||c.pit.stage==='waiting'){
       assert(Math.abs(c.handwheel)<.01&&Math.abs(c.angle)<.002,'steering frozen at the box '+track+' / '+c.handwheel);park++;
    }
    if(c.pit.stage==='in'){
       max=Math.max(max,c.handwheel);min=Math.min(min,c.handwheel);
       if(Math.abs(c.handwheel)>.05&&Math.sign(c.angle)!==Math.sign(c.handwheel))wrong++;
    }
    if(c.pit.stage==='out')out=Math.max(out,Math.abs(c.handwheel));
    if(j>48&&Math.abs(c.handwheel)>.05)motion++;
    if(c.pit.stage==='exit')spin=Math.max(spin,Math.abs(c.handwheel));
    if(!c.pit.stage)reached=true;
    last=c.handwheel;frames++;
 }
 console.log(track,direct,entryAngle,frames,[first,max,min,out,osc,spin,last].map(v=>v?.toFixed(3)),park,motion);
 assert(reached&&park>250&&Math.abs(last)<.02&&Math.abs(first-entryAngle)>.1);
 assert(max>.12&&min<-.12&&out>.16&&motion>100&&wrong===0,'steering must countersteer into the stall and move on release');
 assert(osc<.15,'steering jump '+osc);
 assert(arrivalFrames>50&&maximumStep<STEP*2.12,'work clock skipped on parking '+[track,maximumStep,arrivalFrames]);
 assert(cornerStep>0&&cornerStep<STEP*1.1,'arrival must follow braking '+[track,cornerStep]);
 rows.push({reached,wrong,cornerStep,maximumStep,arrivalFrames,track,direct,entryAngle,frames,first,max,min,out,osc,spin,last,park,motion});
}
fs.mkdirSync('Checks',{recursive:true});
fs.writeFileSync('Checks/pit-steering-250.json',JSON.stringify(rows,null,2)+'\n');
