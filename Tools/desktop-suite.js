// Run through Tools/probe.exe after loading the exact same plans and bundle as Shipping.
(()=>{
const r=apex.race,step=apex.step;
const input=(keys=[],dt=0,drive={})=>JSON.parse(apexFrame(JSON.stringify({actions:keys,dt,...drive})));
const log=[];
function test(name,fn){
  let state=fn();log.push(name+'  '+(state||'OK'));
}
const check=(ok,condition)=>{if(!ok)throw Error(condition)};
test('Red lights / manual start / ERS / incident / undo',()=>{
  apex.init({mode:'time'});
  const a=input(['prepare','modes','start'],.2,{gas:1});
  for(let j=0;j<8;j++)input([],.2,{gas:1});
  check(!r.me.v&&r.me.rpm>9500,'stationary warmup');
  for(let j=0;j<18;j++)input([],.2,{gas:1,boost:true});
  check(r.me.v>23&&r.me.boost&&r.me.power<.99,'manual ERS');
  const t=r.time;
  r.me.damage.body=.935;
  const incident=input([],.02,{gas:1});
  check(incident.state==='retiring'&&incident.voice.includes('retire'),'incident');
  const undo=input(['R'],.02);
  check(undo.state==='running'&&!r.me.retired&&r.time<t-1.5&&r.me.damage.body===0,'car not restored');
  return 'rewound '+(t-r.time).toFixed(2)+'s';
});
test('Rain puncture / restore / audio / weather rewind',()=>{
  apex.init({mode:'time',options:{weather:'dynamic',pattern:'clearing',compound:'wet'}});
  r.state='running';r.count=0;
  for(let j=0;j<14;j++)input([],.1,{gas:1});
  const t=r.climate.tick;
  r.me.wheels[1].wear=1;
  let info=input([],.05);
  check(info.voice.includes('puncture')&&info.voice.includes('88')&&info.cars[0].wheels[1][8]===1,'puncture speech or mesh state');
  info=input([],.2,{rewind:true});
  check(!info.cars[0].wheels[1][8]&&r.climate.tick<t&&r.climate.grid instanceof Float32Array,'tyre and field not restored');
});
test('Le Mans soft forecast / manual cancellation / no repeat',()=>{
  apex.init({mode:'race',options:{track:'sarthe',compound:'soft',opponents:0,laps:2}});
  r.state='running';r.count=0;r.me.s=12080;r.me.wheels[3].wear=.49;
  const info=input([],.02);
  check(r.me.pit.planned&&r.me.pit.riskWheel===3&&r.me.pit.next==='medium'&&info.voice.includes('forecast'),'missed 95% threshold');
  input(['B']);for(let j=0;j<20;j++)input([],.1);
  check(!r.me.pit.planned&&r.me.pit.cancelled===0,'repeated forecast');
});
test('Pit service / wing / rear traffic / safe exit on three layouts',()=>{
  let values=[];
  for(const [track,L,commit] of [['spa',7004,402],['sarthe',13626,785],['daytona',4023,560]]){
    apex.init({mode:'race',options:{track,laps:3,opponents:1,manual:false,wear:false}});
    r.state='running';r.count=0;r.time=126;
    let c=r.me,other=r.cars[1];
    c.s=L-commit-.07;c.v=29;c.damage.front=1;c.wheels[0].flat=true;
    other.s=815;other.finish=1;
    input(['V','B']);
    for(let i=0;i<11000&&c.pit.stage!=='box';i++)r.step({gas:1,brake:0,steer:0});
    check(c.pit.stage==='box'&&c.pit.replacingWing,'did not enter box '+track);
    while(c.pit.stage==='box')r.step({gas:1,brake:0,steer:0});
    check(!c.damage.front&&c.compound==='hard'&&!c.wheels.some(w=>w.flat)&&c.pit.count===1,'pit service '+track);
    const parked=c.s;
    other.finish=0;other.s=c.s-17;other.v=22;other.x=c.x-(track==='daytona'?-5.87:5.87);other.pit.stage='lane';
    r.step({gas:1,brake:0,steer:0});input(['X']);
    check(c.pit.stage==='waiting'&&c.s===parked&&c.v===0,'release conflict '+track);
    other.finish=1;
    for(let i=0;i<12700&&c.pit.stage;i++)r.step({gas:1,brake:0,steer:0});
    check(!c.pit.stage&&c.s>L+250,'exit failed '+track);
    values.push(track+' '+Math.round(c.s-L)+'m');
  }
  return values.join(', ');
});
test('Complete assisted Daytona time trial / record boundaries and reload',()=>{
  apex.init({mode:'time',options:{vehicle:'mustang',number:22,manual:false,laps:1,track:'daytona'}});
  let info=input(['prepare','modes','start']),profile;
  for(let k=0;k<1000&&info.state!=='finished';k++){
    info=input([],.1,{gas:r.me.v<68?1:0,brake:r.me.v>71?.2:0});
    if(info.profile)profile=info.profile;
  }
  check(info.state==='finished'&&info.recordSet&&profile&&info.summary.sectors.length===3&&r.me.s===4023,'time trial result');
  const time=info.summary.fast;
  apex.init(profile);check(input().best===time,'saved time');
  apex.init({...profile,options:{...profile.options,weather:'rain'}});check(!input().best,'wet and dry records must remain separate');
  apex.init({...profile,options:{...profile.options,tuning:{sim:true}}});check(!input().best,'sim records must be separate');
  return time.toFixed(3)+'s';
});
test('Lap radio / blue flag / timing order',()=>{
  apex.init({options:{opponents:3,laps:4}});
  r.state='running';r.count=0;
  r.cars.forEach((c,i)=>{c.s=1000+i*50;c.lastLap=101.24+i*.4});
  r.me.s=1060;
  let a=input(['Tab','5']);
  check(a.order.length===4&&a.order[2].id===0&&a.subtitle.includes('后车')&&a.subtitle.includes('前车')&&a.subtitle.includes('领跑车'),'TR5');
  r.me.s=1200;check(input(['5']).subtitle.startsWith('你是第一名'),'leader');
  r.cars[2].s=7004+1170;r.cars[2].v=70;r.me.v=42;
  a=input([],.016);check(a.blue&&a.voice.includes('blue'),'blue flag');
});
return log.join('\n');
})()
