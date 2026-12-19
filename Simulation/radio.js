import {qualifyingOrder} from './qualifying.js';
import {radarView,radarCall,noteRadar,radarAuto} from './radar.js';
import {pitPlan,strategyCall,tyreLife} from './box-plan.js';
import {paceCall,updateTiming,orderOf,liveGap} from './radio-timing.js';
import {tyres,damageLevel,wheelNames,gripLoss} from './physics.js';
import {mod,LEN,circuit} from './track.js';
import {strategyTyre,weatherWindow,tyreFamily,pitCommit,pitEntry,AUTO_WING,wingService,bookService} from './pit.js';
import {CAUTION} from './retirement.js';

const pc=v=>Math.round(v*100);
function spoken(n){
  n=Math.round(n);
  if(n<=100)return [n];
  const factor=n>=1000?1000:100,rem=n%factor;
  const clips=[Math.floor(n/factor),factor===1000?'thousand':'hundred'];
  if(rem&&rem<factor/10)clips.push('zero');
  return rem?[...clips,...spoken(rem)]:clips;
}
const wheelVoice=['leftFront','rightFront','leftRear','rightRear'];
export function tyreStatus(c){
  const compound=tyres[c.compound];
  const losses=c.wheels.map(t=>gripLoss(compound,t));
  const stages=c.wheels.map((t,i)=>t.flat?4:t.wear>=.9?3:losses[i]>=30||t.wear>=.78?2:losses[i]>=18||t.wear>=.6?1:0);
  const stage=Math.max(...stages);
  const i=stages.reduce((best,level,j)=>level===stage&&(stages[best]<stage||losses[j]>losses[best])?j:best,0);
  const t=c.wheels[i],loss=losses[i];
  const reason=t.flat?'puncture':t.wear>=.9?'tyreRisk':t.wear>=.6||t.damage>.25?'tyreFade':t.temp>compound.opt?'hot':'tooCold';
  const note={puncture:'爆胎，减速进站换胎',tyreRisk:'磨耗已达 '+pc(t.wear)+'%，立即进站',tyreFade:'轮胎衰竭，建议进站',hot:'胎温过高，减少打滑',tooCold:'胎温过低，注意暖胎'};
  const flat=c.wheels.map(t=>+t.flat).join('');
  return {stage,flat,loss,i,line:wheelNames[i]+'轮'+note[reason]+'。抓地力损失 '+loss+'%。',
    voice:[wheelVoice[i],reason,'gripLoss',loss]};
}
function lapRadio(race){
  const sorted=orderOf(race);
  const m=race.me,k=sorted.indexOf(m),parts=[],words=[];
  if(k===0&&sorted.length>1){parts.push('你是第一名。');words.push('firstPlace')}
  function sayTime(t,lap){
    const ms=Math.round(t*1000),minutes=Math.floor(ms/60000),s=Math.floor(ms/1000)%60;
    const frac=String(ms%1000).padStart(3,'0');
    if(minutes)words.push(...spoken(minutes),'minute');
    words.push(s,'decimal',...frac,'second');
    return lap||minutes?minutes+':'+String(s).padStart(2,'0')+'.'+frac:s+'.'+frac+' 秒';
  }
  function row(c,name,clip){
    if(!c)return;
    words.push(clip);
    if(!c.lastLap){parts.push(name+'暂无完整圈速。');words.push('noLap');return}
    let text=name+' '+sayTime(c.lastLap,true);
    if(c!==m&&m.lastLap){
      const d=Math.round(c.lastLap*1000)-Math.round(m.lastLap*1000);
      words.push(d===0?'equalTime':d<0?'fasterBy':'slowerBy');
      text+=d===0?'，与你相同':'，比你'+(d<0?'快 ':'慢 ')+sayTime(Math.abs(d)/1000,false);
    }
    parts.push(text+'。');
  }
  row(m,'你上圈','myLap');
  row(sorted[k+1],'后车','backLap');
  row(sorted[k-1],k===1?'前车（领跑）':'前车',k===1?'leadingCar':'frontLap');
  if(k>1)row(sorted[0],'领跑车','bestLap');
  return [parts.join(' '),words];
}
const kinds={dry:['干胎','wxDryTyre','wxDryShort'],inter:['半雨胎','wxInterTyre','wxInterShort'],wet:['全雨胎','wxWetTyre','wxWetShort']};
export function forecastTip(race){
  const m=race.me,p=m.pit;
  const q=weatherWindow(m,race.climate,race.time,race.strategyLength);
  // Suitability reports the surface *now*. Advice may intentionally be for
  // different tyres if another weather change is due before the next stop.
  const life=tyreLife(race),failed=life.flat||life.peak>=.90;
  const fit=q.current===q.now;
  const due=life.due;
  if(!p.stage&&q.reason!=='finish'&&due<=1&&due<(q.laps??Infinity)&&
     (race.practice||race.qual?race.remaining>(due+1-mod(m.s)/LEN)*(m.lastLap||race.climate.nominalLap||120):race.options.laps>q.lap+due)){
    if(q.laps!==null){q.follow=q.next;q.followLaps=q.laps}
    q.laps=due;q.missed=life.first===1;q.reason='wear';q.next=q.current;
  }
  const words=[];
  const [name,clip]=kinds[q.next];
  let caption='',when='';
  function add(text,...keys){caption+=text;words.push(...keys)}
  if(failed&&!p.stage&&q.reason!=='finish')add('轮胎接近极限，请尽快进站。','wxRisk');
  else if(q.reason==='wear')add('预计胎耗接近极限，需要提前换胎。','planFirstWear');
  const [own,,type]=kinds[q.current];
  if(fit)add(own+'适合当前路面。',type,'wxFit');
  else add(own+'不适合当前路面。',type,'wxWrong');
  if(!fit&&q.now!==q.next&&q.reason!=='keep')add('目前适合用'+kinds[q.now][0]+'。','wxBest',kinds[q.now][1]);
  if(q.reason==='locked'){
    when='执行中';if(!fit)add('目前适合用'+name+'。','wxBest',clip);
    add('已在维修区，按当前计划执行。','wxService');
  }else if(q.reason==='finish'){
    when='谨慎完赛';if(!fit)add('目前适合用'+name+'。','wxBest',clip);
    add('已到比赛末段，谨慎完赛。','wxFinish');
  }else if(q.reason==='keep'){
    when='暂不换胎';
    if(q.now!==q.current){
      const [best,,short]=kinds[q.now];add('现在适合'+best+'，','wxBest',short);
      add('留意水位，不要冒险。','wxWatch');
    }
    add('暂时不用换胎。','wxStay');
  }else{
    if(q.missed)add('已错过入口，','wxInGate');
    if(q.reason==='service'){
      when='本次进站';add('这次进站，建议换','wxServiceChoice');
    }else if(q.laps===0){
      when='本圈结束';add('本圈结束进站，换','wxBoxNow');
    }else if(q.laps===1){
      when='下圈结束';add('下圈结束进站，换','wxBoxNext');
    }else if(q.laps===2){
      when='两圈后';add('两圈后进站，换','wxBoxTwo');
    }else{
      when=q.laps+' 圈后';add('预计再跑 '+q.laps+' 圈后进站，换','wxEstimate',...spoken(q.laps),'wxLater');
    }
    add(name+'。',clip);
    if(q.follow){
      const followLap=q.lap+q.followLaps;
      add('预计第 '+followLap+' 圈结束再换'+kinds[q.follow][0]+'。','planFollow',...spoken(followLap),'planTarget',kinds[q.follow][1]);
    }
    if(p.chosen&&tyreFamily(p.next)!==q.next)add('已保留你的手动选择。','wxOverride');
    else if(q.reason==='booked')add('已通知车组。','wxPending');
  }
  return {...q,fit,when,caption,words};
}
function withTip(race,report,plan=forecastTip(race)){
  return combine([report,[plan.caption,plan.words]],plan);
}
function weatherCall(race){
  const p=race.me,pit=p.pit,key=pit.weatherChoice;
  const drying=key==='medium'||key==='hard'||key==='inter'&&p.compound==='wet';
  const cause=drying?'dryLine':key==='wet'&&race.climate.line>.55?'deepWater':'wetLine';
  const condition=drying?'赛车线转干':key==='wet'?(race.climate.line<.55?'雨势增强':'积水较深'):'赛道湿滑';
  const manual=pit.chosen&&key!==pit.next;
  const hint=manual?'已保留自选'+tyres[pit.next].name+'，按 V 调整。':pit.planned?'已预约，按 B 取消。':'按 B 确认进站。';
  const tip=forecastTip(race),[own,,kind]=kinds[tip.current];
  const suitability=own+(tip.fit?'适合当前路面。':'不适合当前路面。');
  const words=[cause,'weatherBox',key,kind,tip.fit?'wxFit':'wxWrong'];
  words.push(manual?'wxOverride':pit.planned?'wxPending':'pitConfirm');
  return [condition+'，赛车线积水 '+pc(race.climate.line)+'%。建议本圈结束进站换'+tyres[key].name+'。'+suitability+hint,words];
}
function combine(pages,tip=null){
 const parts=pages.filter(p=>p&&p[0]);
 return [parts.map(p=>p[0]).join(' '),parts.flatMap(p=>p[1]),tip,parts];
}
function carReport(race){
 const p=race.me,status=tyreStatus(p),tip=forecastTip(race);
 const critical=status.stage===4&&!p.pit.stage?[status.line,status.voice]:null;
 const damage=baseCall(race,1),tyres=baseCall(race,3);
 return combine([critical,damage,tyres,[tip.caption,tip.words]],tip);
}
function timingReport(race){
 const gaps=baseCall(race,2);
 const laps=lapRadio(race);
 const leading=laps[1][0]==='firstPlace';
 if(leading){
   // Start with the lead exactly once, before the distance and lap deltas.
   laps[0]=laps[0].slice('你是第一名。'.length).trimStart();laps[1].shift();
   gaps[0]=gaps[0].replace(/^你排第 1。你暂时领跑。/,'你是第一名。');
   gaps[1].splice(0,4,'firstPlace');
 }
 const pages=[gaps];
 const names=['myLap','backLap','frontLap','leadingCar','bestLap'];
 const lines=laps[0].split('。').filter(t=>t.trim().length);
 const parts=[];
 for(const token of laps[1]){
   if(names.includes(token))parts.push([]);
   if(parts.length)parts.at(-1).push(token);
 }
 if(parts.length===lines.length)lines.forEach((t,i)=>pages.push([t.trim()+'。',parts[i]]));
 else pages.push(laps);
 return combine(pages);
}
// Radio alerts use traffic positions, not race-lap blue flags. The role
// and last announced target live in the rewindable qualifying snapshot.
function qLap(t){
 const ticks=Math.round(t*1000),whole=Math.floor(ticks/1000);
 const n=Math.floor(whole/60),s=whole%60,frac=String(ticks%1000).padStart(3,'0');
 return [n+':'+String(s).padStart(2,'0')+'.'+frac,[...(n?[...spoken(n),'minute']:[]),s,'decimal',...frac,'second']];
}
function qualReport(race){
 const q=race.qual,m=race.me.q;
 if(!m.best)return ['还没有有效的排位成绩。',['qNoTime']];
 const order=qualifyingOrder(race);
 const rank=order.indexOf(race.me)+1,cut=order[q.cutoff-1]?.q.best,lead=order[0].q.best;
 const [time,tokens]=qLap(m.best);
 const words=['qBest',...tokens,'qRemaining',rank,'place'];
 let text='个人最快圈 '+time+'，目前第 '+rank+'。';
 const delta=(other,id,desc)=>{
   const n=Math.max(0,Math.round(m.best*1000)-Math.round(other*1000)),frac=String(n%1000).padStart(3,'0');
   words.push(id,...spoken(Math.floor(n/1000)),'decimal',...frac,'second');
   text+=desc+(n/1000).toFixed(3)+' 秒。';
 };
 if(rank===1){text+='暂列第一。';words.push('qPole')}
 else delta(lead,'qToPole','落后最快圈 ');
 if(q.round<3&&rank>q.cutoff&&cut)delta(cut,'qOutside','在淘汰区，距晋级线 ');
 else if(q.round<3){text+='在晋级区内。';words.push('qInside')}
 return [text,words];
}
function qualMessage(race,voiceBusy){
 const c=race.me,p=c.q,q=race.qual;
 if(!q||!p||race.history.active||race.state!=='running'||c.pit.stage||p.done||c.retired)return null;
 if(p.invalidateNotice){p.invalidateNotice=false;return ['本圈无效 · '+p.invalid+'。留意后车。',['qInvalid']]}
 if(q.clockFlag&&!q.flagSaid&&p.phase==='hot'){
   q.flagSaid=true;return ['方格旗已出，可以完成当前飞驰圈。',['qFlag']];
 }
 const behind=p.giveTo>=0,id=behind?p.giveTo:p.watch;
 if(id>=0){
   const other=race.cars[id],slower=behind?c:other;
   const metres=slower.q.yieldGap,side=slower.q.yieldSide;
   const sign=behind?-id-1:id+1;
   if(metres>1&&p.trafficNotice!==sign&&race.time-p.warningAt>4.1&&(!voiceBusy||metres<128)){
     p.trafficNotice=sign;p.warningAt=race.time;
     if(behind){
       return ['后方 #'+other.number+' 正在跑飞驰圈，请让行。建议靠'+(side>0?'右':'左')+'侧，保持路线。',['qFastBehind',side>0?'qHoldRight':'qHoldLeft']];
     }
     const warm=other.q.phase==='out';
     return ['前方 '+Math.round(metres)+' 米 #'+other.number+' 正在跑'+(warm?'出场圈':'冷却圈')+'，向'+(side>0?'右':'左')+'侧让行。',['qSlowAhead',warm?'qSlowWarm':'qSlowCool',side>0?'qRight':'qLeft']];
   }
 }else if(race.time-p.warningAt>12)p.trafficNotice=0;
 if(voiceBusy)return null;
 if(!q.firstCall&&p.phase==='out'){
   q.firstCall=true;
   const words=['q'+q.round+'Start'];
   let line='Q'+q.round+' 开始。';
   if(q.round!==3){line+='前 '+q.cutoff+' 名晋级。';words.push('qAdvance',q.cutoff,'qCars')}
   else line+='争夺杆位。';
   return [line+'现在是出场圈。',words.concat('qOut')];
 }
 if(race.remaining<=60&&race.remaining>2&&!q.minute){q.minute=true;return ['本节还剩一分钟。',['qOne']]}
 if(p.report){
   p.report=false;
   if(p.lastValid){
     const [label,speech]=qLap(p.last),cool=p.phase==='cool';p.callMark=p.marker;
     return ['本圈 '+label+'。'+(p.improved?'个人最快。':'')+(cool?'冷却圈，避开赛车线。':'继续飞驰圈。'),
       ['qResult',...speech,...(p.improved?['qNewBest']:[]),cool?'qCooldown':'qPush']];
   }
 }
 if(p.marker!==p.callMark&&p.marker>0&&p.phase!=='out'){
   p.callMark=p.marker;
   if(p.phase==='hot')return ['飞驰圈开始，全力计时。',['qPush']];
   return ['冷却圈，避开赛车线。',['qCooldown']];
 }
 if(q.round<3&&p.best){
   const danger=race.rank>q.cutoff;
   if(danger&&p.safe){
     p.safe=false;
     return ['你已掉出晋级区，当前第 '+race.rank+' 名。',['qDanger','qRemaining',race.rank,'place']];
   }
   p.safe=!danger;
 }
 return null;
}
export function call(race,topic){
 if((topic===2||topic===5)&&race.qual)return qualReport(race);
 if(topic===1||topic===3)return carReport(race);
 if(topic===2||topic===5)return timingReport(race);
 if(topic===7)return withTip(race,radarCall(race));
 return baseCall(race,topic);
}
function baseCall(race,topic){
  if(topic===4){
    const status=tyreStatus(race.me);
    if(status.stage===4&&!race.me.pit.stage)return [status.line,status.voice];
  }
  const m=race.me,worst=Math.max(...m.wheels.map(t=>t.wear)),d=m.damage;
  const wear=pc(worst),temp=Math.round(Math.max(...m.wheels.map(t=>t.temp)));
  const damage=Math.max(...m.wheels.map(t=>t.damage));
  if(topic===1){
    if(!race.options.damage)return ['本场已关闭碰撞损伤。',['disabled']];
    if(damageLevel(m)<.005)return ['前翼、车头结构、后翼、车身和轮胎均无损伤。',['nodmg']];
    const values=[['front',pc(d.front)],['nose',pc(d.nose||0)],['rear',pc(d.rear)],['body',pc(d.body)],['wheel',pc(damage)]];
    const wing=d.front>=.005,clips=values.filter(([,v])=>v>0).flat();
    if(wing)clips.push(d.front>=.92?'lostWing':'wingBox');
    if(d.nose>.01)clips.push('noseStop');
    if(m.mechanical?.leak)clips.push('coolant');
    return ['前翼损伤 '+pc(d.front)+'%，车头结构 '+pc(d.nose||0)+'%，后翼 '+pc(d.rear)+'%，车身 '+pc(d.body)+'%，轮胎最大损伤 '+pc(damage)+'%。'+
      (wing?'建议进站换翼。':'')+(d.nose>.01?'车头结构无法在站内修复。':'')+(m.mechanical?.leak?'散热回路泄漏，进站检修。':''),clips];
  }
  if(topic===2){
    if(race.cars.length<2)return ['赛道上只有你。当前第 '+race.lap+' 圈。',['solo']];
    const sorted=orderOf(race);
    const i=sorted.indexOf(m),front=sorted[i-1],back=sorted[i+1];
    const words=['rank',i+1,'place'];
    function gap(car,which){
      const dist=Math.abs(m.s-car.s);
      if(car.finish){words.push('finish');return '对方已冲线'}
      words.push(which);
      if(dist>=LEN){words.push(Math.floor(dist/LEN),'lap');return Math.floor(dist/LEN)+' 圈'}
      const seconds=liveGap(race,car);
      if(seconds>=.05){
        const n=Math.round(seconds*10);
        words.push(...spoken(Math.floor(n/10)),'decimal',n%10,'second');
        return (n/10).toFixed(1)+' 秒';
      }
      words.push(...spoken(dist),'metre');
      return Math.round(dist)+' 米';
    }
    if(!front)words.push('leader');
    return ['你排第 '+(i+1)+'。'+(front?'前车差距 '+gap(front,'ahead')+'。':'你暂时领跑。')+(back?'后车差距 '+gap(back,'behind')+'。':''),words];
  }
  if(topic===3){
    const status=tyreStatus(m);
    const words=[m.compound,'temp',...spoken(temp),'deg'];
    if(race.options.wear)words.push('wear',wear);
    return ['当前'+tyres[m.compound].name+'，最高胎温 '+temp+' 度'+(race.options.wear?'，最大磨耗 '+wear+'%。':'，磨耗已关闭。')+wheelNames[status.i]+'轮抓地力损失 '+status.loss+'%。',
      [...words,wheelVoice[status.i],'gripLoss',status.loss]];
  }
  if(m.pit.stage)return ['已进入维修区，自动限速，出站后交还控制。',['service']];
  if(m.pit.planned){
    const dist=Math.ceil(mod(pitEntry-m.s));
    return ['确认进站，更换'+tyres[m.pit.next].name+(wingService(m)?'和前翼':'')+'，距离入口 '+dist+' 米。',['call',m.pit.next,'distance',...spoken(dist),'metre',...(wingService(m)?['wingReady']:[])]];
  }
  if(!race.practice&&(race.lap===race.options.laps||race.length-m.s<mod(pitEntry-m.s)))return ['已经是最后一圈，优先冲线。',['final']];
  if(m.pit.weatherChoice&&mod(m.s)<pitCommit)return weatherCall(race);
  if(worst>.47||damageLevel(m)>.27){
    const compound=strategyTyre(m,race.climate,race.time,race.strategyLength);
    return ['建议本圈进站检修，换'+tyres[compound].name+'。',['box',compound]];
  }
  if(temp>113)return ['轮胎温度偏高，出弯轻给油，减少打滑。',['hot']];
  if(race.practice){
    const left=Math.ceil(race.remaining),minutes=Math.floor(left/60),seconds=left%60;
    return ['练习还剩 '+(minutes?minutes+' 分 ':'')+seconds+' 秒。',
       ['practiceClear',...(minutes?[minutes,'practiceMin']:[]),seconds,'practiceSec']];
  }
  return ['车况允许继续跑，本圈留在赛道。还有 '+(race.options.laps-race.lap)+' 个完整圈。',['clear']];
}
export const report=(race,topic)=>call(race,topic)[0];
// Classify crossings with hysteresis so light spray at a threshold does
// not trigger a stream of calls. The observed and announced bands belong
// to the car, and therefore travel with every flashback snapshot.
function observeWeather(race){
 const m=race.me,c=race.climate;
 if(!c.dynamic||race.demo||race.history.active||race.state!=='running')return;
 const old=m.wxAir??0,prev=m.wxRoad??0;
 const rain=c.rain,water=.85*c.line+.15*c.mean;
 const air=rain>(old===3?.63:.68)?3:rain>=(old>=2?.30:.35)?2:rain>(old>=1?.010:.018)?1:0;
 const road=water>=(prev===2?.49:.61)?2:water>=(prev>=1?.15:.235)?1:0;
 if(m.wxAir==null){
    m.wxAir=m.wxSaidAir=air;m.wxRoad=m.wxSaidRoad=road;m.wxSince=race.time;return;
 }
 if(air!==old||road!==prev){m.wxAir=air;m.wxRoad=road;m.wxSince=race.time}
}
function changedWeather(race){
 const m=race.me;
 if(!race.climate.dynamic||race.demo||m.pit.stage||m.retired||race.history.active||race.time-m.wxSince<1.5)return;
 const sky=m.wxAir!==m.wxSaidAir;
 if(!sky&&m.wxRoad===m.wxSaidRoad)return;
 const air=[['雨停了。','wxStopped'],['现在是小雨。','wxNowLight'],['现在是中雨。','wxNowRain'],['现在是大雨。','wxNowHeavy']];
 const road=[['赛车线已经转干。','wxDryNow'],['赛车线已经湿滑。','wxDampNow'],['赛车线积水较深，注意水滑。','wxWater']];
 const [message,key]=(sky?air[m.wxAir]:road[m.wxRoad]);
 let body=[message,[key]];
 m.wxSaidAir=m.wxAir;m.wxSaidRoad=m.wxRoad;
 if(sky&&m.wxAir===0){
    if((m.radarFlags||0)&8)return;
    const forecast=radarView(race);
    // A very light shower can leave the line dry before the last drops
    // fall. The air still changed, even if the surface no longer has an ETA.
    body=forecast.kind==='stopped'?radarCall(race,forecast):['雨已停。赛车线已经转干。',['wxStopped','wxDryNow']];
    noteRadar(race,forecast);
 }
 m.radarLast=race.time;
 return withTip(race,body);
}
function wearAdvice(race,window){
 const m=race.me,p=m.pit;
 if(!m.wearEnabled||p.stage||p.planned||p.strategyLap||race.demo||m.retired||p.planSpoken===p.count||
    p.cancelled===Math.floor(m.s/LEN)||race.time-(p.planCheck??-2)<1)return;
 p.planCheck=race.time;
 const life=tyreLife(race);
 if(life.flat||life.range==null||life.peak<.33||life.range>2.4)return;
 const plan=pitPlan(race,window);
 const first=plan.options[0];
 if(!first.tyre||first.lap>plan.lap+1||plan.urgent)return;
 p.planSpoken=p.count;
 return strategyCall(plan,true);
}

export function teamRadio(race,sound){
  let window=null,until=-1,prev=0,lastStop=0,lastStage='',lastHit=0,heldSince=0,heldCall=false;
  let weatherId=0,weatherTime=-30,lastAdvice=-1,retiredCall=false,critical=false,alertLevel=0,lastFlat='0000',lastBlue=-20,wasBlue=false,lowSince=0;
  function say(line,words,tip,pages){
    if(tip){
      const m=race.me;
      if(m.wxAir!==undefined){m.wxSaidAir=m.wxAir;m.wxSaidRoad=m.wxRoad}
    }
    if(tip&&tip.laps===0){
      race.me.wxTold=tip.next;race.me.wxAt=race.time;
    }
    until=race.time+Math.max(5.4,line.length*.15);sound.say(line,words,tip,pages);
  }
  function request(n){
    if(n===7){
      if(race.state!=='running'||race.demo||race.history.active)return;
      const q=radarView(race);noteRadar(race,q);
      return say(...withTip(race,radarCall(race,q)));
    }
    if(n===6){
      if(race.demo||race.me.retired||race.state!=='running')return;
      const c=race.me,p=c.pit;
      if(['box','waiting','out','lane','exit'].includes(p.stage))return say('维修方案已锁定，请等出站后再调整。',['wingLocked']);
      if(c.damage.front>=AUTO_WING){
        if(!p.stage)bookService(c,race.climate,race.time,race.strategyLength);
        return say('收到，已安排进站更换前翼。',['wingBooked']);
      }
      p.wingRequested=!p.wingRequested;
      if(!p.wingRequested)return say('取消换翼，保留换胎安排。',['noWing']);
      if(!p.stage)bookService(c,race.climate,race.time,race.strategyLength);
      return say('收到，已安排进站更换前翼。',['wingBooked']);
    }
    const message=call(race,n);
    if(n===1||n===3){
      // The requested report already includes the current puncture, wing
      // and tyre risk. Do not replace it with a duplicate on this frame.
      const status=tyreStatus(race.me);
      alertLevel=status.stage;lastFlat=status.flat;
      critical=damageLevel(race.me)>=CAUTION;
    }
    if(message[1].includes('lostWing'))race.me.wingNotice=2;
    else if(message[1].includes('wingBox'))race.me.wingNotice=1;
    if(message[1].includes('noseStop'))race.me.noseNotice=true;
    say(...message);
  }
  function update(){
    const p=race.me,pit=p.pit;
    window=updateTiming(race);
    observeWeather(race);
    if(race.state==='retiring'||race.qual&&p.retired&&!p.q.done){
      if(!retiredCall){
        if(p.retired?.part==='动力单元')say('动力单元过热失效，必须退赛。',['engineOut']);
        else if(p.retired?.part==='车头')say('车头结构严重损坏，必须退赛。',['noseOut']);
        else say('赛车受损严重，必须退赛。关闭引擎，等待救援。',['retire']);
        retiredCall=true;
      }
      return;
    }
    retiredCall=false;
    const status=tyreStatus(p);
    const wing=p.damage.front>=.92?2:p.damage.front>=AUTO_WING?1:0;
    const wingCall=wing===2?['前翼完全脱落，前轴下压力大幅下降。立即进站，已安排更换。',['lostWing','wingReady']]:['前翼损伤 '+pc(p.damage.front)+'%，下压力下降。请进站，已安排更换。',['wingBox','wingReady']];
    const addStructural=message=>{
      if(p.damage.nose<=.01||p.noseNotice)return message;
      p.noseNotice=true;
      return [message[0]+'车头结构损伤无法在站内修复。',[...message[1],'noseStop']];
    };
    const rewinding=race.time<prev||race.history.active;
    if(rewinding||race.state==='ready'||pit.count!==lastStop){
      weatherId=pit.adviceId;weatherTime=-30;
      alertLevel=status.stage;lastFlat=status.flat;lastBlue=-20;lowSince=race.time;wasBlue=false;
    }
    if(wing===0||pit.count!==lastStop)p.wingNotice=0;
    if(!status.stage)lowSince=race.time;
    if(pit.stage==='waiting'&&lastStage!=='waiting'){heldSince=race.time;heldCall=false}
    if(race.state!=='running'||race.demo||rewinding||race.qual?.waiting){
      sound.stopRadio();until=-1;
    }else{
      if(pit.stage==='entry'&&lastStage!==pit.stage&&pit.unscheduled)
        say('下次进站请提前告诉我们！车组还没就位，这次停车要久一点。',['latePit']);
      else if(pit.stage==='entry'&&lastStage!==pit.stage)say('已接管进站。限速线内 '+(circuit.id==='daytona'?'55 mph':circuit.limit+' km/h')+'。',[circuit.id==='spa'?'entering':circuit.id==='daytona'?'pit55':'pit60']);
      else if(pit.count>lastStop){
        const remains=p.damage.nose>0;
        say('已换上'+tyres[p.compound].name+(pit.replacingWing?'，前翼已更换':'')+(pit.cooling?'，已修好散热回路':'')+(remains?'。车头结构损伤仍在。':'。'),
          [remains?(pit.replacingWing?'noseRemains':'noseHold'):pit.replacingWing?'wingDone':'done',...(pit.cooling?['cooled']:[])]);
      }
      else if(pit.stage==='waiting'&&!heldCall&&race.time-heldSince>.9){
        heldCall=true;say('通行道有车，保持停车，等待放行。',['hold']);
      }else if(lastStage==='waiting'&&pit.stage==='out'&&heldCall)say('可以放车，注意来车。',['green']);
      else if(lastStage==='exit'&&!pit.stage)say('出站完成，请接管车辆。',['rejoin']);
      else if(!pit.stage&&status.stage===4&&status.flat!==lastFlat){
        alertLevel=4;lastFlat=status.flat;
        if(wing>(p.wingNotice||0)){
          p.wingNotice=wing;
          say(...addStructural([status.line+wingCall[0],[...status.voice,...wingCall[1]]]));
        }else say(...addStructural([status.line,status.voice]));
      }else if(!pit.stage&&wing>(p.wingNotice||0)){
        p.wingNotice=wing;say(...addStructural(wingCall));
      }else if(!pit.stage&&p.mechanical?.reduction>.06&&p.mechanical.notice<2){
        p.mechanical.notice=2;
        say('动力单元过热，已限制输出。松油降温，尽快进站。',['limp']);
      }else if(!pit.stage&&p.mechanical?.leak&&p.mechanical.notice<1&&!sound.busy){
        p.mechanical.notice=1;
        say('散热回路泄漏，留意水温，进站检修。',['coolant']);
      }else if(!pit.stage&&p.damage.nose>.01&&!p.noseNotice&&!sound.busy){
        p.noseNotice=true;say('车头结构损坏 '+pc(p.damage.nose)+'%，进站无法修复，请降低车速。',['noseStop']);
      }else if(pit.advised!==lastAdvice&&pit.planned&&!pit.stage&&pit.advised>=0){
        const i=pit.riskWheel,loss=gripLoss(tyres[p.compound],p.wheels[i]);
        say(wheelNames[i]+'轮抓地力损失 '+loss+'%，预计撑不到下圈结束。本圈进站，已预约'+tyres[pit.next].name+'。按 B 取消。',
          [wheelVoice[i],'gripLoss',loss,'forecast',pit.next,'cancelBox']);
        alertLevel=status.stage;weatherId=pit.adviceId;
      }else if(pit.activated&&!pit.stage&&!sound.busy&&!sound.choosing){
        pit.activated=false;
        if(pit.planned){
          const recommendation=forecastTip(race);
          if(recommendation.reason!=='finish'&&recommendation.next!==tyreFamily(pit.next)){
            say(...withTip(race,['已到计划进站圈，原定'+tyres[pit.next].name+'。路况和原计划不符，请复核选胎。',['planOriginal',pit.next,'planWarn']],recommendation));
          }else say('已到计划进站圈，本圈结束换'+tyres[pit.next].name+'。',['planActive',pit.next]);
        }
      }else if(pit.weatherChoice&&pit.adviceId!==weatherId&&!pit.stage&&pit.cancelled!==Math.floor(p.s/LEN)
        &&mod(p.s)<pitCommit&&race.time-weatherTime>9&&((race.time>=until&&!sound.busy)||pitCommit-mod(p.s)<520)){
        if(tyreFamily(pit.weatherChoice)!==p.wxTold||race.time-(p.wxAt??-99)>26){
          const weatherChange=changedWeather(race);
          say(...(weatherChange||weatherCall(race)));weatherTime=race.time;
        }
        weatherId=pit.adviceId;
      }else if(p.blue&&(!wasBlue||race.time-lastBlue>12)&&race.time-lastBlue>5){
        lastBlue=race.time;wasBlue=true;say('蓝旗，#'+p.blue.number+' 即将套圈。保持一侧，松油让行。',['blue']);
      }else if(!pit.stage&&status.stage>alertLevel&&(status.stage>=3||race.time-lowSince>1.5&&race.time>until)){
        say(status.line,status.voice);alertLevel=status.stage;
      }else if(!critical&&Math.max(p.damage.rear,p.damage.body)>=CAUTION)say('车损严重，请尽快进站维修。',['critical']);
      else if(race.lastHit>lastHit&&damageLevel(p)>.18&&race.time>until+1)request(1);
      else if(!pit.stage&&!sound.choosing){
        const incident=race.qual?qualMessage(race,sound.busy||race.time<until):null;
        if(incident)say(...incident);
        else if(!sound.busy&&race.time>=until){
        const actual=changedWeather(race);
        const wx=!actual&&radarAuto(race);
        const line=actual||(wx?withTip(race,wx):paceCall(race,window)||wearAdvice(race,window));
        if(line)say(...line);
        }
      }
      if(!p.blue)wasBlue=false;
      if(!status.stage&&status.loss<14)alertLevel=0;

    }
    critical=damageLevel(p)>=CAUTION;
    lastAdvice=pit.advised;prev=race.time;lastHit=race.lastHit;lastStop=pit.count;lastStage=pit.stage;
  }
  return {update,request,say,get window(){return window}};
}
