// Staggered rows, all with a pit request. Measure physical positions from
// the same curved lane and stop trajectory that the renderer consumes.
import {Race,STEP} from '../Simulation/race.js';
import {vehicleFrame,circuit,LEN,mod} from '../Simulation/track.js';
import {pitCommit,enterPit,approachPit,service,pitLimit} from '../Simulation/pit.js';
import {writeFileSync,mkdirSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';
process.chdir(fileURLToPath(new URL('..',import.meta.url)));
const tag=process.argv[2]||'check';
assert(/^[a-z0-9_-]+$/i.test(tag));
const report=[];
function row(track,n,width,speed,interval,stagger){
 const r=new Race('race',{track,vehicle:'ferrari',opponents:n-1,laps:6,manual:true,weather:'clear',wear:false,damage:true});
 const cars=r.cars;
 const key=[track,n,width,speed,interval,stagger].join('_');
 const record={key,loss:0,proximity:12,gap:10,worst:null,overspeed:0,exited:0,stopped:0,steps:0};
 const when=[];
 for(const [i,c] of cars.entries()){
  const col=i%width;
  c.s=pitCommit+.02;c.v=speed+stagger*col;c.x=(.5*(width-1)-col)*3.52*circuit.side;c.aim=c.x;
  c.pit.planned=true;
  when.push(Math.round(120*(Math.floor(i/width)*interval+col*.026)));
 }
 for(let frame=0;frame<120*122;frame++){
   const active=[];
   for(const [i,c] of cars.entries()){
     if(frame<when[i]||c.finish)continue;
     const before=c.v;
     if(frame===when[i]){
        if(!approachPit(c,cars,frame*STEP))throw Error('missed gate');
     }else service(c,STEP,cars);
     const pos=mod(c.s+1000)-1000;
     if(pos>=circuit.limitStart+.8&&pos<circuit.limitEnd)record.overspeed=Math.max(record.overspeed,c.v-pitLimit);
     if(!c.pit.stage){c.finish=frame;record.exited++}
     if(before>10&&c.v<.1)record.stopped++;
     if(before>10&&(before-c.v)*3.6>record.loss){
       record.loss=(before-c.v)*3.6;record.change=[frame,c.id,c.pit.stage,before,c.v,pos];
     }
     if(frame%3===0&&c.pit.stage==='entry')active.push({c,f:vehicleFrame(c)});
   }
   record.steps=frame;
   for(let a=0;a<active.length;a++)for(let b=a+1;b<active.length;b++){
      const {c:i,f:p}=active[a],{c:j,f:q}=active[b];
      const xx=p.dx+q.dx,zz=p.dz+q.dz,m=Math.hypot(xx,zz),dx=p.x-q.x,dz=p.z-q.z;
      const across=Math.abs(dx*zz-dz*xx)/m,along=Math.abs(dx*xx+dz*zz)/m;
      const ratio=Math.max(along/5.5,across/2.08);
      record.gap=Math.min(record.gap,Math.hypot(dx,dz));
      if(ratio<record.proximity){
        record.proximity=ratio;record.worst=[frame,i.id,j.id,along,across,i.s-pitCommit,j.s-pitCommit,i.v,j.v,i.x,j.x,i.pit.ticket,j.pit.ticket];
      }
   }
   if(record.exited===cars.length)break;
 }
 record.ok=record.exited===n&&record.stopped===0&&record.proximity>.99&&record.overspeed<.25&&record.loss<1.65;
 report.push(record);
 console.log(key,record.ok?'PASS':'FAIL',record.exited,...[record.loss,record.proximity,record.overspeed].map(t=>+t.toFixed(3)));
}
for(const track of ['spa','sarthe','daytona']){
 for(const [n,width,v,spacing,stagger] of [[12,1,39,.68,0],[8,2,42,1.43,1],[6,2,39,.95,-3.2],[4,2,30,1.5,7],[3,3,42,1,0],[6,2,62,1,0]])row(track,n,width,v,spacing,stagger);
 const r=new Race('race',{vehicle:'ferrari',opponents:0,laps:3,manual:true,track});
 const c=r.me;
 c.pit.planned=true;c.s=pitCommit+.03;c.v=58;c.axial=19;c.lateral=54.8;c.rate=1;c.yaw=1.15;
 assert(!approachPit(c,[c],290)&&c.v===58&&c.axial===19,'booking rescued a spin');
}
mkdirSync('Checks/Incidents',{recursive:true});
writeFileSync('Checks/Incidents/multiple-entry-'+tag+'.json',JSON.stringify(report,(_,v)=>typeof v==='number'?+v.toFixed(4):v,2)+'\n');
const bad=report.filter(r=>!r.ok);
console.log(report.length,'pit sequences',bad.length,'failures');
if(bad.length)process.exitCode=1;
