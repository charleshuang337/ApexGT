(()=>{
 const r=apex.race,checks=[],failures=[];
 const screen=(actions=[],dt=0)=>JSON.parse(apexFrame(JSON.stringify({actions,dt})));
 const ok=(p,m)=>{if(!p)throw Error(m)};
 function test(name,fn){try{fn();checks.push(name)}catch(e){failures.push(name+' '+e.message)}}
 function launch(p={}){apex.init(p,true);return screen()}
 test('fresh PC startup asks before driving',()=>{
   const view=launch();ok(view.ui==='welcome'&&view.state==='ready','no prompt '+view.ui);
   ok(screen(['W']).state==='ready','throttle bypassed welcome');
 });
 test('decline persists, retains old setup and can re-open',()=>{
   launch({cam:1,records:{best:72},options:{vehicle:'gt3rs',track:'daytona',weather:'dynamic',pattern:'front'}});
   const f=screen(['Escape']);ok(f.ui===''&&f.profile?.introVersion===1,'choice not saved');
   const g=launch(f.profile);ok(g.ui===''&&g.cam===1&&g.options.pattern==='front'&&g.options.vehicle==='gt3rs','lost profile');
   ok(screen(['U']).tutorial?.stage==='sight','could not re-open');
 });
 test('gamepad can move welcome choice and accept',()=>{
   launch();ok(screen(['Right']).menu===1,'direction');const f=screen(['Enter']);ok(f.ui===''&&f.state==='ready'&&!f.demo,'skip');
 });
 test('start star tutorial and try real view, telemetry and radio controls',()=>{
   launch();const view=screen(['Enter'],.01);
   ok(view.star&&view.tutorial?.stage==='sight'&&view.voice.includes('tutorialSight')&&view.profile?.introVersion===1,'wrong mode or voice');
   const cam=screen(['C']);ok(cam.cam!==view.cam&&cam.tutorial.tried,'camera');
   ok(screen(['H']).tele,'H');ok(screen(['T']).radio,'T');
   const query=screen(['3']);ok(query.voice.length>0&&query.subtitle.includes('胎温'),'TR practice');
   const paused=screen(['P'],.15),hold=screen([],.15);ok(paused.state==='paused'&&hold.t===paused.t,'pause');
   screen(['P']);ok(screen(['Escape']).state==='ready','skip lesson');
 });
 test('show every topic in one guided lap with F1-only manual ERS',()=>{
   for(const [vehicle,track] of [['ferrari','spa'],['499p','sarthe'],['mustang','daytona']]){
     launch({options:{vehicle,track}});let f=screen(['Enter'],1/60);const seen=new Set();
     ok(f.tutorial&&f.demo&&f.star,'no star lap');
     for(let j=0;j<1900&&f.tutorial&&f.ui!=='learned';++j){
       seen.add(f.tutorial.stage);
       if(f.tutorial.stage==='ers')ok(screen(['SpaceBar']).state==='running','ERS paused guidance');
       f=screen([],.2);
     }
     ok(f.ui==='learned'&&f.state==='finished'&&!f.recordSet,'did not complete '+track);
     for(const id of ['sight','grip','aero','tow','damage','data','radio','weather','box'])ok(seen.has(id),'missing '+id);
     ok(seen.has('ers')===(vehicle==='ferrari'),'ERS '+vehicle);
     const back=screen(['Escape']);ok(back.state==='ready'&&!back.demo&&!back.tutorial&&back.options.vehicle===vehicle,'restore '+vehicle);
   }
 });
 test('regular demo and subsequent startup are not forced into a tutorial',()=>{
   const f=launch({introVersion:1});ok(!f.ui&&!f.tutorial,'repeat popup');
   ok(!screen(['O']).tutorial,'regular star lap altered');
 });
 test('tutorial is sandboxed from actual strategy, options and records',()=>{
  launch({mode:'time',cam:2,options:{vehicle:'gt3rs',line:'corners',compound:'hard',weather:'overcast',laps:6}});
  const f=screen(['learn']);ok(f.tutorial&&f.star,'not started');
  const preview=screen(['V','B']);ok(!preview.cars[0].pit.planned&&preview.tutorial.pit,'real pit was booked');
  screen(['C']);const back=screen(['home']);ok(back.mode==='qualifying'&&back.qual?.round===1&&back.cam===2&&back.options.line==='corners'&&back.options.laps===6&&back.options.compound==='hard','race setup changed');
 });
 if(failures.length)throw Error(failures.length+' tutorial checks failed\n'+failures.join('\n'));return checks.join('\n');
})()
