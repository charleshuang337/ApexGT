// Use --baseline to exercise the sealed v2.2 solver without recompiling it.
// The constant-speed rig constrains forward speed, position and track heading,
// but the two dynamic states (body sideslip and yaw rate) are always free.
import {writeFileSync,mkdirSync} from 'node:fs';
import {fileURLToPath,pathToFileURL} from 'node:url';
import assert from 'node:assert/strict';
import {resolve} from 'node:path';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const old=process.argv.includes('--baseline');
const mod=f=>import(pathToFileURL(resolve(old?'Intermediate/Stage220':'.',f)).href);
const {Race,STEP}=await mod('Simulation/race.js');
const {advanceVehicle,tyres}=await mod('Simulation/physics.js');
const {spec}=await mod('Simulation/vehicles.js');
const {advanceCasing}=await mod('Simulation/ground.js');
const {frame}=await mod('Simulation/track.js');
const {equip,tuneOptions,patch}=await mod('Tools/dynamics.mjs');
const deg=180/Math.PI,gravity=9.81;
const round=v=>Math.round(v*1e4)/1e4;
const fixed=4666;
function seed(V=220,setup={},opt={}){
 const r=new Race('time',{vehicle:'ferrari',track:'spa',manual:false,wear:false,weather:'clear',compound:'soft',...opt});
 r.time=35;r.state='running';r.count=0;
 const c=r.me,m=spec(c);equip(c,m,tuneOptions({sim:true,...setup}));
 const gear=Math.max(1,m.gears.findIndex(g=>g>V)+1);
 Object.assign(c,{s:fixed,x:0,aim:0,v:V/3.6,gear,rpm:Math.max(m.idle,m.redline*V/m.gears[gear-1])});
 c.rig.rpm=c.rpm;c.rig.ratio=gear;
 for(const t of c.wheels)t.temp=tyres[c.compound].opt;
 advanceCasing(c,STEP);
 return r;
}
export function steady(V,angle,gas,setup={},p={}){
 const r=seed(V,setup,p),c=r.me;
 c.rig.pedal=gas;
 c.damage.front=p.wing||0;c.turbulence=p.dirty||0;c.aero=p.open||0;
 const history=[];
 let maxG=0,maxBeta=0,maxRate=0,spin=false,loadFront=0,loadRear=0,balance=0,holdG=0,frontUse=0,rearUse=0;
 for(let j=0;j<480;j++){
   // Half a second to apply the input, 2.5 s hold, half a second
   // to release it, then a further half-second for the response.
   const steer=angle/deg*Math.max(0,Math.min(j/60,1,(420-j)/60));
   c.s=fixed;c.x=c.yaw=0;c.v=V/3.6;
   advanceCasing(c,STEP);
   advanceVehicle(c,{gas,brake:0,steer:0,boost:false},STEP,steer,r.climate,frame(fixed));
   const g=c.latAcc/gravity,beta=Math.atan2(c.lateral,c.v)*deg;
   maxG=Math.max(maxG,Math.abs(g));maxBeta=Math.max(maxBeta,Math.abs(beta));maxRate=Math.max(maxRate,Math.abs(c.rate));
   if(j%6===0||j===479)history.push([j*STEP,g,beta,c.rate,c.acc,c.rig.frontG,c.rig.rearG].map(round));
   if(j===359){
      holdG=g;loadFront=c.rig.frontG;loadRear=c.rig.rearG;balance=loadFront/(loadFront+loadRear);
      frontUse=.5*(c.wheels[0].usage+c.wheels[1].usage);rearUse=.5*(c.wheels[2].usage+c.wheels[3].usage);
   }
   if(Math.abs(beta)>24||Math.abs(c.rate)>2.2){spin=true;break}
 }
 return {V,angle,gas,spin,maxG,holdG,maxBeta,maxRate,balance,loadFront,loadRear,frontUse,rearUse,residual:c.rate,after:c.latAcc/gravity,history};
}
export function contact(steer,force=2,brake=false,options={}){
 const r=seed(108,{abs:false,tc:false,...options}),c=r.me,m=spec(c);
 const t=c.wheels[2];c.rig.pedal=1;c.rig.rpm=9300;
 let a,b;
 const demand=brake?force/((100-c.rig.bias)*.005):0;
 for(let i=0;i<240;i++){
   [a,b]=patch(c,t,m,steer/deg,8,brake?0:2*force,.5,demand,1,-.739,STEP);
 }
 return {steer,command:brake?-force:force,fx:a,fy:b,slip:t.kappa,usage:t.usage,budget:8};
}
function point(c,r){
 return [r.time-35,c.s,c.v*3.6,c.x,c.yaw*deg,c.latAcc/gravity,Math.atan2(c.lateral,c.v)*deg,c.rig.frontG,c.rig.rearG,c.rig.tcMod,c.rig.ratio,c.aero||0,c.wheelSlip].map(round);
}
// The following entries are track runs with no repositioning or speed
// overrides after release. Same entry conditions across builds.
export function run(s,end,V,input,setup={},settings={}){
 const r=seed(V,setup,settings),c=r.me;
 c.s=s;c.x=c.aim=settings.x||0;c.damage.front=settings.wing||0;c.damage.rear=settings.rear||0;
 if(settings.gear)c.rig.ratio=c.gear=settings.gear;
 const history=[],gates={},bands={};let maxV=0,minV=Infinity,mx=0,peakG=0,beta=0,tc=0,tcSum=0,peakSlip=0,brakeSlip=0,first=null,maxR=0,maxT=0,maxN=0,n=0;
 const starts=Array.isArray(settings.sectors)?settings.sectors:[];
 for(let j=0;j<14400&&c.s<end&&r.state==='running';j++){
   const step=input(c,r.time-35,r);
   const before=c.v*3.6,lastS=c.s;
   r.step({steer:0,brake:0,gas:0,...step});
   const speed=c.v*3.6;
   if(j%6===0)history.push(point(c,r));
   if(!first)first=point(c,r);
   assert.ok(Number.isFinite(c.v+c.s+c.yaw+c.rate+c.latAcc)&&c.wheels.every(t=>Number.isFinite(t.spin+t.load+t.mu)));
   maxV=Math.max(speed,maxV);minV=Math.min(speed,minV);mx=Math.max(mx,Math.abs(c.x));
   peakG=Math.max(peakG,Math.abs(c.latAcc)/gravity);beta=Math.max(beta,Math.abs(Math.atan2(c.lateral,Math.max(4,c.v)))*deg);
   tc=Math.max(tc,c.rig.tcMod);tcSum+=c.rig.tcMod;peakSlip=Math.max(peakSlip,c.wheelSlip);brakeSlip=Math.max(brakeSlip,c.rig.absMod);n++;
   maxR=Math.max(maxR,c.rig.rearG);maxT=Math.max(maxT,c.rig.frontG);
   maxN=Math.max(maxN,c.wheels.reduce((a,t)=>a+t.load,0)/gravity);
   for(const mark of [60,80,100,140,150,160,180,200,250,280,300,310,320,330,340,350]){
     if(!(mark in gates)&&before<mark&&speed>=mark)gates[mark]=r.time-35-STEP*(speed-mark)/(speed-before);
   }
   for(const [k,a,b] of starts){
     if(c.s<a||lastS>b)continue;
     const rec=bands[k]??={min:Infinity,max:0,lat:0,x:0,beta:0};
     rec.min=Math.min(rec.min,speed);rec.max=Math.max(rec.max,speed);
     rec.lat=Math.max(rec.lat,Math.abs(c.latAcc)/gravity);
     rec.x=Math.max(rec.x,Math.abs(c.x));rec.beta=Math.max(rec.beta,Math.abs(Math.atan2(c.lateral,c.v))*deg);
   }
   if(c.off||c.blocked||c.retired||c.v<.2&&j>360)break;
 }
 return {passed:c.s>=end&&r.state==='running'&&!c.off,at:c.s,maxV,minV,final:c.v*3.6,mx,peakG,beta,tc,meanTC:tcSum/n,peakSlip,brakeSlip,maxF:maxT,maxR,maxN,time:r.time-35,gates,bands,first,history};
}
const flat=()=>({gas:1,boost:true});
export function kerb(alt,TC=true){
 return run(280,2120,80,flat,{tc:TC},alt);
}
export function study(){
 const intake={sectors:[['valley',755,925],['crest',1020,1240],['kemmel',1520,2090]]};
 const straight=kerb(intake),plain=run(280,2120,80,()=>({gas:1}),{},intake);
 const lift=run(280,2120,80,flat,{tc:false},intake);
 const plateau=(kmh,wing=0,settings={})=>run(3495,4080,kmh,c=>({gas:Math.max(0,Math.min(1,.63+(kmh/3.6-c.v)*.4))}),{}, {wing,...settings});
 const exit=(tc,boost,gear=2,weather='clear',compound='medium')=>run(190,500,79,(c,t)=>({gas:Math.min(1,.22+Math.max(0,t-.95)*1.37),boost}),{tc},{weather,compound,gear});
 const speeds=[80,150,240,300];
 const rows=speeds.flatMap((v,i)=>[1,1.5,2,2.5,3,3.5,4,5,6,7,9,12].map(a=>steady(v,a,[.38,.57,.59,.66][i])));
 const clean=steady(240,2,.59),drag=steady(240,2,.59,{}, {open:1});
 const dirty=steady(240,2,.59,{}, {dirty:.84}),missing=steady(240,2,.59,{}, {wing:1});
 const wet=steady(240,2,.59,{}, {weather:'rain',compound:'wet'}),wrong=steady(240,2,.59,{}, {weather:'rain'});
 const trim=steady(240,2,.59,{trim:4}),low=steady(240,2,.59,{trim:-4});
 return {samples:[...Array(11)].map((_,i)=>contact(i)),stops:[0,2,4,6,8].map(x=>contact(x,2,true)),
   straight,plain,lift,rows,clean,drag,dirty,missing,wet,wrong,trim,low,
   pouhon:[220,240,250,255,260,265,270,280,290].map(v=>({v,...plateau(v)})),
   exit:{controlled:exit(true,true),raw:exit(false,true),base:exit(false,false),wet:exit(false,true,2,'rain','inter')}};
}
export function show(info){
 const f=(n,d=2)=>Number.isFinite(n)?n.toFixed(d):'-';
 console.log('force / steer',info.samples.map(q=>f(q.fx)).join(' '));
 for(const [k,x] of Object.entries({boost:info.straight,noBoost:info.plain,noTC:info.lift,...info.exit})){
  const t=m=>f(x.gates[m]-x.gates[100]);
  console.log(k,x.passed?'pass':'outside at '+f(x.at,0),[x.maxV,x.mx,x.peakG,x.beta,x.peakSlip,x.tc,x.meanTC,x.maxN].map(a=>f(a)).join(' '),'exit',t(200),t(250),t(300));
 }
 for(const [k,x] of Object.entries(info.straight.bands))console.log(k, ...Object.values(x).map(a=>f(a)));
 console.log('Pouhon',info.pouhon.map(x=>[x.v,x.passed?f(x.peakG)+'G':f(x.at,0)].join('=')).join(' '));
 for(const speed of [80,150,240,300]){
  const list=info.rows.filter(r=>r.V===speed);
  console.log(speed,'lateral G',list.map(x=>x.spin?'spin':f(x.holdG)).join(' '),'peak',f(Math.max(...list.map(x=>x.maxG))));
 }
 for(const k of ['clean','drag','dirty','missing','wet','wrong','trim','low']){
   const a=info[k];console.log(k,a.spin?'spin':f(a.holdG)+'g','beta',f(a.maxBeta),'aero',f(a.loadFront),f(a.loadRear));
 }
}
if(process.argv[1]&&resolve(process.argv[1])===fileURLToPath(import.meta.url)){
 const results=study();show(results);mkdirSync('Checks',{recursive:true});
 writeFileSync('Checks/grip-'+(old?'220-base':'230')+'.json',JSON.stringify(results,(_,v)=>typeof v==='number'?round(v):v));
}
