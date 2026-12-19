// This suite runs in both Node and the embedded QuickJS VM. It drives
// exactly the same controls as the desktop client.
(()=>{
 const r=apex.race,errors=[],passed=[];
 const guard=(value,message)=>{if(!value)throw Error(message)};
 const frame=(actions=[],dt=0,input={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...input})));
 const test=(id,f)=>{try{f();passed.push(id)}catch(e){errors.push(id+' '+e.message)}};
 const start=(over={},tuning={})=>{
   apex.init({introVersion:1,mode:'time',options:{vehicle:'ferrari',track:'spa',manual:true,compound:'soft',line:'all',tuning:{sim:true,...tuning},...over}});
   r.state='running';r.time=34;r.count=0;
   const c=r.me;Object.assign(c,{s:1650,v:81,gear:7,x:0,aim:0});c.rig.ratio=7;c.rig.rpm=c.rpm=11000;
   c.wheels.forEach(t=>t.temp=c.compound==='wet'?66:88);
   return c;
 };
 test('fresh and existing profiles',()=>{
    apex.init({},true);
    const fresh=frame(['skip']);guard(fresh.rig&&fresh.options.tuning.sim,'fresh start should expose simulation');
    apex.init({introVersion:1,mode:'practice',options:{minutes:10,vehicle:'ferrari',tuning:{sim:false,shift:true}}},true);
    const classic=frame();guard(!classic.rig,'preset preference lost');
    const live=frame(['F6']);guard(live.rig&&live.profile.options.tuning.sim&&live.mode==='practice'&&live.rig.shift,'switch model');
    apex.init(live.profile,true);guard(frame().rig,'simulation profile not saved');
    guard(!frame(['F6']).rig,'return to classic');
    apex.init({introVersion:1,options:{vehicle:'gt3rs'}},true);guard(!frame().rig&&!frame(['F6']).rig,'road car changed');
 });
 test('saved differential settings and selection limits',()=>{
    apex.init({mode:'time',options:{tuning:{sim:true}}});
    const t=frame(['G','tuning','tune:12:1','tune:13:-1','confirm','confirm']);
    guard(t.rig.diffDrive===40&&t.rig.diffCoast===20,'two independent settings');
    apex.init(t.profile);guard(frame().rig.diffDrive===40,'stored settings');
    frame(['G','tuning']);for(let i=0;i<23;i++)frame(['tune:12:-1','tune:13:1']);
    const o=frame(['confirm','confirm']);
    guard(o.rig.diffDrive===0&&o.rig.diffCoast===100,'clamp');
    apex.init({options:{vehicle:'499p',tuning:{sim:true}}});
    guard(frame(['G','tuning','Up']).menu===11,'F1 settings leaked to prototype');
 });
 test('no concealed steering or forced traction control',()=>{
   const c=start({line:'off'},{tc:false,abs:false});
   c.s=2000;c.v=26;c.rig.ratio=2;
   frame([],.18,{gas:1,boost:true});
   guard(!c.rig.tc&&!c.rig.abs&&c.rig.tcMod===0&&c.wheels[2].kappa>.12,'no driven wheel spin');
   guard(c.angle===0&&Math.abs(c.rate)<.01,'hidden assist');
 });
 test('open and close telemetry, live electronic and axle outputs',()=>{
   start();frame([],.1,{gas:.87,boost:true});
   const f=frame(['H'],.1,{gas:.87,boost:true,wheel:0,wheelConnected:true});
   const t=f.traction;
   guard(t&&t.load>1&&t.frontFraction>.30&&t.frontFraction<.6,'force meter');
   guard(t.front>=0&&t.rear>=0&&t.front<=1&&t.rear<=1,'axle reserve out of range');
   guard(t.wheels.length===4&&t.wheels.every(v=>Math.hypot(v[0],v[1])<1.00001),'friction circle');
   guard(t.power>0&&t.power<751&&t.torque>0,'power/torque');
   guard(!frame(['H']).traction,'hidden telemetry still being sent');
   start({vehicle:'prema'});guard(!frame(['H']).traction,'F1 readout on F2');
 });
 test('energy at the driven wheels, telemetry and reset',()=>{
   const c=start({}, {tc:false,abs:false});c.power=.74;
   const a=frame(['H'],.16,{gas:1,boost:true});
   guard(a.traction.draw>30&&a.traction.draw<=350&&a.power<.74,'ERS work absent from telemetry');
   let f=frame([],.18,{brake:.55});
   f=frame([],.16,{brake:.4});
   guard(f.traction.draw<=.001&&f.traction.recovered>80&&f.traction.recovered<=350,'braking did not regenerate');
   const previous=c.rig.recoveredKJ,remaining=c.power;
   r.recover();
   const stopped=frame();
   guard(stopped.traction.draw===0&&stopped.traction.recovered===0&&c.power===remaining&&c.rig.recoveredKJ===previous,'reset energy exploit');
 });
 test('lock, spin, grip and rear slip cues remain independent',()=>{
   const c=start({}, {tc:false,abs:false});
   c.wheels[0].locked=true;
   let f=frame(['H']).traction;
   guard(f.locked&&!f.spinning&&f.wheels[0][4]===1&&f.wheels[1][4]===0,'locked front brake');
   c.wheels[0].locked=false;c.wheels[3].kappa=.24;
   f=frame().traction;guard(f.spinning&&!f.locked&&f.wheels[3][4]===1&&f.wheels[0][4]===0,'drive wheel spin');
   c.wheels[3].kappa=0;c.wheels[2].relax=.18;
   f=frame().traction;guard(f.tail&&!f.spinning&&!f.sliding&&f.wheels[2][4]===1,'rear slide');
 });
 test('unrestricted bend is not a request to reach the nominal limiter',()=>{
   const c=start();
   c.s=1002;c.v=87;
   const hill=frame();
   guard(hill.unrestricted&&hill.target===360&&!hill.slow,'do not show the nominal 360 km/h cap at Raidillon');
   c.s=110;
   const hairpin=frame();
   guard(!hairpin.unrestricted&&hairpin.target<100&&hairpin.slow,'preserve the numeric hairpin target');
   c.s=1002;c.damage.front=1;
   const damaged=frame();
   guard(!damaged.unrestricted&&damaged.target<300,'wing loss needs a lower speed cue');
 });
 test('corner advice uses actual grip and aero',()=>{
    const target=(s,wear=0,damage=0,turbulence=0,tuning={},weather='clear',compound='soft')=>{
       const c=start({weather,compound},tuning);c.s=s;c.damage.front=damage;c.turbulence=turbulence;
       c.wheels.forEach(t=>t.wear=wear);return frame().target;
    };
    const hair=target(125),hot=target(125,.94),straight=target(3492),towed=target(3492,0,0,.76),broken=target(3492,0,1);
    const dry=target(3492,0,0,0,{trim:-4}),high=target(3492,0,0,0,{trim:4});
    guard(hair>=64&&hair<=90&&hot<hair-7,'worn vs fresh at T1 '+hot+' / '+hair);
    guard(straight>=224&&straight<=278&&towed<straight-7&&towed>broken,'fast dirty/damage '+[straight,towed,broken]);
    guard(high>dry+10&&high<310,'wing effect '+[high,dry]);
    guard(target(3492,0,0,0,{},'rain','wet')>target(3492,0,0,0,{},'rain','soft'),'rain tyres');
 });
 test('guide reads each real state, not the straight speed limiter',()=>{
    const c=start();
    const sample=(s,v,j)=>{c.s=s;c.v=v/3.6;const line=frame().guide;
      guard(line&&line.length>j*13,'stale preview');
      const n=line[j*13];return[n>>16,n>>8&255,n&255]};
    const safe=sample(90,62,30),brake=sample(90,245,30),reset=sample(90,62,30);
    guard(safe[1]>210&&brake[0]>210&&brake[1]<110&&safe.join()===reset.join(),'braking release');
    const clear=sample(1500,364,5),red=sample(897,307,7);
    guard(clear[1]>220&&clear[0]<94,'tailwind false brake');
    guard(red[1]>218&&red[0]<110,'dry Eau Rouge false brake '+red);
    c.damage.front=1;
    const danger=sample(897,307,7);guard(danger[0]>220&&danger[1]<134,'missing wing must require braking');
    c.damage.front=0;
    const fast=sample(3510,239,38);
    c.wheels.forEach(t=>t.wear=.93);
    const used=sample(3510,239,38);
    guard(fast[1]>used[1]+65&&fast[0]<used[0],'remaining grip at Pouhon');
 });
 test('recovery clears stored wheel momentum without repairing damage',()=>{
   const c=start({line:'off'});c.damage.front=.18;
   frame([],.15,{gas:1,boost:true});r.recover();
   guard(c.wheels.every(t=>t.rollSpeed===0&&t.kappa===0&&t.relax===0)&&c.rig.axleNm===0,'driveline still rolling');
   const after=frame([],.13);
   guard(after.cars[0].v<.08&&c.damage.front===.18&&!after.cars[0].boost,'creep after reset');
 });
 test('brake, coast, and flashback preserve physical history',()=>{
   const c=start();frame(['H'],.2,{gas:.93,boost:true});
   for(let j=0;j<4;j++)frame([],.075,{gas:.62,steer:.132});
   const p=r.history.frames.at(-2).cars[0];frame([],.025,{rewind:true});
   guard(p.rig.axleNm!=null&&p.rig.axleNm===r.me.rig.axleNm&&p.rig.contactAX===r.me.rig.contactAX,'rewind load');
   guard(p.wheels.every((w,i)=>w.rollSpeed===r.me.wheels[i].rollSpeed&&w.fx===r.me.wheels[i].fx),'wheel memory');
   frame([],.02,{brake:.81});guard(!r.me.boost&&r.me.rig.deploy===0,'braking and boosting');
   const frozen=frame(['P']);guard(frame([],.1).t===frozen.t,'clock on pause');
 });
 test('separate F1 timing and no change to existing records',()=>{
    const p={introVersion:1,mode:'time',records:{'pro/time/spa/f1':97.5,'time/spa/f1':99.6},options:{vehicle:'ferrari',tuning:{sim:true}}};
    apex.init(p);guard(!frame().best,'new setup compared against old physical model');
    const b=frame(['F6']);guard(b.best===99.6&&b.profile.records['pro/time/spa/f1']===97.5,'lost old record');
 });
 if(errors.length)throw Error(errors.join('\n'));
 return JSON.stringify({passed});
})()
