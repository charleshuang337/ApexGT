// Split qualifying. Every entrant drives its own car through the 120 Hz
// solver. Only an interpolated start/finish crossing can create a lap time.
import {LEN,halfRoad,circuit,mod,clamp} from './track.js';
import {stall,stallOffset,strategyTyre} from './pit.js';
import {offset} from './sprint.js';
import {spec} from './vehicles.js';
export const phases={out:'出场圈',hot:'飞驰圈',cool:'冷却圈',pit:'维修区',done:'已收车'};
export function qualifyingField(options){
  return clamp(options.opponents+1,4,12);
}
export function qualifyPlan(options){
  const n=qualifyingField(options);
  const counts=[n,Math.min(n-1,Math.round(n*16/22)),Math.max(2,Math.ceil(n*10/22))];
  const minutes=options.qualFormat==='full'?[18,15,13]:options.track==='sarthe'?[9,8,7]:[6,5,4];
  return {counts,minutes};
}
// A retirement keeps its time in the results but can never occupy a place
// on the next grid. Ties use posted time at displayed millisecond precision.
export const qualifyingOrder=r=>r.cars.slice().sort((a,b)=>
  Number(!!a.retired)-Number(!!b.retired)||
  (Math.round(a.q.best*1000)||Infinity)-(Math.round(b.q.best*1000)||Infinity)||(a.q.posted||Infinity)-(b.q.posted||Infinity)||a.q.seed-b.q.seed);
const row=c=>({id:c.id,slot:c.q.slot,number:c.number,vehicle:c.vehicle,phase:c.q.done?'done':c.pit.stage?'pit':c.q.phase,
  best:c.q.best,posted:c.q.posted,last:c.q.last,valid:c.q.lastValid,laps:c.q.completed,invalid:c.q.invalid,retired:!!c.retired});
export function qualifyingReset(r,transfer){
  const {counts,minutes}=qualifyPlan(r.options);
  const round=transfer?.round??1,seconds=minutes[round-1]*60;
  if(transfer){
    r.time=transfer.time;
    r.climate=transfer.climate;
    const entrants=r.cars;
    r.cars=transfer.seeds.map(i=>entrants[i]);
    r.me=r.cars[0];
  }
  const field=r.cars.length;
  const cutoff=round===3?field:Math.min(field,counts[round]);
  r.qual={round,counts,minutes,cutoff,start:r.time,end:r.time+seconds,budget:seconds,short:r.options.qualFormat!=='full',
    waiting:false,finished:false,trafficAt:-1,clockFlag:false,cutNotice:0,firstCall:false,radioAt:-100,
    archives:transfer?.archives||[],prior:transfer?.prior||[],nextRank:0,leader:0,hotLeft:0,flagAt:0};
  r.sessionTime=r.qual.end;
  r.climate.sessionSeconds=r.sessionTime;
  r.climate.nominalLap=r.stintPace;
  r.climate.duration=minutes.reduce((s,t)=>s+t*60,0);
  for(const [i,c] of r.cars.entries()){
    const slot=transfer?.seeds[i]??c.id;
    const seed=transfer?transfer.order.indexOf(slot):slot;
    c.id=i;
    c.q={slot,seed,phase:'out',line:1,began:r.time,completed:0,best:0,posted:0,last:0,lastValid:false,
      invalid:'',nextHot:true,active:false,done:false,release:r.time,marker:0,lead:0,giveTo:-1,away:0,
      yieldSide:0,yieldGap:0,watch:-1,warningAt:-100,callMark:-1,box:false,pits:0};
    // New tyres between phases, preserving the water on the actual circuit.
    if(transfer){
       const type=transfer.tyre;
       c.compound=i===0?type:(type==='inter'||type==='wet'?type:'soft');
       c.pit.next=c.compound;
    }
  }
}
export function startQualifying(r){
 const round=r.qual;
 r.lapStart=round.start;r.lastSplit=0;
 for(const c of r.cars){
   const i=c.id,q=c.q;
   if(round.short){
     // A short approach to the control line. Gaps stagger the first run
     // without adding fabricated sector times to the session.
     // The first release gets clean air. Send the quicker AI runners
     // before the slower ones, as for an ordered run from the pit lane.
     const queue=i===0?0:r.cars.length-i;
     const lead=155+queue*Math.min(182,LEN/21);
     c.s=LEN-lead;c.x=c.aim=i===0?0:clamp(offset[mod(Math.floor(c.s))],-3,3);
     c.v=0;
     q.releaseSpeed=Math.min(19,spec(c).speedLimit*.38);
   }else{
     c.s=stall(i)-LEN;c.x=c.aim=stallOffset(i);
     Object.assign(c.pit,{stage:'waiting',arrival:r.time+i*3.6,arrivalS:c.s,stop:c.s,afterBox:1.2,fitAt:c.s});
     q.release=r.time+i*3.6;
     q.box=true;
   }
   c.lapMark=0;
   for(const w of c.wheels)w.temp=round.short?78:67;
 }
 r.startOffset=r.me.s;
}
export function qualifyGreen(r){
 for(const c of r.cars){
   if(!c.q.releaseSpeed)continue;
   c.v=c.q.releaseSpeed;c.gear=1;
   for(const w of c.wheels)w.rollSpeed=c.v;
 }
}
export function invalidateLap(c,reason){
 if(!c.q||c.q.phase!=='hot'||c.q.invalid||c.q.done)return;
 c.q.invalid=reason;
 if(!c.id)c.q.invalidateNotice=true;
}
function close(c,r){
 c.q.done=true;c.q.active=false;c.q.giveTo=-1;
 c.finish=r.time||1e-6;c.blue=null;
}
function startLap(r,c,at,next){
 const q=c.q;
 q.phase=next;q.began=at;q.invalid='';q.active=next==='hot';q.marker++;q.nextHot=true;
 q.invalidateNotice=false;q.giveTo=-1;q.watch=-1;
 if(next==='hot'){
   q.flyStart=c.s;
   for(const t of c.wheels)t.flyWear=t.wear;
 }
 if(!c.id){
   r.lapStart=at;r.sectors=[];r.lastSplit=0;r.flash=0;
 }
}
export function qualifyingCrossing(r,c,before,dt){
 const q=c.q,session=r.qual;
 if(q.done)return;
 if(c.retired){if(c.retired.elapsed>=4.799)close(c,r);return}
 const atBox=!!c.pit.stage;
 if(atBox){
   invalidateLap(c,'进站');
   q.box=true;q.line=Math.max(1,Math.floor(c.s/LEN)+1);q.active=false;q.phase='out';
   if(r.time>=session.end)close(c,r);
   return;
 }
 if(q.box){
   q.box=false;q.line=Math.max(1,Math.floor(c.s/LEN)+1);
   startLap(r,c,r.time,'out');
 }
 if(q.phase==='hot'){
    if(c.blocked||c.retired)invalidateLap(c,'失控');
    if(Math.abs(c.x)>halfRoad&&c.wheels.every(w=>Math.abs(w.onRoadX??c.x)>halfRoad+.05))invalidateLap(c,'四轮越界');
 }
 const mark=q.line*LEN;
 if(c.s>=mark&&before<mark&&c.s>before){
   const at=r.time-dt*(c.s-mark)/(c.s-before);
   const elapsed=at-q.began;
   const push=q.phase==='hot'&&q.began<session.end;
   q.line++;c.lapMark=q.line-1;c.crossedAt=at;
   let next=q.nextHot?'hot':'cool';
   if(push){
     q.last=elapsed;q.lastValid=!q.invalid;q.completed++;
     if(q.lastValid){
       c.lastLap=elapsed;
       if(q.best===0||Math.round(elapsed*1000)<Math.round(q.best*1000)){
          q.best=elapsed;q.posted=at;q.improved=true;
       }else q.improved=false;
       if(!c.id)r.laps.push({time:elapsed,sectors:[...r.sectors,elapsed]});
     }
     // Leaving enough time for another pass permits a cooling cycle.
     // At the end, stay on the clock if a second lap is still possible.
     const pace=q.best||r.stintPace;
     next=session.end-at>1.35*pace?'cool':'hot';
     if(!c.id){q.report=true;r.recentLap=at}
   }
   session.nextRank=0;
   if(at>=session.end-1e-8)close(c,r);else startLap(r,c,at,next);
 }
 if(r.time>=session.end&&!q.done){
    if(q.phase!=='hot'||q.invalid||q.began>=session.end||r.time>session.end+Math.max(160,2.35*r.stintPace))close(c,r);
 }
}
export function withdrawQualifying(r){
 if(!r.qual||r.qual.finished||r.me.q.done)return;
 invalidateLap(r.me,'主动收车');close(r.me,r);
 r.qual.waiting=true;r.state='running';r.history.active=false;
}
function position(r,sorted){
 const q=r.qual;
 r.rank=sorted.indexOf(r.me)+1;
 q.leader=sorted[0].q.best;
 q.bubble=sorted[q.cutoff-1]?.q.best||0;
 q.nextRank=r.time+.15;
}
export function settleQualifying(r){
 const q=r.qual;
 if(!q)return;
 if(r.time>=q.end&&!q.clockFlag){
    q.clockFlag=true;q.flagAt=r.time;
 }
 for(const c of r.cars){
    if(!c.q.done&&c.retired?.elapsed>=4.799)close(c,r);
    if(!c.q.done&&q.clockFlag&&(c.pit.stage||c.q.phase!=='hot'||c.q.invalid))close(c,r);
 }
 q.waiting=r.me.q.done;
 if(q.nextRank<=r.time)position(r,qualifyingOrder(r));
 if(!q.waiting)return;
 q.hotLeft=r.cars.filter(c=>!c.q.done).length;
 if(q.hotLeft)return;
 const sorted=qualifyingOrder(r);
 if(q.round!==3)q.cutoff=Math.min(q.cutoff,sorted.filter(c=>!c.retired&&c.q.best>0).length);
 position(r,sorted);
 q.rows=sorted.map(row);
 q.finished=true;q.waiting=false;
 q.complete=q.round===3;
 q.advanced=!q.complete&&r.rank<=q.cutoff&&!!r.me.q.best&&!r.me.retired;
 q.eliminated=!q.complete&&!q.advanced;
 q.records=[...q.prior,q.rows.map(t=>({slot:t.slot,best:t.best}))];
 q.grid=[...q.rows,...q.archives.flat()].map((item,i)=>({...item,place:i+1,
   periods:q.records.map(list=>list.find(v=>v.slot===item.slot)?.best||0)}));
 r.state='qualResults';r.history.active=false;r.flash=0;
}
export function nextRound(r){
 const q=r.qual;
 if(!q?.advanced||!q.finished)return null;
 const active=q.rows.slice(0,q.cutoff),seedOrder=active.map(c=>c.slot);
 const playerFirst=[0,...seedOrder.filter(k=>k!==0)];
 const choice=strategyTyre(r.me,r.climate,r.time,r.strategyLength);
 const tyre=['wet','inter'].includes(choice)?choice:
   ['wet','inter'].includes(r.options.compound)?'soft':r.options.compound;
 return {round:q.round+1,time:r.time,climate:r.climate,seeds:playerFirst,order:seedOrder,
   archives:[q.rows.slice(q.cutoff),...q.archives],prior:q.records,tyre};
}
export function qualifyingControl(r){
 const c=r.me,q=c.q;
 if(!q||q.done||c.pit.stage||r.state!=='running')return;
 if(q.phase==='hot'){
   q.phase='cool';q.active=false;q.nextHot=true;q.invalid='放弃计时';q.invalidateNotice=false;
   return ['已放弃本圈计时，进入冷却圈。下次过线开始飞驰圈。',['qAbort','qNext']];
 }
 q.nextHot=!q.nextHot;
 return q.nextHot?['下次过线开始飞驰圈。',['qNext']]:['下次过线继续冷却。留意后方快车。',['qHold']];
}
export function qualifyingView(r,table=false){
 const q=r.qual;
 if(!q)return null;
 const main=r.me.q;
 const order=q.finished?q.rows:qualifyingOrder(r).map(row);
 if(q.waiting&&q.prior.length){
    for(const entry of order)entry.periods=q.prior.map(list=>list.find(t=>t.slot===entry.slot)?.best||0);
 }
 const position=order.findIndex(o=>o.id===0)+1;
 const watching=r.cars[main.watch];
 const claimed=main.giveTo>=0?r.cars[main.giveTo]:null;
 const status=main.done?'done':r.me.pit.stage?'pit':main.phase;
 return {round:q.round,counts:q.counts,minutes:q.minutes,short:q.short,count:r.cars.length,position,rank:position,
     cutoff:q.cutoff,finished:q.finished,advanced:q.advanced,eliminated:q.eliminated,complete:q.complete,
     flag:q.clockFlag,waiting:q.waiting,remainingCars:q.hotLeft,started:r.time-q.start,left:r.remaining,total:q.budget,
     table,phase:status,label:phases[status],next:main.nextHot,best:main.best,leader:order[0].best,last:main.last,lastValid:main.lastValid,
     elapsed:Math.max(0,r.time-main.began),completed:main.completed,cutTime:order[q.cutoff-1]?.best||0,
     invalid:main.phase==='hot'?main.invalid:'',grid:q.finished?q.grid:undefined,
     traffic:claimed?{behind:true,number:claimed.number,side:main.yieldSide,gap:main.yieldGap}:watching?
       {behind:false,number:watching.number,side:watching.q.yieldSide,gap:watching.q.yieldGap}:null,
     rows:table||q.finished||q.waiting||r.state==='ready'||r.state==='countdown'||r.me.pit.stage?order:undefined};
}
// A slow lap has no priority on the racing line. A yield persists through
// an overlap, so the slower car doesn't dart back across the faster nose.
export function qualifyingTraffic(r){
 const q=r.qual;
 if(q.trafficAt>r.time)return;
 q.trafficAt=r.time+.095;
 const active=c=>!c.finish&&!c.retired&&!c.pit.stage&&!c.blocked;
 const fast=c=>active(c)&&c.q.phase==='hot'&&!c.q.invalid;
 for(const c of r.cars)c.q.watch=-1;
 for(const c of r.cars){
   const p=c.q;
   if(!active(c)||fast(c)){p.giveTo=-1;continue}
   let target=null,gap=10000;
   for(const other of r.cars){
     if(other===c||!fast(other))continue;
     const dist=mod(c.s-other.s+LEN*.5)-LEN*.5;
     const near=other.id===p.giveTo;
     if(!near&&(dist<0||other.v<12||other.v<c.v-1.5))continue;
     if(dist<(near?-24:0)||dist>clamp(other.v*(near?5.2:4.3),95,350)||dist>=gap)continue;
     gap=dist;target=other;
   }
   if(!target){
     p.giveTo=-1;p.yieldGap=0;
     if(r.time>(p.holdUntil||0))p.yieldSide=0;
     continue;
   }
   if(p.giveTo!==target.id&&(!p.yieldSide||r.time>(p.holdUntil||0))){
     const line=offset[mod(Math.floor(c.s+c.v*1.07))];
     p.yieldSide=circuit.id==='daytona'?-1:Math.abs(c.x)>2.2?Math.sign(c.x):Math.abs(line)>.9?-Math.sign(line):target.x>.25?-1:1;
     if(Math.abs(c.x-target.x)>1.5&&gap<56)p.yieldSide=Math.sign(c.x-target.x);
   }
   p.giveTo=target.id;p.holdUntil=r.time+1.22;
   p.yieldGap=gap;
   if(gap>0&&(target.q.watch<0||gap<r.cars[target.q.watch].q.yieldGap))target.q.watch=c.id;
 }
}
export function trafficPace(r,c,aim,v){
 const q=c.q;
 if(q.phase==='hot'&&!q.invalid){
    if(q.watch>=0){
       const slow=r.cars[q.watch],side=slow.q.yieldSide;
       if(slow.q.yieldGap<150&&Math.abs(slow.x)>1.65&&Math.abs(slow.x-aim)<3.1)aim=-side*1.5;
    }
    return {aim,v};
 }
 const safe=v;
 // On a banked oval, pick the low lane once. Swapping sides with each
 // passing car can overload the rear tyres under sustained banking.
 if(circuit.id==='daytona')aim=-3.9;
 else if(q.yieldSide&&r.time<q.holdUntil)aim=q.yieldSide*Math.min(4.25,halfRoad-2);
 const scale=q.phase==='out'?.83:.69;
 v=Math.max(7.5,v*scale);
 if(q.giveTo>=0){
   const target=r.cars[q.giveTo];
   const same=Math.abs(c.x-target.x)<2.1;
   // Do not turn across a car that has already reached our sidepod.
   const space=q.yieldGap<8&&q.yieldGap> -9;
   if(!space||same)aim=q.yieldSide*Math.min(4.86,halfRoad-1.54);
   else aim=c.x;
   if(q.yieldGap>5&&Math.abs(c.x)>2.9)v=Math.min(v,Math.max(12,target.v*.75));
 }
 // Cooling starts with a lift. Reserve heavy braking for a corner or
 // actual hazard in the unscaled AI profile.
 return {aim,v:Math.min(safe,Math.max(v,c.v-.14))};
}
