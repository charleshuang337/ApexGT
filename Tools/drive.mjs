import {initDeck,saveDeck,deckAction,deckView} from '../Simulation/music.js';
import {controllerSettings,setControl,axisSample} from '../Simulation/control-profiles.js';
import {grip,wheelButton,driverTick} from '../Simulation/driver-gestures.js';
import viewpoints from '../Simulation/cameras.json' with {type:'json'};
import {finishRunout,sceneCount,openMoment,takeControl,directedInputs,advanceMoment,momentView} from '../Simulation/moments.js';
import {steeringFeel} from '../Simulation/steering-feel.js';
import {beginCoach,coachTick,coachView,rimVoice} from '../Simulation/coach.js';
import clips from '../Content/Drive/voice.json' with {type:'json'};
// This is the pure simulation adapter used by ApexGT, the desktop HUD and the offline test runner.
// JSON is only used for one input sample and one visual snapshot per rendered frame.
import {tuneOptions,equip,gearRequest,selectShift} from './dynamics.mjs';
import {Race,STEP,START,optionsFor,levels,gapTo} from '../Simulation/race.js';
import {spec,entries,vehicles,series,drivers} from '../Simulation/vehicles.js';
import {startsWet,skyLabel,rainfall,fixedRain,recommendedWet} from '../Simulation/conditions.js';
import {tyres,gripLoss,paceBand,paceGrip,frontEfficiency,AERO} from '../Simulation/physics.js';
import {mod,clamp,frame,vehicleFrame,LEN,point,corners,circuit,circuits} from '../Simulation/track.js';
import {racingLine,guideScale,guideColor} from '../Simulation/sprint.js';
import {starGuide} from '../Simulation/optimal.js';
import {pitEntry} from '../Simulation/pit.js';
import {teamRadio,call} from '../Simulation/radio.js';

// Snapshots consist of numbers, arrays and plain objects. Do not stringify away Infinity
// or manufacture references to the live wheels when unwinding a pit stop.
globalThis.structuredClone??=function clone(x){
  if(!x||typeof x!=='object')return x;
  if(Array.isArray(x))return x.map(clone);
  if(ArrayBuffer.isView(x))return x.slice();
  const y={};for(const k in x)y[k]=clone(x[k]);return y;
};
const settings=['laps','opponents','level','compound','manual','wear','damage','tow','dirty','line','weather','pattern','light'];
const tuneKeys=['sim','shift','abs','tc','bias','stick','rumble'];
const groups=Object.keys(series),tracks=Object.keys(circuits);
const rot=(a,k,d)=>a[(a.indexOf(k)+a.length+d)%a.length];
const cycle=(a,k,d)=>a[(k+d+a.length)%a.length];
const race=new Race();
let deck,controls,firstWheel=true,rim=false;
let table=false,engineer,order=[],standingsAt=-1;
let mode='race',ui='',menu=0,draft={},record={},cam=0,muted=false,quality=1,tele=false,radio=false;
let rate=1,acc=0,save=false,ready=false;
let voice=[],subtitle='',until=0,recordSet=false,summary=null,prevState='',numBuffer='';
let lineKey='',guide,changed=true,showLine=true,lesson=1;
let previous=null,trackside=false,handsView=false;
const saveKey=()=>(race.me.weather==='drizzle'?'drizzle/':race.me.weather==='rain'?'wet/':race.climate.dynamic?'dynamic/'+race.climate.pattern+'/':'')+(race.me.rig?'pro/':'')+race.mode+'/'+circuit.id+'/'+(spec(race.me).category==='f1'?'f1':race.me.vehicle);
let introVersion=0,coach=null,homeIndex=0,moment=null;
const tiles=['start','J','K','weatherMenu','G','mode','L','O','U'];
function init(p={},startup=false){
  if(!p||typeof p!=='object')p={};
  introVersion=p.introVersion===1?1:0;coach=null;moment=null;
  mode=p.mode==='time'?'time':'race';
  cam=[0,1,2,3,4,5].includes(p.cam)?p.cam:0;
  quality=[0,1,2,3].includes(p.quality)?p.quality:1;
  muted=!!p.muted;deck=initDeck(p.music);
  record=p.records&&typeof p.records==='object'?p.records:{};
  const options={...optionsFor(p.options||{}),light:p.options?.light,tuning:tuneOptions(p.options?.tuning)};
  controls=controllerSettings(p.controls,options);firstWheel=true;rim=false;
  applyScheme(options);
  reset(mode,options);ready=true;
  if(startup&&!introVersion){ui='welcome';menu=0}
}
function applyScheme(options){
  const curr=controls[controls.mode];
  options.manual=!!curr.manual;
  options.tuning={...options.tuning,shift:!!curr.shift};
}
function changeControl(k,d){
  if(moment||race.demo||!['ready','paused'].includes(race.state))return;
  if(['scheme','wheel','keyboard'].includes(k))firstWheel=false;
  setControl(controls,k,d);applyScheme(race.options);applyScheme(draft);
  selectShift(race.me,spec(race.me),race.options.tuning.shift);
  save=true;
}
function reset(next=mode,opts=race.options){
  if(coach){cam=coach.cam;coach=null}
  race.reset(next,opts);handsView=false;trackside=false;previous=null;race.results=null;homeIndex=0;
  race.options.tuning=tuneOptions(opts.tuning);
  race.options.light=['auto','day','sunset'].includes(opts.light)?opts.light:'auto';
  if(!race.demo)equip(race.me,spec(race.me),race.options.tuning);
  ui='';radio=tele=false;rate=1;showLine=true;acc=0;voice=[];subtitle='';until=-1;summary=null;
  table=false;standingsAt=-1;engineer=teamRadio(race,{say,get busy(){return race.time<until},stopRadio(){until=-1;subtitle='';voice=[]}});prevState='';recordSet=false;
  lineKey='';guide=null;draft={...race.options,tuning:{...race.options.tuning}};lesson=1;numBuffer='';changed=true;
}
function say(text,words){
  radio=false;voice=words.map(word=>rim&&rimVoice[word]||String(word));
  subtitle=rim?text.replaceAll('按 B','十字键向下').replaceAll('按 V','十字键向左'):text;
  const seconds=voice.reduce((s,id)=>s+(clips[id]?.[1]||0)/16000,0);
  until=race.time+Math.max(4.1,seconds+.65,text.length*.122);
}
function timing(){
  if(!table)return null;
  if(standingsAt<0||Math.abs(race.time-standingsAt)>.18){
    standingsAt=race.time;
    const sorted=race.cars.slice().sort((a,b)=>Number(!!a.retired)-Number(!!b.retired)||b.s-a.s||(a.finish||Infinity)-(b.finish||Infinity));
    order=sorted.map(c=>({id:c.id,vehicle:c.vehicle,number:c.number,last:c.lastLap,retired:!!c.retired,
      gap:sorted[0].s-c.s,pit:!!c.pit.stage,finish:!!c.finish,delta:c.lastLap&&race.me.lastLap?c.lastLap-race.me.lastLap:null}));
  }
  return order;
}
function chooseCar(id){
  const m=vehicles[id];if(!m)return;
  if(m.category!==spec(draft).category)draft.laps=m.laps;
  if(id!==draft.vehicle){draft.vehicle=id;draft.number=m.number}
  numBuffer='';
}
function selectClimate(k,v){
  draft[k]=v;
  if(startsWet(draft))draft.compound=recommendedWet(draft);
  else if(['wet','inter'].includes(draft.compound))draft.compound='medium';
}
function config(i,d){
  menu=i;
  const k=settings[i],a=draft[k];
  if(i<2)draft[k]=clamp(a+d,i===0?1:0,i===0?20:11);
  else if(i===2||i===3)draft[k]=rot(Object.keys(i===2?levels:tyres),a,d);
  else if(k==='weather'||k==='pattern'){
    selectClimate(k,rot(k==='weather'?['clear','overcast','drizzle','rain','dynamic']:['shower','front','clearing'],a,d));
  }
  else if(k==='light')draft.light=rot(['auto','day','sunset'],a,d);
  else if(k==='line')draft.line=rot(['off','all','corners'],a,d);
  else if(k)draft[k]=!a;
}
function back(){
  ui='';draft={...race.options,tuning:{...race.options.tuning}};numBuffer='';radio=false;homeIndex=0;
}
function guidedLap(){
  introVersion=1;save=true;reset('star');race.start();
  coach=beginCoach(race,cam);rate=coach.rate;
}
function learningInput(key){
  if(key==='Escape'||key==='home'||key==='back'||key==='U'){reset();return}
  if(key==='practice'||key==='Enter'){reset();race.start();return}
  if(key==='P'){race.pause();return}
  if(key==='C')cam=cam>=3?0:(cam+1)%3;
  else if(key==='F4')cam=cam===3?4:cam===4?0:3;
  else if(key==='H'){tele=!tele;radio=false}
  else if(key==='T'){radio=!radio;tele=false}
  else if(/^[1-5]$/.test(key))engineer.request(+key);
  else if(key==='I'){showLine=!showLine;lineKey=''}
  else if(key==='V')coach.tyre=rot(['soft','medium','hard','inter','wet'],coach.tyre,1);
  else if(key==='B')coach.pit=!coach.pit;
  const topic=coach.topics[coach.index];
  if(topic&&(key===topic[3]||(key==='SpaceBar'&&topic[0]==='ers')||
    (key==='F4'&&topic[0]==='sight')||(key==='B'&&topic[0]==='box')))coach.tried=true;
}
function startMoment(id,drive){
  const home=moment?.home??{mode,cam,options:race.options};
  moment=openMoment(id,home,reset,race);
  cam=moment.cam;
  if(drive)takeControl(moment,race);
}
function leaveMoment(picker){
  const {id,home}=moment;
  moment=null;cam=home.cam;reset(home.mode,home.options);
  if(picker){ui='moments';menu=id}
}
function momentInput(key,idx,step){
  if(key==='SpaceBar'&&ui)key='take';
  if(ui==='moments'){
    if(['Escape','back','F7','home'].includes(key))back();
    else if(['Left','Right','Up','Down'].includes(key))menu=(menu+step+sceneCount)%sceneCount;
    else if(key==='moment'&&Number.isInteger(idx)&&idx>=0&&idx<sceneCount)menu=idx;
    else if(['Enter','watch','take'].includes(key))startMoment(menu,key==='take');
    return;
  }
  if(['Escape','back','home','F7'].includes(key))return leaveMoment(key==='F7');
  if(key==='watch'||key==='take'||key==='N'||ui==='momentend'&&key==='Enter')
    return startMoment(moment.id,key==='take'||key!=='watch'&&moment.drive);
  if(ui==='momentend')return;
  if(key==='Enter'&&!moment.drive){takeControl(moment,race);return}
  if(key==='P'||key==='Enter'&&race.state==='paused'){race.pause();return}
  if(key==='C'||key==='F4'){
    moment.autoCam=false;
    cam=key==='C'?(cam>=3?0:(cam+1)%3):(cam===3?4:cam===4?0:3);
  }
}
function act(a){
  const [key,val,param]=a.split(':'),n=Number(val),left=key==='Left',right=key==='Right',up=key==='Up',down=key==='Down';
  const enter=key==='Enter',cancel=key==='Escape'||key==='back';
  const d=left||up?-1:1;
  if(key==='control'){changeControl(val,+param);return}
  if(key==='blur'){if(['running','countdown'].includes(race.state))race.pause();return}
  if(key==='M'){muted=!muted;save=true;return}
  const playback=deckAction(deck,race,key,val,Number(param));
  if(playback){if(playback===2)save=true;return}
  if(key==='quality'){quality=(quality+1)%4;save=true;return}
  if(!ui&&race.state!=='ready'){
    if(key==='F8'){handsView=!handsView;return}
    if(key==='C'||key==='F4'||key==='rearAxle'||key==='F3'&&race.demo)handsView=false;
    if(!moment&&race.state==='running'&&(!race.demo||coach||key==='H'||key==='I'))
      wheelButton(race.me,race.time,key);
  }
  if(moment||ui==='moments')return momentInput(key,n,d);
  if(key==='F7'&&!ui&&race.state==='ready'){ui='moments';menu=0;return}
  if(ui==='welcome'){
    if(left||up||right||down)menu=1-menu;
    if(key==='learn'||key==='U'||enter&&menu===0)guidedLap();
    else if(cancel||key==='skip'||enter&&menu===1){introVersion=1;save=true;back()}
    return;
  }
  if(ui==='learned'){
    if(enter||key==='practice'){reset();race.start()}
    else if(key==='U'||key==='learn')guidedLap();
    else if(cancel||key==='home')reset();
    return;
  }
  if(coach)return learningInput(key);
  if(!ui&&race.state==='ready'&&(key==='U'||key==='learn')){guidedLap();return}
  if(ui==='tune'){
    if(enter||cancel||key==='confirm'||key==='tuning'||key==='G'){ui='setup';menu=0;return}
    if(up||down)menu=(menu+d+tuneKeys.length)%tuneKeys.length;
    if(key==='tune'||left||right||key==='SpaceBar'){
      if(key==='tune')menu=clamp(n,0,tuneKeys.length-1);
      const k=tuneKeys[menu],v=draft.tuning;
      if(k==='bias'||k==='stick'){
        v[k]+=(k==='bias'?1:5)*(key==='tune'?Number(param):d);
      }else v[k]=!v[k];
      draft.tuning=tuneOptions(v);
    }
    return;
  }
  if(ui==='setup'&&(key==='tuning'||key==='Y')){ui='tune';menu=0;return}
  if(ui){
    if(cancel||key===({track:'K',garage:'J',setup:'G',lesson:'lesson'})[ui])return back();
    if(enter||key==='confirm'){
      if(ui==='lesson'){
        const opts={...race.options};
        race.seekTurn(lesson);
        race.options.light=opts.light;race.options.tuning=opts.tuning;previous=null;acc=0;lineKey='';return back();
      }
      Object.assign(controls[controls.mode],{manual:!!draft.manual,shift:!!draft.tuning.shift});
      save=true;reset(mode,draft);return;
    }
    if(ui==='track'){
      if(key==='track'&&tracks.includes(val))draft.track=val;
      else if(up||down||left||right)draft.track=rot(tracks,draft.track,d);
    }else if(ui==='garage'){
      const v=spec(draft),group=v.category;
      if(key==='series'&&groups.includes(val))chooseCar(entries[val][0].key);
      else if(key==='car')chooseCar(val);
      else if(left||right)chooseCar(entries[rot(groups,group,d)][0].key);
      else if(up||down)chooseCar(rot(entries[group],v,d).key);
      else if(key==='num'){draft.number=clamp(n,1,99);numBuffer=''}
      else if(key==='inc'||key==='dec'){draft.number=clamp(draft.number+(key==='inc'?1:-1),1,99);numBuffer=''}
      else if(/^[0-9]$/.test(key)){
        if(numBuffer.length>=2)numBuffer='';
        numBuffer+=key;draft.number=clamp(+numBuffer,1,99);
      }else if(key==='BackSpace'){numBuffer='';draft.number=v.number}
    }else if(ui==='setup'){
      if(key==='weather'&&['clear','overcast','drizzle','rain','dynamic'].includes(val)){
        selectClimate('weather',val);menu=10;return;
      }
      if(key==='pattern'&&['shower','front','clearing'].includes(val)){
        draft.weather='dynamic';selectClimate('pattern',val);menu=11;return;
      }
      if(up||down){const n=settings.length;menu=(menu+d+n)%n;if(menu===11&&draft.weather!=='dynamic')menu=(menu+d+n)%n;}
      else if(left||right||key==='SpaceBar')config(menu,d);
      else if(key==='option'&&n>=0&&n<settings.length)config(n,Number(param)||1);
    }else if(ui==='lesson'){
      if(key==='turn'&&corners[n-1]){lesson=n;return act('confirm')}
      if(up||down||left||right)lesson=(lesson-1+d+corners.length)%corners.length+1;
    }
    return;
  }
  if(key==='I'&&!race.demo){
    const v=race.options.line=rot(['off','all','corners'],race.options.line,1);
    save=true;lineKey='';
    if(race.state==='running')say('建议走线 · '+({off:'全关',all:'全开',corners:'弯道显示'})[v],[]);
    return;
  }
  if(key==='rearAxle'){trackside=false;cam=cam===5?0:5;save=true;return}
  if(key==='F3'&&race.demo){trackside=!trackside;return}
  if(key==='F4'){trackside=false;cam=cam===3?4:cam===4?0:3;save=true;return}
  if(key==='C'){if(trackside){trackside=false;return;}cam=cam>=3?0:(cam+1)%3;save=true;return}
  if((cancel&&['finished','retired'].includes(race.state))||key==='home'||key==='back'){reset();return}
  if(key==='N'){reset(race.mode);race.start();return}
  if(race.state==='ready'){
    if(left||right||down){homeIndex=(homeIndex+d+tiles.length)%tiles.length;return}
    if(enter&&homeIndex!==0)return act(tiles[homeIndex]);
    if(key==='Y'||key==='weatherMenu'){
      ui='setup';draft={...race.options,tuning:{...race.options.tuning}};menu=10;return;
    }
    if(key==='K'||key==='G'||key==='J'){
      ui=({K:'track',G:'setup',J:'garage'})[key];menu=0;draft={...race.options,tuning:{...race.options.tuning}};return;
    }
    if(key==='mode'||key==='Tab'){mode=mode==='race'?'time':'race';save=true;reset();return}
    if(key==='O'||key==='L'){reset(key==='O'?'star':'demo');race.start();return}
    if(enter||key==='start'||key==='W'||up){race.start();return}
    return;
  }
  if(race.demo){
    if(cancel){reset();return}
    if(key==='W'&&race.state==='finished'){reset();race.start();return}
    if(key==='I'){showLine=!showLine;lineKey='';return}
    if(key==='practice'){reset();race.start();return}
    if(key==='lesson'||key==='K'){ui='lesson';lesson=race.hint.c[1];return}
    if(key==='rate'||key==='V'){rate=rot([1,2,3,.5,.25],rate,1);return}
    if(key==='SpaceBar'){race.pause();return}
    if((key==='jump'||left)&&race.history.frames.length&&race.state!=='finished'){
      const h=race.history,goal=race.time-5;
      while(h.frames.length>1&&h.frames.at(-1).time>goal)h.frames.pop();
      h.step(race,true);h.active=false;h.tick=0;return;
    }
  }
  if(cancel&&table){table=false;return}
  if(cancel&&radio){radio=false;return}
  if(cancel||key==='P'){race.pause();return}
  if(enter&&race.state==='paused'){race.pause();return}
  if(enter&&['finished','retired'].includes(race.state)){reset(race.mode);race.start();return}
  if(key==='R'&&race.me.retired){race.rewindIncident();acc=0;return}
  if(key==='H'){table=false;tele=!tele;return}
  if(key==='Tab'||key==='rank'){table=!table;tele=false;standingsAt=-1;return}
  if(race.state!=='running'||race.demo)return;
  if(key==='E'||key==='Z')gearRequest(race.me,spec(race.me),key==='E'?1:-1);
  if(key==='X'){race.recover();if(!race.me.v&&(race.me.rig||race.me.box))(race.me.rig||race.me.box).ratio=1}
  if(key==='T')radio=!radio;
  if(/^[1-5]$/.test(key)||key==='6'&&radio)engineer.request(+key);
  if(key==='B'&&!race.me.pit.stage){
    race.togglePit();if(race.me.pit.planned)say(...call(race,4));else say('取消进站，留在赛道。',['cancel']);
  }
  if(key==='V'&&race.me.pit.stage!=='box'){
    race.cycleTyre();const t=race.me.pit.next;say('下一套轮胎选用'+tyres[t].name+'。',['chosen',t]);
  }
}
function endRace(){
  if(race.results&&race.state==='finished'){
    const untilMs=Date.now()+5;
    do{race.partials()}while(race.results&&Date.now()<untilMs);
    if(summary){summary.podium=race.podium;summary.pending=!!race.results}
  }
  if(summary||race.state!=='finished')return;
  const timed=race.laps.slice(race.startOffset?1:0);
  const best=timed.length?timed.reduce((a,b)=>a.time<b.time?a:b):race.laps[0];
  if(!best)return;
  const times=[0,...best.sectors];
  summary={pending:!!race.results,fast:best.time,valid:!!timed.length,sectors:times.slice(1).map((t,i)=>t-times[i]),podium:race.podium};
  const k=saveKey();
  if(!race.demo&&timed.length&&(!record[k]||best.time<record[k])){
    recordSet=true;record[k]=best.time;save=true;
  }
}
function guideLine(){
  const type=race.demo?(showLine?'all':'off'):race.options.line;
  if(type==='off'||race.me.pit.stage||race.me.retired){lineKey='';return null;}
  const start=Math.floor(race.me.s/3)*3;
  const v=spec(race.me),band=paceBand(race.me);
  const scale=race.star?(race.climate.dynamic?Math.sqrt(paceGrip(race.me)):1):
    guideScale(race.me)*Math.sqrt(paceGrip(race.me)/band);
  const top=(race.star?(v.category==='f1'?390:v.max*1.052):v.max)/3.6;
  const key=[start,race.me.v,scale,type].join('/');
  if(lineKey===key)return null;
  lineKey=key;
  const sample=s=>race.star?starGuide(race.solution,s):racingLine(spec(race.me),s,band);
  const pts=[];
  for(let s=start;s<start+156;s+=3){
    const {offset,braking,limit}=sample(s),u=sample(s+1.75).offset;
    if(type==='corners'&&!braking&&![0,28,55,-22].some(d=>Math.abs(frame(s+d).k)>.00155||sample(s+d).braking))continue;
    const rgb=guideColor(race.me.v,limit,top,scale,race.star).map(x=>Math.round(255*Math.sqrt(x)));
    pts.push((rgb[0]<<16)|(rgb[1]<<8)|rgb[2],...point(s,offset-.33,.065),...point(s,offset+.33,.065),
      ...point(s+1.75,u+.19,.065),...point(s+1.75,u-.19,.065));
  }
  return pts.length?pts:[-1];
}
// Sample the last completed physics interval exactly once. The official timing,
// collision, tyre, pit and replay states above remain on the 120 Hz clock.
function sampleBeforeStep(c){
  return {s:c.s,x:c.x,handwheel:c.handwheel,aero:c.aero||0,yaw:c.yaw,v:c.v,angle:c.angle,acc:c.acc,latAcc:c.latAcc,steer:c.steer,
    pit:c.pit.stage,spin:c.wheels.map(w=>w.spin),collapse:c.wheels.map(w=>w.collapse||0)};
}
function visual(c){
  const a=previous?.[c.id];
  if(!a||race.history.active||c.finish||c.retired||a.pit!==c.pit.stage||
     Math.abs(a.s-c.s)>6||Math.abs(a.x-c.x)>1.6||c.v===0&&a.v>5)return c;
  const alpha=clamp(acc/STEP),delta=c.yaw-a.yaw;
  const q={...c,yaw:a.yaw+alpha*Math.atan2(Math.sin(delta),Math.cos(delta)),prevSpin:a.spin,prevCollapse:a.collapse,alpha};
  for(const k of ['s','x','v','angle','acc','latAcc','steer'])q[k]=a[k]+alpha*(c[k]-a[k]);
  if(Number.isFinite(a.handwheel)&&Number.isFinite(c.handwheel))q.handwheel=a.handwheel+alpha*(c.handwheel-a.handwheel);
  q.aero=a.aero+alpha*((c.aero||0)-a.aero);
  return q;
}
// A fixed binary lane for visible rivals only. The player's full telemetry,
// human-readable events and variable-size pit data stay on the normal route.
// Order must agree with FOpponentView and Tools/rival-buffer.js.
const rivalStride=82,rivalBuffer=new Float64Array(11*rivalStride);
globalThis.apexRivals=rivalBuffer.buffer;
const surfaceCode={track:0,paint:1,curb:2,concrete:3,apron:4,grass:5,gravel:6};
function sendRival(c,p,base,rolling,frontG){
  const d=rivalBuffer;
  let n=(c.id-1)*rivalStride;
  d[n++]=-p.z*100;d[n++]=p.x*100;d[n++]=p.y*100+.8;
  d[n++]=Math.atan2(p.dx,-p.dz);d[n++]=Math.atan(p.grade);d[n++]=p.bank;d[n++]=c.yaw;
  d[n++]=c.aero||0;d[n++]=c.v;d[n++]=c.brake;d[n++]=c.angle;d[n++]=c.acc;d[n++]=c.latAcc;d[n++]=frontG;
  d[n++]=c.damage.front;d[n++]=c.damage.nose||0;d[n++]=c.damage.rear;d[n++]=c.damage.body;
  for(let i=0;i<4;i++){
    const w=c.wheels[i];
    d[n++]=wheelAngle(c,w,i);d[n++]=w.wear;d[n++]=w.damage;d[n++]=w.temp;
    d[n++]=w.usage;d[n++]=surfaceCode[w.surface];d[n++]=w.load;d[n++]=w.slip;
    d[n++]=+w.flat;d[n++]=0;d[n++]=+!!w.locked;d[n++]=w.water??c.water??0;
    d[n++]=w.onRoadX??c.x;d[n++]=w.onRoadS??c.s;d[n++]=angularVelocity(c,w,rolling);d[n++]=compression(c,w,i);
  }
  return {...base,block:c.id,compound:c.compound,pit:c.pit,crash:c.retired||false,boost:c.boost};
}
const wheelAngle=(c,w,i)=>c.prevSpin&&Math.abs(w.spin-c.prevSpin[i])<10?c.prevSpin[i]+(w.spin-c.prevSpin[i])*c.alpha:w.spin;
const angularVelocity=(c,w,rolling)=>rolling&&!w.locked&&c.v>0?(w.spin-(w.lastSpin??w.spin))/STEP:0;
const compression=(c,w,i)=>c.prevCollapse?c.prevCollapse[i]+((w.collapse||0)-c.prevCollapse[i])*c.alpha:w.collapse||0;
function renderCar(c,packed=false){
  const d=c.id?gapTo(race.me,c):0;
  const beyond=finishRunout(c,race.time);
  const visible=!c.id||(beyond<375&&d<600&&d>-350&&(!c.retired||c.retired.elapsed<4.8));
  const base={id:c.id,water:c.water||0,film:c.film||0,flow:c.flow||0,vehicle:c.vehicle,number:c.number,s:c.s,x:c.x,gap:d,stage:c.pit.stage,visible,finish:c.finish};
  if(c.retired)base.retired=true;
  if(!visible)return base;
  const p=vehicleFrame(beyond?{...c,s:c.s+beyond}:c);
  const rolling=(race.state==='running'||race.state==='retiring'||race.state==='countdown')&&!race.history.active;
  const frontG=AERO*c.v*c.v*spec(c).aero*.454*frontEfficiency(c)*(1-(c.rig&&c.aero ? .18*c.aero:0))/9.81;
  if(packed&&c.id>0&&c.id<=11)return sendRival(c,p,base,rolling,frontG);
  const wheels=c.wheels.map((w,i)=>[wheelAngle(c,w,i),w.wear,w.damage,w.temp,w.usage,w.surface,w.load,w.slip,+w.flat,c.id?0:gripLoss(tyres[c.compound],w),+!!w.locked,w.water??c.water??0,w.onRoadX??c.x,w.onRoadS??c.s,angularVelocity(c,w,rolling),compression(c,w,i)]);
  return {...base,frontG,xyz:[-p.z*100,p.x*100,p.y*100+.8],pose:[Math.atan2(p.dx,-p.dz),Math.atan(p.grade),p.bank,c.yaw],
    wheels,handwheel:c.handwheel??undefined,compound:c.compound,aero:c.aero||0,v:c.v,brake:c.brake,angle:c.angle,acc:c.acc,lat:c.latAcc,damage:c.damage,
    pit:c.pit,crash:c.retired||false,boost:c.boost};
}
function broadcast(car){
  if(!trackside||!race.demo)return null;
  const shots=viewpoints[circuit.id];
  let lo=0,hi=shots.length;
  while(lo+1<hi){
    const k=(lo+hi)>>1;
    if(shots[k][0]<=car.s)lo=k;else hi=k;
  }
  const [,station,x,h,span]=shots[lo],p=point(station,x,h);
  return {station,pos:[-100*p[2],100*p[0],100*p[1]],along:station-car.s,side:Math.sign(x),span};
}
// Integrate the speed, not elapsed time multiplied by the current rain intensity.
// An absolute integral is seekable and independent of replay speed and frame cadence.
const stormKnots=new Map();
function wiperTurns(weather,t,count){
  const hz=x=>.36+.76*x;
  const lead=START-count;
  if(!weather.dynamic)return (lead+t)*hz(weather.rain);
  const {duration,pattern}=weather,N=1000;
  if(!stormKnots.has(pattern)){
    const table=new Float64Array(N+1);
    for(let i=1;i<=N;i++)table[i]=table[i-1]+hz(rainfall(pattern,(i-.5)/N))/N;
    stormKnots.set(pattern,table);
  }
  const table=stormKnots.get(pattern);
  const q=clamp(t/duration)*N,j=Math.min(N-1,Math.floor(q));
  return lead*hz(rainfall(pattern,0))+duration*(table[j]+(q-j)*(table[j+1]-table[j]))+
    Math.max(0,t-duration)*hz(rainfall(pattern,1));
}
function raceWeekend(r,time){
  const c=r.me;
  const caution=[];
  let racing=0;
  for(const o of r.cars){
    if(o.retired&&o.retired.elapsed<4.8)caution.push(mod(o.s));
    if(!o.id||o.pit.stage||o.retired||o.finish||c.pit.stage)continue;
    if(c.v>18&&Math.abs(o.s-c.s)<6&&Math.abs(o.x-c.x)<7)racing=.29;
  }
  const intensity=Math.max(c.cheer||0,racing,r.state==='finished'?1:0);
  return {time:time+2.6-r.count,reaction:intensity,blue:!!c.blue,caution};
}
function tick(msg){
  const data=JSON.parse(msg);
  if(!ready)init(data.profile,true);
  const {dt=0,gas=0,brake=0,steer=0,boost=false,rewind=false,actions=[]}=data;
  voice=[];save=false;changed=false;
  if(data.wheelConnected&&firstWheel&&race.state==='ready'){
    if(controls.mode!=='wheel')changeControl('wheel',1);
    firstWheel=false;
  }
  rim=!!data.wheelConnected&&controls.mode==='wheel';
  for(const a of actions)act(a);
  rim=!!data.wheelConnected&&controls.mode==='wheel';
  const axis=axisSample(controls,spec(race.me),data.wheel);
  const wheel=controls.mode==='wheel'&&Number.isFinite(data.wheel)&&!steer;
  if(!ui&&['running','countdown','retiring'].includes(race.state)){
    acc+=clamp(dt,0,.2)*(race.demo&&!rewind?rate:1);
    const input={gas,brake,steer:wheel?axis.applied:steer,wheel,
      handwheel:axis.applied*axis.range*Math.PI/360,boost,clutch:clamp(data.clutch||0),rewind:!moment&&rewind};
    while(acc>=STEP-1e-9){
      if(acc<2*STEP-1e-9)previous=rewind||race.history.active?null:race.cars.map(sampleBeforeStep);
      if(!rewind&&race.history.active&&!race.demo)selectShift(race.me,spec(race.me),race.options.tuning.shift);
      const before=race.me.gear,command=moment&&!moment.drive?directedInputs(moment):input;
      race.step(command);acc-=STEP;
      if(race.state==='running'&&!race.history.active){
        const c=race.me;
        driverTick(c,race.time,before,spec(c).manualERS&&(race.demo?c.boost||coach&&boost:command.boost));
      }
      if(moment){
        const ended=advanceMoment(moment,race);
        if(moment.autoCam)cam=moment.cam;
        if(ended){ui='momentend';previous=null;acc=0;break}
      }
    }
  }
  if(!moment)endRace();
  if(race.time>=until&&!voice.length)subtitle='';
  if(coach){
    if(race.state==='finished')ui='learned';
    else if(race.state==='running')coachTick(coach,race,word=>{
      radio=tele=false;subtitle='';until=-1;voice=[rim&&rimVoice[word]||word];
    });
  }else if(!moment)engineer.update();
  const viewed=race.cars.map(visual);
  const c=race.me,model=spec(c),hint=race.hint,p=frame(viewed[0].s+4);
  globalThis.apexWater=race.climate.grid?.buffer??null;
  const renderTime=Math.max(0,race.time-(viewed[0]!==c?STEP-acc:0));
  const forecast=ui==='setup'?Array.from({length:61},(_,i)=>draft.weather==='dynamic'?rainfall(draft.pattern,i/60):fixedRain(draft)):null;
  const info={state:race.state,music:deckView(deck,race),venue:raceWeekend(race,renderTime),feedback:steeringFeel(race,controls,rim&&!ui&&(!moment||moment.drive)),controls:{...controls,...axis,prompts:rim,present:!!data.wheelConnected,active:controls[controls.mode]},moment:momentView(moment,race),tutorial:coachView(coach,rim),pitWindow:engineer.window,ui,menu,homeIndex,forecast,mode:race.mode,cam:handsView?1:cam,handsView,hands:handsView||cam===1?grip(c,race.time):undefined,muted,quality,tele,radio,rate,subtitle,voice,showLine,lesson,
    trackCam:handsView?null:broadcast(viewed[0]),climate:{label:skyLabel(race.climate),screen:c.screen||0,spray:c.spray||0,streak:c.streak||0,sweep:wiperTurns(race.climate,renderTime,race.count),rain:c.rain,water:c.water,mean:race.climate.mean,cloud:c.cloud,tick:race.climate.tick,rows:race.climate.rows,
      line:race.climate.line,edge:race.climate.edge,dynamic:race.climate.dynamic,duration:race.climate.duration},
    manualBox:c.box||null,rig:c.rig||null,rank:race.rank||0,blue:c.blue,order:timing(),lastLap:c.lastLap,reset:changed,options:race.options,draft,rolling:race.rolling,track:circuit.id,category:model.category,
    cars:viewed.map(car=>renderCar(car,data.packed)),opponentStride:data.packed?rivalStride:undefined,renderTime,count:race.count,t:race.time,lap:race.lap,laps:race.length/LEN,lapTime:race.lapTime,
    sector:race.sectors.length,lastSplit:race.lastSplit,flash:race.flash,best:record[saveKey()]||0,recordSet,summary,
    max:race.max,impact:race.impact,notice:race.notice,rpm:c.rpm,gear:String(c.gear),power:c.power,gas:c.gas,
    off:c.off,blocked:c.blocked||false,skid:c.skid,curb:c.curb,steer:viewed[0].steer,tow:c.tow,turbulence:c.turbulence,
    turn:hint.c[1],distance:hint.d,target:hint.target,slow:hint.slow,braking:!!c.braking,
    brakeDist:mod(hint.c[0]-(c.brakeStart||c.s)),pitDist:mod(pitEntry-c.s),guide:guideLine(),
    ahead:[Math.atan2(p.dx,-p.dz),p.grade,p.bank],demo:race.demo,star:race.star,
    rewind:race.history.active,available:race.history.frames.length*.05,
    twilight:race.options.light==='sunset'?1:race.options.light==='day'?0:model.category==='lemans'?clamp(c.s/race.length*1.46-.25):0};
  if(save)info.profile={mode,controls,music:saveDeck(deck),cam:moment?.home.cam??coach?.cam??cam,introVersion,muted,quality,options:moment?.home.options??race.options,records:record};
  return JSON.stringify(info);
}
globalThis.apexFrame=tick;
// Native verification uses the same actions and the same 1/120 s solver.
globalThis.apex={race,init,reset,act,step:STEP,spec};
