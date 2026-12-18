// The audience uses simulation time and keeps its state with the same snapshot as the cars.
(()=>{
const r=apex.race;
const frame=(dt=0,actions=[],buttons={})=>JSON.parse(apexFrame(JSON.stringify({dt,actions,...buttons})));
const check=(result,message)=>{if(!result)throw Error(message)};
const make=()=>{
 apex.init({introVersion:1,options:{opponents:1,laps:3,manual:true,level:'normal'}});
 r.state='running';r.time=9;r.count=0;r.rank=2;
 Object.assign(r.me,{s:6460,x:2.1,v:65,gear:5,aim:2.1});
 Object.assign(r.cars[1],{s:6461.3,x:-2.05,v:37,gear:4,aim:-2.05});
 return r.me;
};
make();
const first=frame();check(first.venue?.reaction<.55,'no atmosphere data on the racing grid');
const pass=frame(.12);
check(r.rank===1&&pass.venue.reaction>.89,'no nearby crowd reaction');
const pause=frame(0,['P']);const held=frame(.18);
check(held.venue.reaction===pause.venue.reaction&&held.venue.time===pause.venue.time,'moving during pause');
frame(0,['P']);
for(let k=0;k<3;k++)frame(.12);
const after=frame();check(after.venue.reaction<pass.venue.reaction,'reaction did not settle');
const old=frame(.2,[],{rewind:true});
check(old.t<=first.t+.001&&old.venue.reaction===first.venue.reaction,'rewind did not restore crowd');
const car=make();r.cars[1].retired={time:8.94,elapsed:.06,side:1,wheel:0};r.cars[1].s=6570;
let q=frame();
check(q.venue.caution?.length===1&&q.venue.caution[0]===6570,'no sector caution');
r.cars[1].retired.elapsed=50;check(!frame().venue.caution.length,'caution after clearance');
car.blue={id:1,side:1,gap:6,number:21};
check(frame().venue.blue,'no blue signal');
apex.init({options:{opponents:0,track:'daytona'}});q=frame();
check(q.venue.reaction===0&&!q.venue.blue&&!q.venue.caution.length,'race reset left old signals');
return JSON.stringify({pass:pass.venue.reaction,after:after.venue.reaction,recovered:old.venue.reaction,rank:pass.rank});
})()
