// Short races for the interactive screening room. Only the grid and driver's
// inputs are directed. The regular 120 Hz race decides the pass and finish.
const scenes=[
  {cam:2,time:20,ticks:780,options:{tow:true,dirty:true,line:'all'},
    player:[1420,0,81,7,10500],opponent:[1443,0,76,7]},
  {cam:0,time:9,ticks:526,options:{track:'daytona',level:'pro',light:'sunset',number:22,vehicle:'mustang',laps:1},
    player:[856,2,80,5,6200],opponent:[858.3,-.94,78,5]},
  {cam:0,time:182,ticks:680,options:{track:'sarthe',level:'normal',number:51,vehicle:'499p',laps:1},
    player:[13364,.4,34,5,6200],opponent:[13380.55,0,35,5]}
];
export const sceneCount=scenes.length;
export function openMoment(id,home,reset,race){
  const spec=scenes[id];
  reset('race',{manual:false,opponents:1,compound:'soft',...spec.options});
  race.state='running';race.count=0;race.time=spec.time;
  if(id===2)race.sectors=[34.8,104.5];
  const place=(car,[s,x,v,gear,rpm])=>Object.assign(car,{s,x,v,gear,aim:x,rpm:rpm??car.rpm});
  place(race.me,spec.player);place(race.cars[1],spec.opponent);
  return {id,drive:false,tick:0,limit:spec.ticks,home,autoCam:true,cam:spec.cam};
}
export function takeControl(m,race){
  m.drive=true;m.autoCam=false;
  race.options.manual=m.home.options.manual;
  if(race.state==='paused')race.pause();
}
export function directedInputs(m){
  const f=Math.floor(m.tick/2),straight=m.id===0;
  return {gas:straight&&f<106?0.74:1,brake:0,boost:!straight||f>=106,
    steer:!straight?0:f>=106&&f<139?0.436:f>=244&&f<277?-0.436:0};
}
export function advanceMoment(m,race){
  const f=++m.tick/2;
  if(m.autoCam){
    if(m.id===0)m.cam=race.rank===1?0:f>=129?1:2;
    else if(m.id===1)m.cam=f>=92&&f<152?4:0;
    else m.cam=f>=214?3:f>=129?1:0;
  }
  const ended=['finished','retired'].includes(race.state)||
    (race.state!=='retiring'&&m.tick>=(m.drive&&m.id===2?1440:m.limit));
  if(ended&&race.state==='running')race.pause();
  return ended;
}
// Official lap positions stop at the line. The other car continues to coast
// on screen, so the metre display needs the same post-finish displacement.
export const finishRunout=(c,time)=>c.id&&c.finish?(time-c.finish)*c.v:0;
export function momentView(m,race){
  if(!m)return;
  const us=race.me,other=race.cars[1];
  const gap=us.finish&&other.finish?us.finish-other.finish:null;
  return {id:m.id,drive:m.drive,progress:Math.min(1,m.tick/(m.id===2?574:m.limit)),
    advantage:us.s-other.s-finishRunout(other,race.time),gap,autoCam:m.autoCam,elapsed:m.tick/120};
}
