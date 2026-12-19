// Unattended test driver. Only steers, accelerates, deploys and brakes.
// Designed to use the normal steering rack and wheels in manual mode.
import {fileURLToPath,pathToFileURL} from 'node:url';
import {resolve} from 'node:path';
import {writeFileSync,mkdirSync} from 'node:fs';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const baseline=process.argv.includes('--baseline');
const load=f=>import(pathToFileURL(resolve(baseline?'Intermediate/Stage220':'.',f)).href);
const {Race,STEP}=await load('Simulation/race.js');
const {spec}=await load('Simulation/vehicles.js');
const track=await load('Simulation/track.js');
const {equip,tuneOptions}=await load('Tools/dynamics.mjs');
const {tyres,steeringRange}=await load('Simulation/physics.js');
const {controllerSettings,axisSample,roadWheel}=await load('Simulation/control-profiles.js');
const {offset:line0}=await load('Simulation/sprint.js');
const turn=await load('Simulation/sprint.js');
const {frame,point,mod,clamp,lerp}=track;
const deg=180/Math.PI;
const num=n=>Math.round(n*1e4)/1e4;
const wrap=x=>Math.atan2(Math.sin(x),Math.cos(x));
export function prepare(opt={}){
 const r=new Race('time',{track:'spa',vehicle:'ferrari',manual:true,wear:false,weather:'clear',compound:'soft',laps:1,...opt});
 const c=r.me,m=spec(c);
 equip(c,m,tuneOptions({sim:true,shift:false,tc:true,abs:true,...opt.tuning}));
 const controls=controllerSettings({mode:'wheel',wheel:{source:900,range:360,dead:1,manual:true}}, {...r.options,tuning:c.rig});
 const v=opt.v??225;
 c.s=0;c.v=v/3.6;c.x=c.aim=0;
 c.rig.ratio=c.gear=Math.max(1,m.gears.findIndex(z=>z>v)+1);
 c.rpm=c.rig.rpm=Math.max(m.idle,m.redline*v/m.gears[c.gear-1]);
 if(!opt.cold)c.wheels.forEach(t=>{t.temp=tyres[c.compound].opt});
 r.state='running';r.count=0;r.time=0;
 return {r,c,m,controls};
}
export function pathTable(opt={}){
 const N=track.LEN,route=track.route,points=[],head=[],curve=[],seg=[];
 const alpha=opt.line??.56;
 for(let i=0;i<N;i++)points.push(point(i,alpha*turn.offset[i]));
 for(let i=0;i<N;i++){
  const p=points[mod(i-4)],q=points[mod(i+4)];
  head[i]=Math.atan2(q[0]-p[0],p[2]-q[2]);
  seg[i]=Math.hypot(q[0]-p[0],q[2]-p[2])/8;
 }
 for(let i=0;i<N;i++)curve[i]=wrap(head[mod(i+7)]-head[mod(i-7)])/(14*Math.max(.6,seg[i]));
 const gr=opt.grip??1,low=opt.low??1.62,air=opt.air??.0054,margin=opt.margin??.945;
 const target=curve.map((z,i)=>{
   const k=Math.abs(z),p=route[i],bank=-Math.sign(z)*p.bank;
   const v=Math.sqrt(9.81*(gr*low*Math.cos(bank)+Math.sin(bank))/Math.max(.0001,k*(Math.cos(bank)-gr*low*Math.sin(bank))-air*gr));
   return Math.min(105,v*margin);
 });
 const top=target.slice();
 for(let i=2*N-1;i>=0;--i){
  const s=i%N,v=target[(i+1)%N];
  const room=Math.sqrt(Math.max(.12,1-(v/top[s])**4));
  const brake=gr*(opt.stop??.77)*(16.5+.004*v*v)*(top[s]>=103?1:room)+9.81*route[s].grade;
  target[s]=Math.min(target[s],Math.sqrt(v*v+2*brake*seg[s]));
 }
 return {target,top,curve,points,seg};
}
export function pilot(state,table,opt={}){
 const {r,c,m,controls}=state;
 const {target,curve,points}=table;
 let hand=0,gas=0,brake=0,reacted=false,release=-1;
 const rate=(opt.hz??60);
 return ()=>{
   const s=mod(c.s),p=frame(c.s),v=c.v;
   const look=clamp((opt.lead??4.9)+(opt.preview??.53)*v,8,49);
   const mark=mod(c.s+look),i=Math.floor(mark),q=points[i],z=points[mod(i+1)];
   const x=lerp(q[0],z[0],mark-i)-(p.x-c.x*p.dz),y=(p.z+c.x*p.dx)-lerp(q[2],z[2],mark-i);
   const heading=Math.atan2(p.dx,-p.dz)+c.yaw+(opt.beta??.56)*Math.atan2(c.lateral,Math.max(v,6));
   const a=wrap(Math.atan2(x,y)-heading),k=2*Math.sin(a)/Math.max(5,Math.hypot(x,y));
   const asked=Math.atan(3.4*k)+(opt.under??.00043)*v*v*k+(k*v-c.rate)*(opt.yaw??.031);
   const limit=steeringRange(v),full=roadWheel(1,m,limit);
   const real=clamp(asked,-full,full);
   let lo=-1,hi=1;
   for(let j=0;j<15;j++){const mid=(lo+hi)*.5;if(roadWheel(mid,m,limit)<real)lo=mid;else hi=mid}
   const aim=Math.abs(real)<.00003?0:Math.sign(real)+(lo+hi)*89.5;
   const maxTurn=(opt.turnRate??489)/rate;
   // An optional test of driver reaction time. Start with exactly the
   // normal steering trace. After the first loaded slow exit goes beyond
   // 3.5 degrees of slip, hold the wheel briefly. Retain the existing
   // slew limit when the driver resumes. The game does not use this pilot.
   if(r.time>=release-1e-7)hand+=clamp(aim-hand,-maxTurn,maxTurn);
   if(!reacted&&opt.counterDelay>0&&gas>.5&&v<42&&s>120&&
        Math.abs(Math.atan2(c.lateral,c.axial??c.v)*deg)>3.5){
       release=r.time+opt.counterDelay;
       reacted=true;
   }
   const steering=axisSample(controls,m,hand/450);
   const idx=mod(Math.floor(s+v*(opt.reaction??.104)));
   const goal=target[idx];
   const pending=target[mod(idx+3)];
   const request=clamp((goal-v)*.29+(pending-goal)*v/(3*26)+.33,-1,1);
   let power=request>0?clamp(1.18*Math.sqrt(request)):0;
   let stopping=request<0?clamp(-request*1.29):0;
   // A driver without ABS progressively releases as downforce falls. Below
   // fourth gear also squeeze the throttle instead of using the live TC.
   // These are test-driver pedal inputs only. The player's pedals never pass here.
   const load=Math.abs(k)*v*v/Math.max(10,18.2+.006*v*v);
   if(opt.progressive){
     const throttle=clamp((opt.minimum??.31)+(opt.ramp??.016)*Math.max(v-14,0),.22,1);
     const exit=clamp(1.-(opt.exit??.37)*Math.max(0,load-.4),.33,1);
     const brakeLimit=clamp((opt.pressure??.39)+(opt.brakeMap??.000094)*v*v);
     power=Math.min(power,throttle*exit);
     stopping=Math.min(stopping,brakeLimit*clamp(1-.6*load,.47,1));
   }
   // A second, deliberately cautious driver waits for the car to settle
   // before asking for the last third of the pedal and manual deployment.
   const moving=Math.abs(c.lateral)/Math.max(v,10);
   if(opt.caution){
     const remaining=Math.abs(c.latAcc)/Math.max(10,(16.4+.00572*v*v)*(opt.grip??1));
     const takeup=clamp(1.-.81*Math.max(0,remaining-.43)-4.7*Math.max(0,moving-.036),.29,1.);
     power=Math.min(power,takeup);
   }
   gas+=clamp(power-gas,-13/rate,(opt.pickup??2.8)/rate);brake+=clamp(stopping-brake,-10/rate,13/rate);
   if(brake>.02)gas=0;else brake=0;
   const boost=(!opt.caution||moving<.025&&Math.abs(c.latAcc)<13)&&gas>.8&&v>(opt.progressive?41:32)&&Math.abs(k)<.004;
   return {gas,brake,boost,steer:steering.applied,handwheel:steering.applied*Math.PI,wheel:true,hand,goal};
 };
}
export function lap(opt={}){
 const state=prepare(opt),{r,c}=state,route=pathTable(opt),drive=pilot(state,route,opt),N=track.LEN;
 const traces=[],inputs=[];
 let maxX=0,maxBeta=0,maxG=0,hot=0,peak=0,off=null,hard=0,low=0;
 const groups=track.corners.map(row=>({id:row[1],name:row[2],s:row[0],min:1e3,max:0,g:0,x:0}));
 const step=120/(opt.hz??60);
 for(let j=0;j<120*350&&r.state==='running';j+=step){
   const d=drive();
   inputs.push([d.hand/450,d.gas,d.brake,+d.boost].map(v=>Math.round(v*1e6)));
   for(let k=0;k<step&&r.state==='running';k++)r.step(d);
   const beta=Math.abs(Math.atan2(c.lateral,c.axial??c.v)*deg),lat=Math.abs(c.latAcc/9.81),x=Math.abs(c.x);
   peak=Math.max(c.v*3.6,peak);maxX=Math.max(x,maxX);maxBeta=Math.max(beta,maxBeta);maxG=Math.max(lat,maxG);
   hot=Math.max(hot,...c.wheels.map(t=>t.temp));
   for(const b of groups)if(Math.abs(b.s-c.s)<66){b.min=Math.min(b.min,c.v*3.6);b.max=Math.max(b.max,c.v*3.6);b.g=Math.max(b.g,lat);b.x=Math.max(b.x,x)}
   if(j%6===0)traces.push([r.time,c.s,c.v*3.6,d.goal*3.6,d.hand,d.gas,d.brake,+c.boost,c.x,c.yaw*deg,beta,lat,c.rig.frontG,c.rig.rearG,c.rig.tcMod,c.rig.absMod,c.power,c.gear].map(num));
   if(c.off&&!off)off=c.s;
   if(c.brake>.9)hard+=step/120;
   if(c.v<2)low+=step/120;
   if(c.blocked||c.retired||low>9||off&&!opt.continue)break;
 }
 return {complete:!!c.finish,retired:!!c.retired,blocked:!!c.blocked,time:r.time,metres:c.s,peak,maxX,maxBeta,maxG,hot,hard,off,lap:c.finish,groups,traces,inputs};
}
export function display(q){
 console.log('finish / seconds / station / max km/h, x, sideslip deg, g, max C, off m',q.complete,...[q.time,q.metres,q.peak,q.maxX,q.maxBeta,q.maxG,q.hot,q.off].map(num));
 console.log('ID: min km/h @ max g / m from centre',q.groups.filter(v=>v.min<900).map(t=>[t.id,Math.round(t.min)+'@'+t.g.toFixed(1)+'/'+t.x.toFixed(1)].join(':')).join(' '));
}
if(process.argv[1]&&resolve(process.argv[1])===fileURLToPath(import.meta.url)){
 const cfg=JSON.parse(process.argv.find(k=>k.startsWith('{'))||'{}');
 const q=lap(cfg);display(q);
 mkdirSync('Checks',{recursive:true});
 const output='Checks/pilot-'+(baseline?'220':'230')+'-'+(cfg.track||'spa')+'-'+(cfg.weather||'clear')+'.json';
 writeFileSync(output,JSON.stringify(q));
}
