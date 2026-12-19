import {qualifyingField,qualifyingReset,startQualifying,qualifyGreen,qualifyingCrossing,invalidateLap,qualifyingTraffic,trafficPace,settleQualifying} from './qualifying.js';
import {releaseVelocity,carContact,exchangeMomentum} from './slide.js';
import {advisory} from './grip-guide.js';
import {clearRunningGear} from './formula.js';
import {thermalStep,coolingSystem,coolingJob} from './failures.js';
import {inService,aeroSetting} from './chassis.js';
import {primeWater,carryWater} from './water-film.js';
import {locateWheels,advanceCasing,coastWheel} from './ground.js';
import {actuate} from '../Tools/wing.mjs';import {engineDisplay} from '../Tools/dynamics.mjs';
import {LEN,route,mod,frame,clamp,lerp,splits,nextTurn,corners,circuit,circuits,onCircuit,useCircuit,halfRoad} from './track.js';
import {waterAt,patterns,createClimate,advanceClimate,applyClimate,lights} from './conditions.js';
import {chassis,hit,frontEfficiency,advanceVehicle,pursuit,LIMIT,tyres,damageLevel,AERO,tyreGrip,weatherNames,roadGrip,paceBand,paceGrip,waterGrip,rainTyre} from './physics.js';
import {pitEntry,pitCommit,pitState,service,approachPit,pitSteeringMargin,forecastStop,tyreWearRate,weatherStop,strategyTyre,weatherWindow,tyreFamily} from './pit.js';
import {Flashback} from './flashback.js';
import {qualifyingLine,planForModel,guideScale,offset} from './sprint.js';
import {CUTSCENE,retireIfNeeded,runOut} from './retirement.js';
import {spec,roster,selection,vehicles} from './vehicles.js';
import {followStar,starPlan} from './optimal.js';
export {LIMIT} from './physics.js';

export const STEP=1/120, START=2.6;
export const grid=Array.from({length:11},(_,i)=>[i%2?3.1:-3.1,12+9*i]);
export const levels={
  easy:{name:'新手',pace:.72,gas:.77,pass:2.5,line:.68,brake:16,boost:false},
  normal:{name:'标准',pace:.848,gas:.91,pass:3.3,line:.93,brake:20,boost:false},
  pro:{name:'专业',pace:.957,gas:1,pass:4.1,line:1.08,brake:23,boost:true},
  ace:{name:'神手',pace:1,gas:1,pass:4.6,line:1.16,brake:28,boost:true}
};
export const practiceMinutes=[5,10,15,20,30,45,60,90];
export const defaults={pattern:'shower',weather:'clear',line:'off',track:'spa',manual:true,level:'normal',compound:'medium',laps:3,opponents:5,wear:true,tow:true,dirty:true,damage:true,vehicle:'ferrari',number:16};
export function optionsFor(raw={}){
  const o={...defaults,...raw};
  if(o.weather==='drizzle'&&!Object.hasOwn(tyres,raw.compound))o.compound='inter';
  const int=(n,min,max,fallback)=>Number.isInteger(n)?clamp(n,min,max):fallback;
  return {...selection(raw),qualFormat:o.qualFormat==='full'?'full':'short',light:lights.includes(o.light)?o.light:'auto',pattern:Object.hasOwn(patterns,o.pattern)?o.pattern:'shower',weather:Object.hasOwn(weatherNames,o.weather)?o.weather:'clear',line:['all','corners','off'].includes(o.line)?o.line:'off',track:Object.hasOwn(circuits,o.track)?o.track:'spa',manual:o.manual!==false,level:Object.hasOwn(levels,o.level)?o.level:'normal',
    compound:Object.hasOwn(tyres,o.compound)?o.compound:'medium',
    minutes:practiceMinutes.includes(o.minutes)?o.minutes:15,laps:int(o.laps,1,20,3),opponents:int(o.opponents,0,grid.length,5),
    wear:o.wear!==false,tow:o.tow!==false,dirty:o.dirty!==false,damage:o.damage!==false};
}
export const gapTo=(a,b)=>mod(b.s-a.s+LEN/2)-LEN/2;
export function wake(driver,cars,options){
  let strength=0;
  if(driver.v>14&&!driver.retired&&!driver.pit.stage&&(options.tow||options.dirty)){
    for(const other of cars){
      if(other===driver||other.finish||other.retired||other.pit.stage)continue;
      const d=gapTo(driver,other);
      if(d<5||d>105)continue;
      const lateral=Math.abs(other.x-driver.x)/(2.6+.022*d);
      if(lateral>=1||other.v<=14)continue;
      const v=clamp((Math.min(driver.v,other.v)-14)/38);
      strength=Math.max(strength,v*clamp(1-lateral*lateral)*Math.exp(-(d-5)/39));
    }
  }
  driver.tow=options.tow?strength*spec(driver).tow:0;
  driver.turbulence=options.dirty?strength:0;
}
export const REDLINE=vehicles.ferrari.redline, IDLE=vehicles.ferrari.idle;
export function drive(speed,model=vehicles.ferrari){
  const gears=model.gears;
  const kmh=speed*3.6;
  let gear=1;
  while(kmh>gears[gear-1]&&gear<gears.length)gear++;
  const low=gears[gear-2]||0;
  const high=gear===gears.length?(model.category==='f1'?390:model.max*1.052):gears[gear-1];
  const f=clamp((kmh-low)/(high-low));
  return {gear:kmh<1?'N':gear,rpm:gear===1?lerp(.15,1,f):lerp(.62,1,f)};
}
// With the clutch open the engine can rev freely even though wheel speed is zero.
function engine(c,dt,stagingTime=null){
  const free=stagingTime!==null;
  const model=spec(c),{gear,rpm}=drive(c.v,model);
  const ratio=model.redline/REDLINE;
  let target;
  if(free){
    const t=stagingTime;
    const warmup=model.idle+ratio*(2100*clamp(t*2)+1100*Math.sin(t*5.9)**2);
    const launch=ratio*(11000+290*Math.sin(t*17)+145*Math.sin(t*37));
    target=lerp(warmup,launch,c.gas);
  }else{
    const slip=c.gas*Math.max(0,1-c.v/24);
    target=Math.max(model.idle+slip*4400*ratio,rpm*model.redline);
  }
  c.gear=free?1:gear;
  const response=free?(target>c.rpm?5.7:8.8):(c.v<12?6.6:24);
  c.rpm=lerp(c.rpm,target,1-Math.exp(-response*dt));
}
function newCar(id,compound,entry){
  const [x,s]=id===0?[0,0]:grid[id-1];
  return {...entry,id,s,x,blue:null,lapMark:0,lastLap:0,aim:x,pit:pitState(compound),rpm:spec(entry).idle,gear:'N',retired:null,v:0,side:0,yaw:0,steer:0,brake:0,gas:0,acc:0,boost:false,power:spec(entry).hybrid?1:0,
    contact:0,shunt:0,finish:0,off:false,skid:0,stuck:0,...chassis(compound)};
}
function envelope(level,model,weather){
  const traction=roadGrip(weather);
  const speeds=new Float32Array(LEN);
  for(let i=0;i<LEN;i++){
    const curvature=Math.abs(route[i].k);
    const aeroCredit=traction*AERO*model.aero*model.grip*lerp(.86,1.43,clamp((.014-curvature)/.005));
    const reserve=model.category==='f1'?1:.94;
    const bank=-Math.sign(route[i].k)*route[i].bank;
    const available=traction*16.8*model.grip*Math.cos(bank)+9.81*Math.sin(bank);
    const effective=curvature*(Math.cos(bank)-traction*1.6*model.grip*Math.sin(bank));
    speeds[i]=Math.min(model.category==='f1'?94:model.speedLimit,Math.sqrt(available/Math.max(.0001,effective-aeroCredit)))*level.pace*reserve;
    if(circuit.id==='daytona')speeds[i]=model.speedLimit*Math.sqrt(traction)*(.67+.33*level.pace);
  }
  for(let i=LEN*2-1;i>=0;i--){
    const v=speeds[(i+1)%LEN];
    const grip=clamp(1-v*v*Math.abs(route[i%LEN].k)/(model.grip*(20+.005*v*v*model.aero)),.25,1);
    speeds[i%LEN]=Math.min(speeds[i%LEN],Math.sqrt(v*v+2*traction*grip*(level.brake*.77*model.brake+v*v*.0014*model.aero)));
  }
  return speeds;
}
const plans=new Map();
function planFor(level,model,weather){
  const key=level+'-'+model.key+'-'+weather;
  // 'ace' names the legacy demonstration object in the native table.
  // Competitors need a speed array even at the highest difficulty.
  const lookup=level==='ace'?(model.category==='f1'?'aceGrid':'pro'):level;
  if(!plans.has(key))plans.set(key,globalThis.apexPace?.(circuit.id,model.key,roadGrip(weather),LEN,lookup)||envelope(levels[level],model,weather));
  return plans.get(key);
}
let apexCurvature;
onCircuit(()=>{
  plans.clear();
  apexCurvature=corners.map(([s])=>Math.max(...route.slice(s-50,s+51).map(p=>Math.abs(p.k))));
});
function cornerSpeed(turn,c){
  const curvature=apexCurvature[turn[1]-1];
  const model=spec(c);
  if(curvature>.013)return Math.min(turn[4],Math.round(planFor('pro',model,paceBand(c))[turn[0]]*3.6));
  // A fast bend can require no braking. Account for damaged wings and a wake
  // instead of always showing the same vehicle-independent corner speed.
  const wing=Math.min(frontEfficiency(c),
    (1-.47*c.damage.rear)*(1-.18*c.turbulence))*(c.rig?aeroSetting(c.rig,model).volume:1);
  const mu=paceGrip(c)*c.wheels.reduce((sum,w)=>sum+tyreGrip(tyres[c.compound],w)*(c.rig&&!w.flat?w.inflation??1:1),0)*.25*.84*model.grip;
  const bank=-turn[3]*route[turn[0]].bank;
  const speed=Math.sqrt(9.81*(mu*Math.cos(bank)+Math.sin(bank))/Math.max(.0001,curvature*(Math.cos(bank)-mu*Math.sin(bank))-AERO*model.aero*mu*wing));
  return Math.min(model.max,Math.floor(speed*3.6));
}
// A car just behind on the road can be almost one or several laps ahead on time.
export function blueFlags(cars){
  let front=-Infinity,back=Infinity;
  for(const c of cars){if(c.s>front)front=c.s;if(c.s<back)back=c.s}
  if(front-back<LEN-110){for(const c of cars)c.blue=null;return}
  const active=c=>!c.finish&&!c.retired&&!c.pit.stage&&!c.off&&!c.blocked&&Math.abs(c.yaw)<1.3;
  for(const c of cars){
    const previous=c.blue;
    c.blue=null;
    if(!active(c))continue;
    for(const fast of cars){
      if(fast.s-c.s<LEN-110||!active(fast)||fast.v<8)continue;
      const gap=gapTo(fast,c),held=previous?.id===fast.id;
      if(gap< -6||gap>clamp(fast.v*(held?1.7:1.2),22,110)||fast.v<c.v-(held?7:1))continue;
      if(c.blue&&gap>=c.blue.gap)continue;
      const side=held?previous.side:Math.abs(c.x)>1?Math.sign(c.x):fast.x>0?-1:1;
      c.blue={id:fast.id,number:fast.number,gap,side,speed:fast.v};
    }
  }
}
export function recordCrossing(c,before,time,dt,shortStart){
  const line=(c.lapMark+1)*LEN;
  if(before>=line||c.s<line)return;
  const end=time-dt*(c.s-line)/(c.s-before);
  if(c.lapMark||!shortStart)c.lastLap=end-(c.crossedAt||0);
  c.crossedAt=end;c.lapMark++;
}
export class Race {
  constructor(mode='race',options={}){this.reset(mode,options)}
  reset(mode=this.mode,options=this.options,draw=null,transfer=null){
    this.mode=mode;
    this.options=optionsFor(options);
    useCircuit(this.options.track);
    this.star=mode==='star';this.demo=mode==='demo'||this.star;
    this.practice=mode==='practice';this.qualifying=mode==='qualifying';this.qual=null;
    this.sessionTime=this.practice?this.options.minutes*60:0;
    this.length=this.practice||this.qualifying?Infinity:this.demo?LEN:this.options.laps*LEN;
    this.stintPace=this.practice||this.qualifying?planForModel(spec(this.options),this.options.weather).time*1.25:0;
    this.rolling=mode==='race'&&(spec(this.options).category==='nascar'||circuit.id==='daytona'||
      (circuit.id==='sarthe'&&spec(this.options).category==='lemans'));
    this.startOffset=mode==='race'&&circuit.id==='sarthe'?144.1:0;
    const duration=!this.practice&&!this.qualifying&&this.options.weather==='dynamic'?planForModel(spec(this.options)).time*(this.length/LEN)*
      (this.demo?1:({easy:1.55,normal:1.31,pro:1.17,ace:1.07})[this.options.level]):0;
    this.climate=createClimate(this.options,this.practice?this.sessionTime:duration,draw);
    this.climate.sessionSeconds=this.sessionTime;
    this.climate.nominalLap=this.practice?this.stintPace:duration?duration/(this.length/LEN):0;
    const startTyre=this.climate.startTyre,wetGrid=startTyre!=='medium';
    if(!draw&&this.climate.sequence&&options.compound==null)this.options.compound=startTyre;
    this.cars=roster(this.options,this.qualifying?qualifyingField(this.options):mode==='race'?this.options.opponents+1:1).map((entry,id)=>{
      const chosen=id?(wetGrid?startTyre:['medium','hard','medium','soft'][id%4]):this.options.compound;
      const car=newCar(id,this.demo&&this.options.weather==='drizzle'?'inter':chosen,entry);
      car.weather=this.options.weather;
      applyClimate(car,this.climate);primeWater(car);
      car.s+=this.startOffset;
      if(this.rolling)car.s-=START*80/3.6;
      car.wearEnabled=this.options.wear;car.damageEnabled=this.options.damage;
      if(!this.demo)car.mechanical=coolingSystem();
      return car;
    });
    this.me=this.cars[0];
    if(this.demo){
      if(this.star){
        this.me.compound=wetGrid?startTyre:'soft';this.me.wearEnabled=false;
        this.solution=starPlan(spec(this.me),this.me.weather);followStar(this.me,0);
      }else this.me.v=planForModel(spec(this.me),paceBand(this.me)).speeds[0];
      engine(this.me,1);
    }
    this.state='ready';this.time=0;this.count=START;this.sectors=[];this.max=0;
    this.flash=0;this.impact=0;this.oldState='ready';this.rank=this.cars.length;
    this.brakingFor=0;this.recoveries=0;this.notice=0;this.lastHit=0;
    this.laps=[];this.lapStart=0;this.lastSplit=0;this.recentLap=0;
    this.history=new Flashback();this.podium=[];
    if(this.qualifying)qualifyingReset(this,transfer);
  }
  get remaining(){return Math.max(0,this.sessionTime-this.time)}
  get strategyLength(){
    if(!this.practice&&!this.qualifying)return this.length;
    const current=Math.floor(Math.max(0,this.me.s)/LEN);
    const remaining=this.remaining;
    // The chequered flag stops new laps, not a flying lap already in
    // progress. Include every line we can still cross before time expires.
    if(this.qual){
       const pace=this.me.q.best||this.stintPace;
       const distance=Math.max(0,this.me.s)/LEN;
       return Math.max(current+1,Math.ceil(distance+remaining/pace))*LEN;
    }
    return (current+Math.max(1,Math.ceil(remaining/this.stintPace)))*LEN;
  }
  finishPractice(){
    if(!this.practice||!['running','paused'].includes(this.state))return;
    this.state='finished';this.results=null;this.podium=[];this.flash=0;
    this.history.active=false;
  }
  get lap(){return Math.min(this.length/LEN,1+this.laps.length)}
  get lapTime(){return this.me.finish?this.laps.at(-1).time:this.time-this.lapStart}
  seekTurn(id){
    if(!this.demo||!corners[id-1])return;
    const paused=this.state==='paused',target=Math.max(0,corners[id-1][0]-(id<=4?202:260));
    this.reset(this.mode,this.options,this.climate.sequence);this.start();
    // Simulate to the requested approach to preserve speed, energy, and tyre history.
    while(this.me.s<target&&this.state==='running'&&this.time<490)this.step({gas:0,steer:0,brake:0});
    if(paused)this.pause();
  }
  rewindIncident(){
    if(!this.me.retired||!this.history.frames.length)return;
    // A tap returns far enough before impact to brake. Holding keeps scrubbing.
    const safeTime=this.time-1.6;
    while(this.history.frames.length>1&&this.history.frames.at(-1).time>safeTime)this.history.frames.pop();
    this.history.step(this,true);
    this.state='running';this.oldState='running';
  }
  togglePit(){
    if(this.demo||this.me.pit.stage||this.me.retired||this.state==='finished')return;
    const p=this.me.pit;
    p.planned=!(p.planned||p.strategyLap);
    p.strategyLap=0;p.activated=false;p.followLap=0;p.followTyre='';
    if(p.planned){
      p.cancelled=-1;
      if(!p.chosen){
        const proposed=weatherWindow(this.me,this.climate,this.time,this.strategyLength);
        if(proposed.laps===0&&proposed.next!==tyreFamily(this.me.compound))
          p.next=proposed.next==='dry'?(this.strategyLength-this.me.s>3*LEN?'hard':'medium'):proposed.next;
      }
    }else{
      // Clear a tyre attached to a cancelled strategy, but leave a driver's
      // explicit V/D-pad selection intact.
      if(p.planChoice){p.next=this.me.compound;p.chosen=false;p.planChoice=false}
      this.me.pit.queue=false;
      this.me.pit.wingRequested=false;
      this.me.pit.cancelled=Math.floor(this.me.s/LEN);
    }
  }
  cycleTyre(){
    if(this.me.pit.stage==='box'||this.me.retired||this.state==='finished')return;
    const list=Object.keys(tyres);
    this.me.pit.chosen=true;this.me.pit.planChoice=false;
    this.me.pit.next=list[(list.indexOf(this.me.pit.next)+1)%list.length];
  }
  start(){
    if(this.state!=='ready')return;
    if(this.qual)startQualifying(this);
    if(this.demo){this.state='running';this.count=0}
    else this.state='countdown';
  }
  pause(){
    if(this.state==='paused')this.state=this.oldState;
    else if(this.state==='running'||this.state==='countdown'){
      this.oldState=this.state;this.state='paused';
    }
  }
  recover(c=this.me){
    if(this.demo||this.state!=='running'||c.finish||c.retired||c.pit.stage)return;
    if(this.qual)invalidateLap(c,'复位');
    const lane=[0,-3.6,3.6,-6,6].find(x=>!this.cars.some(o=>o!==c&&!o.finish&&!o.retired&&
      gapTo(c,o)<8&&gapTo(c,o)>-14&&Math.abs(x-o.x)<2.4))??0;
    Object.assign(c,{x:lane,aim:lane,yaw:0,rate:0,side:0,lateral:0,shunt:0,v:0,steer:0,
      angle:0,acc:0,latAcc:0,off:false,blocked:false,stuck:0,contact:.3});
    releaseVelocity(c);
    if(c.rig&&spec(c).category==='f1')clearRunningGear(c,spec(c));
    if(!c.id){this.impact=0;this.recoveries++;this.notice=1.4}
  }
  get hint(){
    const c=nextTurn(mod(this.me.s));
    const d=mod(c[0]-this.me.s);
    const physical=this.me.rig&&spec(this.me).category==='f1';
    const target=physical?advisory(this.me,this.climate,c):cornerSpeed(c,this.me);
    if(physical){
       const guide=advisory(this.me,this.climate),speed=this.me.v;
       const approach=guide.at(this.me.s+6+speed*.21);
       return {c,d,target,slow:speed>approach+1.4&&speed*3.6>target+4};
    }
    const need=(this.me.v**2-(target/3.6)**2)/(48*paceGrip(this.me)*spec(this.me).brake);
    return {c,d,target,slow:(this.brakingFor===c[1]||d<need+this.me.v*.43+22)&&this.me.v*3.6>target+6};
  }
  step(input,dt=STEP){
    if(this.me.retired&&input.rewind){this.rewindIncident();return}
    if(this.state==='retiring'){
      this.advanceField(null,dt);
      if(this.me.retired.elapsed>=CUTSCENE)this.state='retired';
      return;
    }
    if(this.state==='countdown'){
      this.count-=dt;
      this.me.gas=clamp(input.gas||0);
      if(this.rolling){
        for(const c of this.cars){
          c.v=80/3.6;c.s=this.startOffset+(c.gridS??(c.id?grid[c.id-1][1]:0))-Math.max(this.count,0)*c.v;
          advanceCasing(c,dt);for(const w of c.wheels)coastWheel(w,c.v*dt);
        }
        engine(this.me,dt);
      }else engine(this.me,dt,START-this.count);
      if(this.count>1e-7)return;
      this.state='running';this.count=0;
      if(this.qual)qualifyGreen(this);
    }
    if(this.state!=='running')return;
    if(!this.qual?.waiting&&this.history.step(this,!!input.rewind))return;
    if(this.practice){
       if(this.remaining<1e-9){this.time=this.sessionTime;this.finishPractice();return}
       dt=Math.min(dt,this.remaining);
    }
    this.time+=dt;this.impact=Math.max(0,this.impact-dt*2.5);
    this.flash=Math.max(0,this.flash-dt);this.notice=Math.max(0,this.notice-dt);
    this.advanceField(input,dt);
    if(this.qual){
      const c=this.me;
      this.max=Math.max(this.max,c.v*3.6);
      if(!c.q.done&&!c.retired){
        const target=this.hint;
        this.brakingFor=target.slow?target.c[1]:0;
        if(c.q.phase==='hot'&&!c.pit.stage&&this.sectors.length<2&&
          mod(c.s)>=splits[this.sectors.length]){
           const value=this.time-c.q.began;
           this.lastSplit=value-(this.sectors.at(-1)||0);
           this.sectors.push(value);this.flash=2.4;
        }
      }
      settleQualifying(this);
      return;
    }
    if(this.me.retired){
      this.state='retiring';this.rank=null;this.flash=0;
      return;
    }
    const p=this.me,warning=this.hint;
    this.brakingFor=warning.slow?warning.c[1]:0;
    const priorRank=this.rank;
    this.rank=1+this.cars.slice(1).filter(c=>!c.retired&&(c.finish?(!p.finish||c.finish<p.finish):c.s>p.s)).length;
    // A close, clean pass prompts a short reaction. Keep the impulse in the
    // car snapshot so rolling back the manoeuvre also unwinds the sound.
    p.cheer=Math.max(0,(p.cheer||0)-dt*.41);
    if(this.rank<priorRank&&this.time>1.15&&p.v>12&&!p.pit.stage&&this.cars.some(o=>
       o.id&&!o.retired&&!o.pit.stage&&p.s>=o.s&&p.s-o.s<3.1&&Math.abs(o.x-p.x)<8.7))
      p.cheer=this.rank===1?1:.84;
    this.max=Math.max(this.max,p.v*3.6);
    if(p.s>=this.laps.length*LEN+splits[this.sectors.length]){
      const end=p.finish||this.time;
      const current=end-this.lapStart;
      this.lastSplit=current-(this.sectors.at(-1)||0);
      this.sectors.push(current);this.flash=2.4;
      if(this.sectors.length===3){
        this.laps.push({time:current,sectors:this.sectors});
        this.recentLap=end;
        if(!p.finish){this.sectors=[];this.lapStart=end}
      }
    }
    if(this.practice&&this.remaining<1e-7){
      this.time=this.sessionTime;this.finishPractice();
    }else if(p.finish){
      this.state='finished';
      this.results=this.classify();this.partials();
    }
  }
  advanceField(input,dt){
    advanceClimate(this.climate,this.time,this.cars,offset);
    if(this.qual)qualifyingTraffic(this);
    else if(this.cars.length>1&&this.length>LEN)blueFlags(this.cars);
    for(const c of this.cars)if(!c.finish)wake(c,this.cars,this.options);
    for(const car of this.cars){
      if(car.finish)continue;
      if(this.qual&&this.time<car.q.release)continue;
      advanceCasing(car,dt);
      applyClimate(car,this.climate);actuate(car,spec(car),dt,car.id||this.demo?null:input);
      if(this.star){followStar(car,this.time);locateWheels(car,spec(car),this.climate);engine(car,dt);continue}
      if(!this.demo)thermalStep(car,dt);
      retireIfNeeded(car,this.time);
      if(car.retired){runOut(car,dt);continue}
      if(!car.id&&car.pit.strategyLap&&!car.pit.stage&&1+Math.floor(car.s/LEN)>=car.pit.strategyLap){
        car.pit.planned=true;car.pit.strategyLap=0;car.pit.activated=true;
      }
      if(!this.demo&&(this.climate.dynamic||car.water||rainTyre(car.compound)))
        weatherStop(car,this.climate,this.time,this.strategyLength);
      const before=car.s;
      if(car.pit.stage){
        service(car,dt,this.cars);
        if(car.rig)inService(car,spec(car),tyres[car.compound],dt);
        locateWheels(car,spec(car),this.climate);
        if(['lane','box','in','out','waiting'].includes(car.pit.stage))
          for(const t of car.wheels)t.surface='apron';
      }else{
        const command=car.id?this.robot(car,dt):input;
        if(!car.id&&!this.options.manual){
          const boundary=halfRoad-.75,gate=Math.max(boundary,pitSteeringMargin(car.s));
          car.aim=clamp(car.aim+input.steer*dt*Math.min(13,car.v*.34),
            circuit.side<0?-gate:-boundary,circuit.side>0?gate:boundary);
          if(car.off&&!input.steer)car.aim*=Math.exp(-dt*2);
        }
        const guided=this.demo||!this.qual&&car.id&&!car.rig&&this.options.level==='ace';
        const sample=guided?null:frame(car.s);
        const angle=!guided&&(car.id||!this.options.manual)?pursuit(car,car.aim,sample):null;
        const impact=guided?qualifyingLine(car,this.cars,dt,!!this.demo,this.climate):
            advanceVehicle(car,command,dt,angle,this.climate,sample);
        if(!car.id&&impact){this.impact=impact;this.lastHit=this.time}
        if(impact)retireIfNeeded(car,this.time);
        if(car.retired)continue;
        if(!car.id&&!this.demo)forecastStop(car,this.strategyLength,this.startOffset,this.climate,this.time);
        if(mod(car.s)>=pitCommit&&mod(before)<pitEntry&&car.s>before){
          if(car.id&&mod(before)<pitCommit&&car.s<this.length-LEN){
            const wear=Math.max(...car.wheels.map(t=>t.wear));
            let urgent=coolingJob(car)||car.wheels.some(t=>t.flat)||wear>.87||car.damage.front>.4||car.wheels.some(t=>t.damage>.4);
            // Bank a first valid time. A routine change just before the line
            // can otherwise waste the only flying lap on a long circuit.
            let routine=!!car.pit.weatherChoice||wear>(car.compound==='soft'?.39:.49);
            if(this.qual){
              const pace=car.q.best||this.stintPace;
              const needOutLap=this.remaining<pace+60;
              // A new flyer may extend past the flag. Once a time is on
              // the board, avoid committing to it on a failing set.
              const toLine=LEN-mod(car.s);
              const stint=car.s-(car.pit.count?car.pit.fitAt:this.startOffset);
              if(car.wearEnabled&&car.q.best&&stint>LEN*.45&&this.remaining>toLine/LEN*pace){
                urgent||=car.wheels.some(w=>w.wear+(toLine+LEN)*tyreWearRate(car,w,stint)>=.95);
              }
              const cleanRun=car.q.phase==='hot'&&!car.q.invalid;
              if(needOutLap||cleanRun&&(!car.q.best||!car.pit.weatherChoice))routine=false;
            }
            car.pit.planned=urgent||routine;
            car.pit.next=car.pit.weatherChoice||strategyTyre(car,this.climate,this.time,this.length);
          }
          if(car.pit.planned)approachPit(car,this.cars,this.time);
        }
        if(!car.id&&!this.demo&&!car.pit.stage&&!car.pit.queue&&car.s>before&&mod(car.s)>pitEntry)
          approachPit(car,this.cars,this.time);
      }
      if(this.qual)qualifyingCrossing(this,car,before,dt);
      else recordCrossing(car,before,this.time,dt,this.startOffset);
      if(car.id&&!car.pit.stage&&car.wheels.some(t=>t.flat)&&car.s<this.length-LEN)car.pit.planned=true;
      if(!car.id)engine(car,dt);
      if(!car.id||car.rig)engineDisplay(car,spec(car));
      if(car.s>=this.length){
        car.finish=this.time-dt*(car.s-this.length)/Math.max(1e-6,car.s-before);
        car.s=this.length;
      }
      if(car.id&&!car.pit.stage){
        car.stuck=(car.v<2&&!car.pit.queue)?car.stuck+dt:0;
        if(car.stuck>2.25)this.recover(car);
      }
    }
    for(const car of this.cars)if(!car.finish)carryWater(car,this.cars,dt);
    for(let i=1;i<this.cars.length;i++)for(let j=0;j<i;j++)this.collide(this.cars[i],this.cars[j]);
  }
  partials(){const update=this.results.next();this.podium=update.value;if(update.done)this.results=null;}
  *classify(){
    // Run the outstanding podium places to the line without changing the player's clock.
    const sim=Object.create(Race.prototype);
    sim.state='running';sim.climate=structuredClone(this.climate);sim.startOffset=this.startOffset;
    sim.cars=structuredClone(this.cars);sim.me=sim.cars[0];
    sim.options=this.options;sim.time=this.time;sim.length=this.length;
    const wanted=Math.min(3,sim.cars.length);let next=0;
    while(sim.time<this.time+185&&sim.cars.filter(c=>c.finish).length<wanted&&sim.cars.some(c=>!c.finish&&!c.retired)){
      sim.time+=STEP;sim.advanceField(null,STEP);if(++next===4){next=0;yield sim.cars.filter(c=>c.finish).sort((a,b)=>a.finish-b.finish).slice(0,3).map(c=>({id:c.id,finish:c.finish,vehicle:c.vehicle,number:c.number}));}
    }
    return sim.cars.filter(c=>c.finish).sort((a,b)=>a.finish-b.finish).slice(0,3)
      .map(c=>({id:c.id,finish:c.finish,vehicle:c.vehicle,number:c.number}));
  }
  robot(c,dt){
    const i=Math.floor(c.s),pos=mod(i),k=route[mod(i+13+Math.round(c.v*.14))].k;
    const config=levels[this.options.level];
    const skill=.916+.08*(c.id/Math.max(1,this.cars.length-1));
    let aim=clamp(k*132,-2.15,2.15)*config.line+Math.sin(c.s*.008+c.id*4)*.47;
    aim=lerp((c.id%2?-1:1)*3.1,aim,clamp((c.s-73)/128));
    const band=paceBand(c),wetTyre=rainTyre(c.compound);
    let v=planFor(this.options.level,spec(c),band)[mod(pos+Math.round(c.v*.14))]*skill;
    if(wetTyre||c.water>.04){
      // Look ahead for standing water or a drying patch. Hot treaded tyres
      // have less reserve on a dry racing line even before the next stop.
      const film=waterAt(this.climate,c.s+c.v*.69,aim);
      const usable=Math.min(paceGrip(c),waterGrip(c.compound,film,c.v));
      let care=wetTyre&&c.water<.32?.89:.97;
      if(c.rig){
         // Plan for the worn set while a track crosses over from dry to
         // wet or back. This only applies to AI-controlled pedal requests.
         const loss=clamp((.86-usable)/.31);
         const wear=c.wheels.reduce((p,t)=>Math.max(p,t.wear),0);
         const critical=loss*clamp((wear-.28)/.44);
         const bend=clamp(Math.max(Math.abs(k),Math.abs(route[mod(i+Math.round(.89*c.v))].k))*c.v*c.v/16.);
         care*=1.-.18*critical*(.34+.66*bend);
      }
      v*=care*Math.min(1,guideScale(c)*Math.sqrt(usable/band));
    }
    // Leave space for overlapping front wings and avoid crossing the path
    // of a car already alongside. These limits apply to the AI target only.
    // Qualifying includes mixed hot and in/out laps. The overlap corridor
    // also applies to AI cars on the less expensive tyre model.
    const physical=!!c.rig||!!this.qual;
    const corner=physical?clamp(Math.abs(k)*c.v*c.v/(17+.0046*c.v*c.v)):0;
    let aisleLeft=-5.1,aisleRight=5.1,traffic=0,hazard=false;
    const easeOff=this.qual&&circuit.id==='daytona'&&c.q.phase!=='hot';
    for(const other of this.cars){
      if(other===c||other.finish||other.retired?.elapsed>=CUTSCENE||other.pit.stage)continue;
      const gap=gapTo(c,other);
      const closing=Math.max(0,c.v-other.v);
      if(physical&&Math.abs(gap)<10.2+.64*Math.max(0,Math.sign(gap)*(c.v-other.v))){
        const dx=other.x-c.x;
        if(Math.abs(dx)>1.15){
          const edge=other.x+clamp((other.side||0)*.14,-.48,.48);
          const room=2.89+corner*.37;
          if(dx>0)aisleRight=Math.min(aisleRight,edge-room);
          else aisleLeft=Math.max(aisleLeft,edge+room);
        }
        if(gap> -4.8)traffic=1;
      }
      if(gap>12+c.v*config.pass*.12+closing*.91||gap< -5.6)continue;
      if(physical&&gap>0){
        traffic=Math.max(traffic,clamp((25+closing*.7-gap)/19));
        const across=other.x-c.x;
        const projected=across+clamp((other.side-c.side)*.36,-2,2);
        if(Math.min(Math.abs(across),Math.abs(projected))<2.72&&gap<11+.22*c.v+closing*.81){
          const spacing=7.3+corner*1.6;
          hazard=true;
          v=Math.min(v,Math.max(0,other.v+.74*(gap-spacing)-closing*.18));
        }
      }
      if(Math.abs(other.x-aim)<2.76&&gap>0){
        const side=other.x>3?-1:other.x< -3?1:c.x>other.x?1:-1;
        aim=clamp(other.x+side*3.12,-5.1,5.1);
      }
      if(gap>0&&gap<16+closing*.5&&Math.abs(other.x-c.x)<2.35)v=Math.min(v,other.v+gap-7);
    }
    if(this.qual){
      ({aim,v}=trafficPace(this,c,aim,v));
    }else if(c.blue){
      const alongside=this.cars.some(o=>o!==c&&!o.finish&&!o.retired&&!o.pit.stage&&Math.abs(gapTo(c,o))<7);
      aim=alongside?c.x:c.blue.side*Math.min(4.45,halfRoad-1.65);
      v=Math.min(v,Math.max(8,c.blue.speed*.78));
    }else{
      const slow=this.cars.find(o=>o.blue?.id===c.id&&o.blue.gap>4);
      if(slow)aim=-slow.blue.side*2.1;
    }
    if(physical&&!c.blue){
      aim=aisleLeft<=aisleRight?clamp(aim,aisleLeft,aisleRight):clamp(c.x,-5,5);
      // Reserve some lateral force when turning in traffic or following a
      // strong wake. A worn set cannot match the dry fresh-tire plan.
      const reserve=1-corner*(.066*traffic+.071*c.turbulence);
      if(!wetTyre&&c.water<=.04){
        const remaining=c.wheels.reduce((total,w)=>total+tyreGrip(tyres[c.compound],w)*(w.inflation??1),0)/(4*1.96);
        v*=1-corner*clamp(1-Math.sqrt(remaining),0,.31);
      }
      v*=reserve;
    }
    if(c.damage.front||c.damage.nose||c.damage.rear)v*=1-.265*c.damage.front-.1*(c.damage.nose||0)-.14*c.damage.rear;
    if(c.wheels.some(t=>t.flat))v=Math.min(v,24);
    if(this.qual){
       // Hold a stable line while another car clears the axle. The racing
       // target is a moving point in metres, not a steering step.
       const slope=easeOff&&!hazard?clamp(3.35-.024*c.v,1.55,2.4):clamp(6.45-c.v*.042,2.8,5.6);
       const margin=circuit.id==='daytona'?3.95:halfRoad-1.85;
       const bounded=clamp(aim,-margin,margin);
       const requested=lerp(c.aim,bounded,1-Math.exp(-dt*config.pass));
       c.aim=clamp(requested,c.aim-dt*slope,c.aim+dt*slope);
    }else c.aim=lerp(c.aim,aim,1-Math.exp(-dt*config.pass));
    if(c.off)v=Math.min(v,13);
    const boost=(!this.qual||c.q.phase==='hot')&&spec(c).manualERS&&config.boost&&c.v>46&&Math.abs(k)<.0014&&v>c.v+4;
    const gasLimit=wetTyre||c.water>.04?clamp(.54*paceGrip(c)+c.v*.014,.39,1):1;
    // Roll down to the inside lane under light pedal pressure. On a
    // banked oval, braking hard while changing lines can unload the rear
    // axle. Immediate hazards retain the driver's full braking authority.
    const limit=easeOff&&!hazard&&!c.off?.105:c.blue&&v>=c.blue.speed*.77?.23:1;
    return {gas:clamp((v-c.v)*.92)*config.gas*gasLimit,brake:clamp((c.v-v)*.52,0,limit),boost:!c.blue&&boost};
  }
  collide(a,b){
    if(a.finish||b.finish)return;
    if(a.retired&&b.retired||a.retired?.elapsed>=CUTSCENE||b.retired?.elapsed>=CUTSCENE)return;
    if((a.retired||b.retired)&&(a.pit.stage||b.pit.stage))return;
    if(a.pit.stage&&b.pit.stage)return; // Managed by the through-lane queue and reserved stalls.
    if(a.pit.stage||b.pit.stage){
      const pit=a.pit.stage?a:b,track=pit===a?b:a;
      if(pit.x*circuit.side>12.95||pit.pit.stage==='lane'||(pit.pit.stage==='entry'&&mod(pit.s)>=pitEntry+43))return;
      const d=gapTo(pit,track);
      if(Math.abs(d)<6.3&&Math.abs(track.x-pit.x)<2.65){
        track.x=clamp(pit.x+(track.x>pit.x?2.65:-2.65),-LIMIT,LIMIT);
        if(Math.abs(track.x-pit.x)<2.3)track.x=pit.x-2.65;
        track.shunt=track.x<pit.x?-2:2;
      }
      return;
    }
    const across=a.x-b.x;
    if(Math.abs(across)>5.75)return;
    const along=gapTo(b,a);
    if(Math.abs(along)>5.75)return;
    const touch=carContact(a,b,along,across);
    if(!touch)return;
    const speed=touch.closing;
    // Record damage before the impulse so debris starts at impact speed.
    if(speed>0){
      if(!a.retired&&a.contact<=0)hit(a,touch.a[0],speed,touch.a[1]);
      if(!b.retired&&b.contact<=0)hit(b,touch.b[0],speed,touch.b[1]);
    }
    exchangeMomentum(a,b,touch);
    if(speed>1){
      retireIfNeeded(a,this.time);retireIfNeeded(b,this.time);
      if(!a.id&&a.contact<=0||!b.id&&b.contact<=0){this.impact=clamp(.21+speed*.023);this.lastHit=this.time}
      a.contact=Math.max(a.contact,.25);b.contact=Math.max(b.contact,.25);
    }
  }
}
