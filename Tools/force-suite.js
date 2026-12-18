// All tests run against the game solver without loading a device or emitting torque.
(()=>{
const r=apex.race,run=(actions=[],dt=0,opts={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,wheelConnected:true,wheel:0,...opts})));
const must=(ok,msg)=>{if(!ok)throw Error(msg)};
apex.init({introVersion:1,controls:{mode:'keyboard',picked:true},options:{opponents:0}});
const on=run();
must(on.controls.mode==='wheel'&&on.controls.prompts,'automatic G920 boot');
must(run(['control:keyboard:1']).controls.mode==='keyboard'&&!run().controls.prompts,'explicit keyboard lost');
let cfg=run(['control:wheel:1','control:feedback:-1']).profile;
must(cfg.controls.wheel.feedback===75,'wheel FFB preference');
apex.init(cfg);
must(run().controls.wheel.feedback===75,'wheel FFB save');
must(!run().feedback,'force on grid');
r.state='running';r.count=0;r.time=32;
const c=r.me;
Object.assign(c,{v:61,s:1770,x:0,aim:0,gear:4});
const sample=(load,mu,slip,left={},right={})=>{
 for(const [k,w] of c.wheels.entries())Object.assign(w,{load,mu,slip,usage:.77,surface:'track',flat:false,locked:false},k<2?k?right:left:{});
 const f=run().feedback;
 must(f&&f.coefficient>=0&&f.coefficient<=1&&Math.abs(f.centre)<=.04,'unbounded force');
 return f;
};
const good=sample(6,1.96,0),low=sample(3,1.96,0),slide=sample(6,1.96,.8),rain=sample(6,1.18,0);
const left=sample(6,1.96,0,{surface:'grass',mu:.49}),right=sample(6,1.96,0,{}, {surface:'grass',mu:.49});
const flat=sample(6,1.96,0,{flat:true,mu:.26});
const locked=sample(6,1.96,0,{locked:true},{locked:true});
must(good.coefficient>low.coefficient+.05&&slide.coefficient<good.coefficient*.65&&rain.coefficient<good.coefficient*.85,'insensitive to grip/load');
must(flat.coefficient<good.coefficient&&locked.coefficient<good.coefficient*.52,'brake lock or puncture');
must(left.centre*right.centre<0&&Math.abs(left.centre+right.centre)<1e-6,'asymmetric wheel motion');
// A narrower virtual lock must not halve the centre feel on a 900° wheel.
// Compare equal physical effort at the same virtual rack position.
const motor=f=>f.coefficient*f.axisScale;
must(good.axisScale>.63&&good.axisScale<=.9,'physical to virtual spring range');
const braking=sample(6,1.96,0,{usage:1,locked:true},{usage:.74,locked:false});
const mirror=sample(6,1.96,0,{usage:.74,locked:false},{usage:1,locked:true});
must(braking.centre*mirror.centre<0&&Math.abs(braking.centre)>.002,'single front lock');
const light=sample(5,1.96,0,{usage:.29},{usage:.29});
const peakUse=sample(5,1.96,0,{usage:.72},{usage:.72});
const saturated=sample(5,1.96,0,{usage:1},{usage:1});
must(motor(peakUse)>motor(light)&&motor(saturated)<motor(peakUse)*.79,'progressive steering trail');
const damped=sample(6,1.96,.03,{bumpV:95},{bumpV:0});
must(Math.abs(damped.centre)>.001,'left damper cue');
let min=1,max=-1;
for(let n=0;n<36;n++){
 c.distance+=.41;
 const f=sample(6,1.88,.09,{surface:'curb'});
 min=Math.min(min,f.centre);max=Math.max(max,f.centre);
}
must(max-min>.007,'missing kerb texture');
c.pit.stage='entry';must(!run().feedback,'force during pit automation');c.pit.stage='';
r.history.active=true;must(!run().feedback,'force during rewind');r.history.active=false;
r.state='paused';must(!run().feedback,'force on pause');
for(let n=0;n<20;n++)run(['control:feedback:-1']);
r.state='running';must(!run().feedback&&run().controls.wheel.feedback===0,'force off');
r.state='paused';
const restored=run(['control:restore:1']).profile;
must(restored.controls.wheel.feedback===80,'reset lost wheel grip feedback');
const ratios=[];
for(const [source,range] of [[900,360],[360,360],[540,270],[180,900]]){
  apex.init({mode:'time',controls:{mode:'wheel',wheel:{range,source}}});run();r.state='running';r.count=0;
  Object.assign(r.me,{v:60,s:1725,x:0,aim:0,gear:5});
  const test=run([],.066,{wheel:.005,gas:.35}).feedback;
  must(test.axisScale>=.5&&test.axisScale<=.9&&test.coefficient*test.axisScale<=.9,'unsafe steering coefficient');
  ratios.push(test.axisScale);
}
must(ratios[0]>ratios[1]&&ratios[1]===.5&&ratios[3]===.5,'driver range mismatch');
let corners=[];
for(const sim of [false,true])for(const weather of ['clear','drizzle','rain']){
  apex.init({mode:'time',options:{weather,compound:'medium',tuning:{sim}}});run();
  r.state='running';r.count=0;r.time=33;Object.assign(r.me,{v:60,s:1725,x:0,aim:0,gear:5});
  let peak=0;
  for(let n=0;n<8;n++){
   const v=run([],1/120,{wheel:.022,gas:.33});
   must(v.feedback?.coefficient>0&&Math.abs(v.feedback.centre)<=.04,'live contact data');
   peak=Math.max(peak,v.feedback.coefficient);
  }
  corners.push(+peak.toFixed(4));
}
for(let k=0;k<6;k+=3)must(corners[k]>corners[k+1]&&corners[k+1]>corners[k+2],'wet steering '+corners);
return JSON.stringify({good,low,slide,rain,curb:[min,max],ratios,corners});
})()
