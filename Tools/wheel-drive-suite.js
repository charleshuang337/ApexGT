(()=>{
 const r=apex.race,assert=(x,m)=>{if(!x)throw Error(m)};
 const frame=(actions=[],dt=0,keys={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...keys})));
 const start=(v=50,s=1670)=>{r.state='running';r.count=0;r.time=22;Object.assign(r.me,{v,s,x:0,gear:4,aim:0,angle:0})};
 function setup(vehicle='ferrari',sim=false,pad=false){
   apex.init({mode:'time',introVersion:1,options:{manual:true,vehicle,track:'spa',tuning:{sim,shift:false}}});
   const f=frame([],0,pad?{}:{wheelConnected:true,wheel:0});
   assert(f.controls&&f.controls.mode===(pad?'keyboard':'wheel'),'separate controller modes');
   return f;
 }
 let f=setup();
 assert(f.controls.range===360&&f.controls.wheel.source===900,'F1 travel');
 let save=frame(['control:shift:1']).profile;
 assert(save.controls.wheel.shift&&save.options.tuning.shift&&!save.options.tuning.sim,'manual choice independent of model');
 f=frame(['control:scheme:1']);assert(!f.controls.active.shift&&!f.options.tuning.shift,'wheel shifted keyboard profile');
 f=frame(['control:manual:1']);assert(f.options.manual===false,'keyboard assisted');
 f=frame(['control:scheme:1']);assert(f.options.manual&&f.controls.active.shift,'wheel manual not restored');
 save=frame(['control:range:1','control:gain:1','control:dead:1','control:swap:1']).profile;
 apex.init(save);f=frame();
 assert(f.controls.wheel.swap&&f.controls.wheel.gain>100&&f.controls.wheel.dead>1&&f.controls.range!==360,'settings were lost');
 f=frame(['control:scheme:1']);assert(!f.options.manual&&!f.controls.active.shift,'profile cross contamination');
 f=setup('gt3rs');assert(f.controls.range>360&&f.controls.range<900,'road preset');
 f=setup('499p');assert(f.controls.range>360&&f.controls.range<540,'prototype preset');
 let table=[];
 for(const v of [20,55,87]){
   let prev=-1;
   const row=[];
   for(const angle of [0,.6,2,5,12,25,45,90,180,270,450]){
     setup();start(v);
     let a=frame([],1/120,{wheel:angle/450,wheelConnected:true});
     const now=r.me.angle;
     assert(now>=prev-1e-9,'non-monotone rack '+angle);
     if(angle<1)assert(now===0,'dead zone');
     if(angle===12)assert(now>.0021&&now<.012,'small input too weak or snappy '+now);
     if(angle>=180)assert(Math.abs(a.controls.applied-1)<.0001,'did not saturate by 180');
     prev=now;row.push(+now.toFixed(5));
     setup();start(v);frame([],1/120,{wheel:-angle/450,wheelConnected:true});
     assert(Math.abs(r.me.angle+now)<.00001,'asymmetric');
   }
   assert(Math.abs(row.at(-1)-row.at(-3))<.00002,'overtravel changes sensitivity');
   table.push([v,...row]);
 }
 setup();start();
 f=frame([],1/60,{wheel:.67,wheelConnected:true,steer:-1,gas:.73});
 assert(r.me.angle<0&&Math.abs(f.gas-.73)<.01,'keyboard cannot override wheel');
 f=frame([],1/60,{wheel:0,wheelConnected:true,gas:.8,brake:.54});
 assert(f.gas===0&&Math.abs(f.cars[0].brake-.54)<.01,'brake priority or pedal telemetry');
 for(const pro of [false,true]){
   setup('ferrari',pro);frame(['control:shift:1']);start(15);r.me.gear=1;
   f=frame(['E'],.08,{gas:.3,wheel:0});
   assert(f.gear==='2'&&f.hands===undefined,'paddle up in '+pro);
   f=frame([],.27,{gas:.3});f=frame(['Z'],.08,{gas:.3});
   assert(f.gear==='1','paddle down in '+pro);
   f=frame(['P']);const before=r.me.s;f=frame(['control:shift:-1']);
   assert(r.me.s===before&&f.state==='paused'&&!f.controls.active.shift,'pause changed race');
   frame(['P']);start(47);
   for(let j=0;j<20;j++)f=frame([],.08,{gas:1});
   assert(+f.gear>=3,'no auto gearbox '+pro);
 }
 setup('ferrari',false,true);frame(['G','Y','Down','Right','Enter','confirm']);
 assert(frame().controls.keyboard.shift,'setup not propagated to profile');
 return JSON.stringify({title:'dual controls, rack, steering priority, manual & auto',table})
})()
