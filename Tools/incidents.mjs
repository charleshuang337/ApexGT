// Diagnostic recorder. No teleporting after the initial setup. At 120 Hz,
// keep the velocity normal to the body separate from its longitudinal speed.
import {Race,STEP,drive} from '../Simulation/race.js';
import {wallAt,frame,point} from '../Simulation/track.js';
import {spec} from '../Simulation/vehicles.js';
import {equip,tuneOptions} from './dynamics.mjs';
import {writeFileSync,mkdirSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const label=process.argv[2]||'v250';
if(!/^[A-Za-z0-9_-]+$/.test(label))throw Error('invalid report name');
const round=v=>Number(v.toFixed(5));
const output='Checks/Incidents/'+label;
mkdirSync(output,{recursive:true});
const runs=[];
function run(label,{sim=false,weather='clear',vehicle='ferrari',s=1440,x=0,kmh=235,beta=0,yaw=beta,rate=0,
  duration=3,damage=true,steer=t=>0,gas=t=>0,brake=t=>0,setup=null,wheel=true,trace=true,opponents=0}={}){
 const r=new Race(opponents?'race':'practice',{weather,track:'spa',vehicle,opponents,wear:true,damage,manual:true,compound:'soft'});
 const c=r.me,m=spec(c);
 const tuning=tuneOptions({shift:true,sim});
 r.options.tuning=tuning;
 equip(c,m,tuning);
 r.state='running';r.count=0;r.time=30;r.lapStart=0;
 const pace=kmh/3.6,angle=beta*Math.PI/180;
 const vx=pace*Math.cos(angle);
 Object.assign(c,{s,x,v:vx,lateral:-pace*Math.sin(angle),yaw:yaw*Math.PI/180,rate,gear:drive(vx,m).gear});
 const gear=c.rig||c.box;
 if(gear){gear.ratio=Number(c.gear)||1;gear.rpm=c.rpm=10600}
 for(const t of c.wheels)t.temp=88;
 if(setup)setup(c,r);
 let last=null,peakYaw=0,peakBeta=0,loss=0,turn=0,heavy=0,contact=null,biggest,arrest=0,distance=0,zero=null;
 const rows=[];
 function record(i){
    const u=c.axial??c.v,v=c.lateral;
    const total=Math.hypot(u,v),ground=c.groundSpeed??total;
    const p=point(c.s,c.x),f=frame(c.s),outer=wallAt(c.s,Math.sign(c.x)||1);
    const slip=Math.atan2(v,u)*180/Math.PI;
    const angle=c.yaw*180/Math.PI;
    const e={i,t:i*STEP,s:c.s,x:c.x,kmh:c.v*3.6,axial:u,lat:v,road:ground*3.6,beta:slip,angle,rate:c.rate,
      front:c.wheels[0].slip,rear:c.wheels[2].slip,turn:c.angle,avail:outer-Math.abs(c.x),impact:r.impact,blocked:+c.blocked,off:+c.off,
      surface:c.wheels[0].surface,state:r.state,grip:c.wheels[2].mu,contact:c.contact,curvature:f.k,slide:+!!c.slide,armed:+!!c.pit.stage};
    peakYaw=Math.max(peakYaw,Math.abs(angle));peakBeta=Math.max(peakBeta,Math.abs(slip));turn=Math.max(turn,Math.abs(c.rate));
    if(last){
       distance+=Math.hypot(...p.map((y,j)=>y-last.p[j]));
       if(Math.abs(slip)>13&&ground>9)heavy+=STEP;
       const d=last.e.road-e.road;
       if(d>loss){loss=d;biggest={n:i,x:c.x,at:c.s,before:last.e.road,after:e.road,yaw:angle,beta:slip}}
       if((c.contact>last.e.contact||c.blocked||r.impact>last.e.impact)&&contact==null)contact=i;
       if(ground<.05&&zero===null)zero=i;
       if(e.road<6&&last.e.road>22)arrest++;
    }
    if(trace)rows.push(e);
    last={p,e};
 }
 record(0);
 for(let i=0;i<Math.round(duration/STEP)&&r.state==='running';i++){
    const t=i*STEP,axis=steer(t,c);
    r.step({steer:axis,gas:gas(t,c),brake:brake(t,c),wheel,handwheel:axis*Math.PI,boost:false});
    record(i+1);
 }
 const result={label,peakYaw,peakBeta,peakRate:turn,over13:heavy,loss,contact,zero,arrest,distance,end:last.e.road,yaw:last.e.angle,last:last.e,biggest};
 if(trace){
   writeFileSync(output+'/'+label+'.csv',[Object.keys(rows[0]).join(','),...rows.map(r=>Object.values(r).map(v=>typeof v==='number'?round(v):v).join(','))].join('\n')+'\n');
   runs.push(result);
 }
 return result;
}
for(const sim of [false,true]){
 const id=sim?'sim':'classic';
 for(const [name,a] of [
  ['relaxed',{s:1470,kmh:230,steer:t=>t<.23?.42:0,duration:2}],
  ['snap',{kmh:245,steer:t=>t<.22?.65:t<.60?-.76:0,duration:1.5}],
  ['yaw',{beta:35,rate:1.85,duration:.98}],
  ['sideways',{beta:76,rate:2.1,duration:.36}],
  ['outer',{s:1640,kmh:231,x:9.3,yaw:0,duration:.31}],
  ['gravel',{s:223,kmh:236,x:-18,yaw:0,duration:.28}],
  ['brush',{kmh:268,x:10.19,yaw:5,duration:1.5}],
  ['angled',{kmh:226,x:9.33,yaw:31,duration:.84}],
  ['spinwall',{kmh:248,x:9.05,beta:52,yaw:55,rate:1.27,duration:.45}],
  ['t1',{s:138,kmh:248,gas:t=>.5,duration:3}],
  ['tail',{opponents:1,kmh:225,setup:(c,r)=>Object.assign(r.cars[1],{s:c.s+6,x:0,v:7}),duration:.6}]
 ])run(id+'-'+name,{sim,...a});
}
for(const r of runs)console.log(r.label,...[r.peakYaw,r.peakBeta,r.over13,r.loss,r.contact??-1,r.zero??-1,r.end,r.distance].map(v=>+v.toFixed(2)));
writeFileSync(output+'/report.json',JSON.stringify(runs,(_,v)=>typeof v==='number'?round(v):v,2)+'\n');
