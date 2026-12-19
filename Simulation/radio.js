import {radarView,radarCall,noteRadar,radarAuto} from './radar.js';
import {paceCall,updateTiming,orderOf} from './radio-timing.js';
import {tyres,damageLevel,wheelNames,gripLoss} from './physics.js';
import {mod,LEN,circuit} from './track.js';
import {strategyTyre,pitCommit,pitEntry,AUTO_WING,wingService} from './pit.js';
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
function weatherCall(race){
  const p=race.me,pit=p.pit,key=pit.weatherChoice;
  const drying=key==='medium'||key==='hard'||key==='inter'&&p.compound==='wet';
  const cause=drying?'dryLine':key==='wet'&&race.climate.line>.55?'deepWater':'wetLine';
  const condition=drying?'赛车线转干':key==='wet'?(race.climate.line<.55?'雨势增强':'积水较深'):'赛道湿滑';
  const manual=pit.chosen&&key!==pit.next;
  const hint=manual?'已保留自选'+tyres[pit.next].name+'，按 V 调整。':pit.planned?'已预约，按 B 取消。':'按 B 确认进站。';
  const words=[cause,'weatherBox',key];
  if(!manual&&!pit.planned)words.push('pitConfirm');
  return [condition+'，赛车线积水 '+pc(race.climate.line)+'%。建议本圈进站换'+tyres[key].name+'。'+hint,words];
}
export function call(race,topic){
  if(topic===7)return radarCall(race);
  if(topic===5)return lapRadio(race);
  if(topic===3||topic===4||topic===1){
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
export function teamRadio(race,sound){
  let window=null,until=-1,prev=0,lastStop=0,lastStage='',lastHit=0,heldSince=0,heldCall=false;
  let weatherId=0,weatherTime=-30,lastAdvice=-1,retiredCall=false,critical=false,alertLevel=0,lastFlat='0000',lastBlue=-20,wasBlue=false,lowSince=0;
  function say(line,words){until=race.time+Math.max(5.4,line.length*.15);sound.say(line,words)}
  function request(n){
    if(n===7){
      if(race.state!=='running'||!race.climate.dynamic||race.demo||race.history.active)return;
      const q=radarView(race);noteRadar(race,q);
      return say(...radarCall(race,q));
    }
    if(n===6){
      if(race.demo||race.me.retired||race.state!=='running')return;
      const c=race.me,p=c.pit;
      if(['box','waiting','out','lane','exit'].includes(p.stage))return say('维修方案已锁定，请等出站后再调整。',['wingLocked']);
      if(c.damage.front>=AUTO_WING){
        if(!p.stage)p.planned=true;
        return say('收到，已安排进站更换前翼。',['wingBooked']);
      }
      p.wingRequested=!p.wingRequested;
      if(!p.wingRequested)return say('取消换翼，保留换胎安排。',['noWing']);
      if(!p.stage)p.planned=true;
      return say('收到，已安排进站更换前翼。',['wingBooked']);
    }
    const message=call(race,n);
    if(message[1].includes('lostWing'))race.me.wingNotice=2;
    else if(message[1].includes('wingBox'))race.me.wingNotice=1;
    if(message[1].includes('noseStop'))race.me.noseNotice=true;
    say(...message);
  }
  function update(){
    const p=race.me,pit=p.pit;
    window=updateTiming(race);
    if(race.state==='retiring'){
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
    if(race.state!=='running'||race.demo||rewinding){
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
      }else if(pit.weatherChoice&&pit.adviceId!==weatherId&&!pit.stage&&pit.cancelled!==Math.floor(p.s/LEN)
        &&mod(p.s)<pitCommit&&race.time-weatherTime>9&&((race.time>=until&&!sound.busy)||pitCommit-mod(p.s)<520)){
        say(...weatherCall(race));weatherId=pit.adviceId;weatherTime=race.time;
      }else if(p.blue&&(!wasBlue||race.time-lastBlue>12)&&race.time-lastBlue>5){
        lastBlue=race.time;wasBlue=true;say('蓝旗，#'+p.blue.number+' 即将套圈。保持一侧，松油让行。',['blue']);
      }else if(!pit.stage&&status.stage>alertLevel&&(status.stage>=3||race.time-lowSince>1.5&&race.time>until)){
        say(status.line,status.voice);alertLevel=status.stage;
      }else if(!critical&&Math.max(p.damage.rear,p.damage.body)>=CAUTION)say('车损严重，请尽快进站维修。',['critical']);
      else if(race.lastHit>lastHit&&damageLevel(p)>.18&&race.time>until+1)request(1);
      else if(!sound.busy&&race.time>=until&&!pit.stage&&!sound.choosing){
        const line=(!sound.choosing&&radarAuto(race))||paceCall(race,window);
        if(line)say(...line);
      }
      if(!p.blue)wasBlue=false;
      if(!status.stage&&status.loss<14)alertLevel=0;

    }
    critical=damageLevel(p)>=CAUTION;
    lastAdvice=pit.advised;prev=race.time;lastHit=race.lastHit;lastStop=pit.count;lastStage=pit.stage;
  }
  return {update,request,say,get window(){return window}};
}
