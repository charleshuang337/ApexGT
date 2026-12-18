// Probe the production 120 Hz route, serialization, engineer and rewind.
(()=>{
const r=apex.race,dt=apex.step;
const send=(actions=[],dt=0,opt={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...opt})));
const test=(ok,why)=>{if(!ok)throw Error(why)};
const idle={gas:0,steer:0,brake:0};
const outcomes=[];
for(const [track,L,s,x,v,sign] of [['spa',7004,-352,5.65,17,1],['sarthe',13626,-648,7.52,44,1],['daytona',4023,-370,-8.81,65,-1]]){
 function at(s0=s,x0=x,time=91,opponents=0){
  apex.init({introVersion:1,options:{track,laps:4,opponents,manual:true,wear:false,vehicle:'ferrari'}});
  r.state='running';r.count=0;r.time=time;Object.assign(r.me,{s:L+s0,x:x0,v,aim:x0});
  return r.me;
 }
 let c=at(s,0);
 send([],dt);test(!c.pit.stage,'racing line caught '+track);
 c=at(s,-x);
 send([],dt);test(!c.pit.stage,'wrong side caught '+track);
 c=at(s,x);c.yaw=Math.PI;
 send([],dt);test(!c.pit.stage,'reverse travel caught '+track);
 c=at(s,x,52,1);
 const opponent=r.cars[1];Object.assign(opponent,{s:L+s,v,x,aim:x});c.s-=240;
 send([],dt);test(!opponent.pit.stage,'AI driving into the pit by accident');
 const draws=new Set();
 for(let j=0;j<12;j++){
   c=at(s,x,81+j*.0833333);send([],dt);
   test(c.pit.stage==='entry'&&c.pit.unscheduled,'missed gate '+track);
   test(c.pit.delay>=1&&c.pit.delay<=3,'delay outside range');draws.add(c.pit.delay);
 }
 test(draws.size>=5,'constant delay');
 c=at();c.damage.front=1;c.damage.nose=.22;c.wheels[0].flat=true;
 send(['V']);const before=send().cars[0].xyz;
 let hit=send([],dt),delay=c.pit.delay;
 test(hit.voice.includes('latePit')&&hit.subtitle.includes('提前'),'missing engineer call');
 test(Math.hypot(...hit.cars[0].xyz.map((v,i)=>v-before[i]))<v*dt*135+12,'discontinuous pit capture');
 test(!send([],dt).voice.includes('latePit'),'duplicated call');
 for(let j=0;j<23;j++)r.step(idle);
 r.step({...idle,rewind:true});test(r.me.pit.stage&&r.me.pit.delay===delay,'rewind re-rolled delay');c=r.me;
 for(let k=0;k<14500&&c.pit.stage!=='box';k++)r.step(idle);
 test(c.pit.stage==='box'&&c.pit.replacingWing,'missed stop '+track);
 const interval=c.pit.duration;
 test(interval>9.5+delay&&c.pit.phase==='waitingCrew','wing allowance');
 for(let k=0;k<Math.floor((delay-.05)/dt);k++)r.step(idle);
 test(c.pit.phase==='waitingCrew'&&c.damage.front===1&&c.wheels[0].flat,'work before technicians arrived');
 const phases=new Set();
 for(let k=0;k<2100&&c.pit.stage==='box';k++){phases.add(c.pit.phase);r.step(idle)}
 for(const phase of ['tyres','remove','replace','lock'])test(phases.has(phase),'absent phase '+phase);
 test(!c.damage.front&&c.damage.nose===.22&&!c.wheels[0].flat&&c.compound==='hard'&&c.pit.count===1&&c.pit.stage==='waiting','incomplete service');
 for(let k=0;k<15800&&c.pit.stage;k++)r.step(idle);
 test(!c.pit.stage,'failed automatic release');
 c=at();c.pit.planned=true;
 const booked=send([],dt);
 test(c.pit.stage==='entry'&&!c.pit.unscheduled&&!c.pit.delay&&!booked.voice.includes('latePit'),'booked penalized');
 for(let k=0;k<14500&&c.pit.stage!=='box';k++)r.step(idle);
 test(c.pit.duration===2.6,'normal service duration');
 outcomes.push([track,draws.size,delay,interval]);
}
apex.init({options:{laps:3},introVersion:1});
const climate=send(['Y','weather:drizzle']);
test(climate.draft.compound==='inter'&&climate.forecast.every(k=>k>0&&k<.33),'small rain forecast');
const applied=send(['confirm']);test(applied.profile.options.weather==='drizzle'&&applied.climate.label==='小雨','small rain save');
apex.init(applied.profile);test(send().cars[0].compound==='inter','re-open');
send(['G','weather:drizzle','option:3:1','confirm']);
test(r.me.compound==='wet','manual tyre selection');
r.state='running';r.count=0;r.time=38;r.me.s=1500;r.me.v=26;
let advised=false;
for(let j=0;j<26;j++){const info=send([],.16,{gas:.44});if(info.cars[0].pit.weatherChoice==='inter')advised=true}
test(advised,'no INTER advice');
for(const wing of [.12,.25,.83,1]){
 apex.init({introVersion:1,options:{laps:3,opponents:0}});r.state='running';r.count=0;r.time=30;
 const c=r.me;Object.assign(c,{s:6300,v:28});c.damage.front=wing;
 let f=send();test(f.voice.includes('wingReady')===(wing>=.25),'wing threshold '+wing);
 test(!c.pit.planned,'advice forced steering');
 if(wing<.25){
    f=send(['T','6']);test(f.voice.includes('wingBooked')&&c.pit.planned&&c.pit.wingRequested,'manual request');
    test(send(['T','6']).voice.includes('noWing')&&!c.pit.wingRequested&&c.pit.planned,'manual cancel');
    send(['T','6']);
 }else send(['B']);
 test(c.pit.planned,'confirmed stop');
 c.s=6601.96;
 for(let k=0;k<9900&&c.pit.stage!=='box';k++)r.step(idle);
 test(c.pit.replacingWing&&!c.pit.delay&&Math.abs(c.pit.duration-10.4)<.001,'planned wing work '+wing);
 test(send(['T','6']).voice.includes('wingLocked')&&c.pit.replacingWing,'wing work changed in box');
}
return 'PIT 3 tracks, speech, timing, phase and drizzle tests '+JSON.stringify(outcomes);
})()
