(()=>{
const r=apex.race,dt=apex.step,assert=(ok,m)=>{if(!ok)throw Error(m)};
const frame=(actions=[],dt=0,opt={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...opt})));
const pad={gas:.32,steer:0,brake:0};
apex.init({introVersion:1,options:{track:'daytona',vehicle:'mustang',opponents:8,laps:2,weather:'dynamic',pattern:'front'}});
assert(frame(['Tab','Tab','choose:qualifying']).mode==='qualifying','timed qualifying');
const mode=frame(['choose:practice']);assert(mode.mode==='practice'&&mode.cars.length===1&&mode.session,'practice selection');
assert(mode.session.total===900&&mode.options.laps===2&&!mode.rolling,'preserve regular race');
const setup=frame(['G','option:0:-1','option:0:-1','confirm']);
assert(setup.session.total===300&&setup.profile.options.minutes===5&&setup.profile.mode==='practice','save duration');
apex.init(setup.profile);
assert(frame().session.total===300&&r.climate.duration===300,'reopen timed weather');
const count=frame(['prepare','modes','start'],.2,{gas:1});
assert(count.state==='countdown'&&count.session.left===300,'clock started during lights');
for(let i=0;i<22;i++)frame([],.2,{gas:1});
const drive=frame();assert(drive.state==='running'&&drive.session.left<299&&drive.session.left>297,'start clock');
frame(['P']);const pause=frame([],.2);
assert(drive.session.left===pause.session.left&&pause.climate.tick===drive.climate.tick,'pause clock and water');
frame(['P']);for(let j=0;j<5;j++)frame([],.16,{gas:.35});
const later=frame(),before=frame([],.13,{rewind:true});
assert(before.session.left>later.session.left&&before.climate.tick<later.climate.tick,'rolling back time and weather');
// Cross 27 lines without using the normal race lap limit. Steps are 120 Hz;
// move to each approach to isolate lap classification from vehicle ability.
apex.init({introVersion:1,mode:'practice',options:{track:'daytona',minutes:45,laps:1,opponents:11}});
r.state='running';r.count=0;r.time=30;
for(let lap=0;lap<27;lap++){
 for(const [k,s] of [1540,2500,4023].entries()){
   r.time=(lap*59)+(k+1)*(59/3)+.16*Math.sin(lap);
   Object.assign(r.me,{s:lap*4023+s-.04,v:62,x:0,aim:0,yaw:0});
   r.step(pad);
 }
 assert(r.state==='running'&&r.laps.length===lap+1&&r.lap===lap+2,'lap cap '+lap);
}
const many=frame();assert(many.session.completed===27&&many.session.best>50&&!many.recordSet,'classification');
const assisted=frame(['P','sessionFinish']);
assert(assisted.state==='finished'&&assisted.summary.practice&&assisted.summary.laps===27&&assisted.summary.valid,'early end');
assert(assisted.recordSet&&Object.keys(assisted.profile.records).some(k=>k.includes('practice/')),'practice record');
apex.init(assisted.profile);assert(frame().best>0&&frame(['prepare','modes','choose:race']).mode==='race'&&!frame().best,'practice separate from race');
apex.init({mode:'practice',introVersion:1,options:{minutes:5,track:'spa'}});
r.state='running';r.count=0;r.time=299.996;
const end=frame([],1/60,{gas:1});assert(end.state==='finished'&&end.session.left===0&&end.t===300&&end.summary.practice&&!end.summary.valid&&!end.recordSet&&!end.summary.fast,'zero-lap expiry');
assert(frame(['N']).state==='countdown'&&frame().session.left===300,'session restart');
r.state='running';r.time=299.999;r.me.pit.stage='box';r.me.pit.duration=r.me.pit.remain=2.6;
const parked=frame([],dt);assert(parked.state==='finished'&&parked.session.left===0,'pit timer');
// Five full minutes at 120 Hz, including every physics tick, with no position edits.
apex.init({mode:'practice',introVersion:1,options:{vehicle:'mustang',number:22,track:'daytona',minutes:5,manual:false,laps:1,wear:true}});
let real=frame(['prepare','modes','start']);
for(let i=0;i<3070&&real.state!=='finished';i++){
 real=frame([],.1,{gas:r.me.v<68?1:0,brake:r.me.v>71?.2:0});
}
assert(real.t===300&&real.state==='finished'&&real.summary.valid&&real.summary.laps>=4,'continuous timed stint');
assert(real.summary.log.every(t=>t[1]>44&&t[1]<89)&&real.summary.fast>0&&real.recordSet,'lap breakdown');
return JSON.stringify({timed:'5/45 min',crossingChecks:27,pause:true,rewind:true,changeable:true,pit:true,noPartial:true,stint:real.summary.log});
})()
