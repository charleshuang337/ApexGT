// Black-box checks through the same JSON input used by the controller.
(()=>{
const R=apex.race;
const f=(actions=[],dt=0,options={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...options})));
const ok=(result,error)=>{if(!result)throw Error(error)};
apex.init();
let ready=f(['G','option:10:1','confirm']);
ok(ready.options.weather==='overcast'&&ready.profile.options.weather==='overcast','overcast choice lost');
let light=f(['G','option:10:1','confirm']);
ok(light.options.weather==='drizzle'&&light.profile.options.compound==='inter','drizzle choice lost');
let wet=f(['G','option:10:1','confirm']);
ok(wet.options.weather==='rain'&&wet.profile.options.weather==='rain','rain choice lost');
f(['O']);const rainTime=R.solution.duration;
f(['home','G','option:10:1','option:10:1','confirm','O']);const dryTime=R.solution.duration;
ok(rainTime>dryTime,'Wet line is not slower');
apex.init({mode:'time',options:{manual:false}});
const pro=f(['G','tuning','tune:0:1','tune:1:1','tune:2:1','tune:3:1','tune:4:1','confirm','confirm']);
ok(pro.options.tuning?.sim&&pro.options.tuning.shift&&!pro.options.tuning.abs&&!pro.options.tuning.tc&&pro.options.tuning.bias===59,'advanced setup');
let row=f(['prepare','modes','start'],.1,{gas:1});
for(let i=0;i<55;i++)row=f([],.1,{gas:1});
ok(row.gear==='1'&&row.cars[0].v>19&&row.cars[0].v<28,'Manual first must reach limiter');
row=f(['E'],.1,{gas:1});
ok(row.gear==='2','Upshift');
for(let i=0;i<13;i++)row=f([],.1,{gas:1});
row=f(['Z'],.1,{gas:1});
ok(row.gear==='2'&&row.rig.rejected>0,'Overrev lockout');
const startDisc=row.rig.disc[0],speed=R.me.v;
const brakeHistory=new Map();
const snapshot=()=>JSON.stringify([row.rig.disc,row.rig.recoveredKJ,row.power,R.me.wheels.map(w=>[w.rollSpeed,w.spin,w.kappa,w.locked])]);
for(let i=0;i<86;i++){
 row=f([],1/120,{brake:1});
 brakeHistory.set(Math.round(R.time*120),snapshot());
}
ok(R.me.v<speed-7&&row.rig.disc[0]>startDisc+3,'Brake heat/force');
const heat=row.rig.disc[0],lockedAt=R.time;
ok(R.me.wheels[0].locked,'Front not locked with no ABS');
row=f([],.2,{rewind:true});
// A fully locked wheel cools while sliding. Compare the exact recorded
// temperatures and energy at this instant, then go back before braking.
ok(R.time<lockedAt-.4&&snapshot()===brakeHistory.get(Math.round(R.time*120)),'Brake, wheel and ERS history not restored');
row=f([],.2,{rewind:true});
ok(row.rig.disc[0]<heat&&!R.me.wheels[0].locked,'Brake temperature rewound');
const tests=[];
for(const weather of ['clear','overcast','rain']){
  const result=[];
  for(const sim of [false,true]){
    apex.init({mode:'time',options:{track:'spa',weather,tuning:{sim}}});R.state='running';R.count=0;
    R.me.s=1450;R.me.v=200/3.6;R.time=12;
    let frames=0;while(R.me.v>.2&&frames++<800)R.step({gas:0,steer:0,brake:1});
    ok(R.me.v<=.2&&R.me.distance<220&&Number.isFinite(R.me.s),'200-0 km/h stop');
    result.push(+R.me.distance.toFixed(2));
  }
  tests.push(result);
}
ok(tests[2][0]>tests[0][0]*1.1&&tests[2][1]>tests[0][1]*1.1,'Wet braking distances');
return JSON.stringify({braking:tests,star:[dryTime,rainTime]});
})()
