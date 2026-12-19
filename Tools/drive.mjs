import {qualifyingView,qualifyingControl,nextRound,withdrawQualifying} from '../Simulation/qualifying.js';
import {sessions,createLobby,viewLobby,showPage,lobbyInput} from '../Simulation/lobby.js';
import {sampleRevs,revView} from '../Simulation/rev-cue.js';
import {radarView} from '../Simulation/radar.js';
import {speedOverGround,flowEfficiency} from '../Simulation/slide.js';
import {advisory} from '../Simulation/grip-guide.js';
import {tractionView} from '../Simulation/formula.js';
import {scatter} from '../Simulation/failures.js';
import {initDeck,saveDeck,deckAction,deckView} from '../Simulation/music.js';
import {controllerSettings,setControl,axisSample} from '../Simulation/control-profiles.js';
import {grip,wheelButton,driverTick} from '../Simulation/driver-gestures.js';
import viewpoints from '../Simulation/cameras.json' with {type:'json'};
import {finishRunout,sceneCount,openMoment,takeControl,directedInputs,advanceMoment,momentView} from '../Simulation/moments.js';
import {steeringFeel} from '../Simulation/steering-feel.js';
import {positionLesson,sampleGoal,goalView,goalSummary} from '../Simulation/academy.js';
import {coachTopics,beginCoach,coachTick,coachView,rimVoice} from '../Simulation/coach.js';
import clips from '../Content/Drive/voice.json' with {type:'json'};
// This is the pure simulation adapter used by ApexGT, the desktop HUD and the offline test runner.
// JSON is only used for one input sample and one visual snapshot per rendered frame.
import {tuneOptions,equip,gearRequest,selectShift} from './dynamics.mjs';
import {practiceMinutes,Race,STEP,START,grid,optionsFor,levels,gapTo} from '../Simulation/race.js';
import {spec,entries,vehicles,series,drivers} from '../Simulation/vehicles.js';
import {startsWet,skyLabel,rainfall,fixedRain,recommendedWet,rollClimate,randomClimate,initialTyre,gridSky,patternTypes,lights} from '../Simulation/conditions.js';
import {tyres,gripLoss,paceBand,paceGrip,frontEfficiency,AERO} from '../Simulation/physics.js';
import {mod,clamp,frame,vehicleFrame,LEN,point,corners,circuit,circuits} from '../Simulation/track.js';
import {advanceClimate,applyClimate} from '../Simulation/conditions.js';
import {offset,planForModel,guideScale,guideColor} from '../Simulation/sprint.js';
import {starGuide,followStar} from '../Simulation/optimal.js';
import {pitEntry,pitStopView} from '../Simulation/pit.js';
import {pitPlan,strategyCall,applyPlan} from '../Simulation/box-plan.js';
import {teamRadio,call,forecastTip} from '../Simulation/radio.js';

// Snapshots consist of numbers, arrays and plain objects. Do not stringify away Infinity
// or manufacture references to the live wheels when unwinding a pit stop.
globalThis.structuredClone??=function clone(x){
  if(!x||typeof x!=='object')return x;
  if(Array.isArray(x))return x.map(clone);
  if(ArrayBuffer.isView(x))return x.slice();
  const y={};for(const k in x)y[k]=clone(x[k]);return y;
};
const settings=['laps','opponents','level','compound','manual','wear','damage','tow','dirty','line','weather','pattern','light'];
const tuneKeys=['sim','shift','abs','tc','bias','stick','rumble','trim','balance','spring','frontP','rearP','diffDrive','diffCoast'];
const groups=Object.keys(series),tracks=Object.keys(circuits);
const rot=(a,k,d)=>a[(a.indexOf(k)+a.length+d)%a.length];
const cycle=(a,k,d)=>a[(k+d+a.length)%a.length];
const race=new Race();
let deck,controls,firstWheel=true,rim=false;
let table=false,engineer,order=[],standingsAt=-1;
let mode='race',ui='',menu=0,draft={},record={},cam=0,muted=false,quality=1,tele=false,radio=false;
let rate=1,acc=0,save=false,ready=false;
let callPages=null,strategy=null,spokenTip=null,voice=[],subtitle='',until=0,recordSet=false,summary=null,prevState='',numBuffer='';
let lineKey='',guide,changed=true,showLine=true,lesson=1;
let previous=null,trackside=false,handsView=false;
const saveKey=()=>(race.me.weather==='drizzle'?'drizzle/':race.me.weather==='rain'?'wet/':race.climate.dynamic?'dynamic/'+(race.climate.sequence?'random/'+race.climate.startTyre+'/':'')+race.climate.pattern+'/':'')+(race.me.rig?(spec(race.me).category==='f1'?'formula23/':'pro/'):'')+race.mode+'/'+circuit.id+'/'+(spec(race.me).category==='f1'?'f1':race.me.vehicle);
let weekendDraw=null;
let introVersion=0,coach=null,homeIndex=0,moment=null;
let academy=null,drill=null,learnedSet=new Set();
let lobby=createLobby(),qualified=null;
const entryKey=o=>[o.track,o.vehicle,o.number,o.opponents,o.level].join('/');
function positionGrid(){
  if(!qualified||race.mode!=='race')return;
  if(entryKey(race.options)!==qualified.key){qualified=null;return}
  const count=race.cars.length;
  const groups=race.cars.map(c=>qualified.entries.findIndex(t=>t.number===c.number&&t.vehicle===c.vehicle));
  if(groups.some(i=>i<0)||new Set(groups).size!==count||qualified.entries.length!==count){qualified=null;return}
  race.cars.forEach((c,i)=>{
    const place=groups[i]+1;
    const [x,s]=place===count?[0,0]:grid[count-place-1];
    c.grid=place;c.gridS=s;
    c.x=c.aim=x;c.s=race.startOffset+s-(race.rolling?START*80/3.6:0);
  });
  race.rank=race.me.grid;
}
function init(p={},startup=false){
  if(!p||typeof p!=='object')p={};
  weekendDraw=null;lobby=createLobby();qualified=null;
  introVersion=p.introVersion===1?1:0;coach=null;moment=null;
  academy=drill=null;learnedSet=new Set(Array.isArray(p.completed)?p.completed.filter(x=>typeof x==='string'&&x.length<=10).slice(0,10):[]);
  mode=p.mode==='time'?(startup?'qualifying':'time'):sessions.includes(p.mode)?p.mode:'race';
  cam=[0,1,2,3,4,5].includes(p.cam)?p.cam:0;
  quality=[0,1,2,3].includes(p.quality)?p.quality:1;
  muted=!!p.muted;deck=initDeck(p.music);
  record=p.records&&typeof p.records==='object'?p.records:{};
  const options={...optionsFor(p.options||{}),light:p.options?.light,tuning:tuneOptions(p.options?.tuning)};
  // A new player in an F1 car gets the updated model. Never overwrite
  // the classic/simulation choice stored by an earlier release.
  if(startup&&p.options?.tuning?.sim==null&&spec(options).category==='f1')options.tuning.sim=true;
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
  if(drill||moment||race.demo||!['ready','paused'].includes(race.state))return;
  if(['scheme','wheel','keyboard'].includes(k))firstWheel=false;
  setControl(controls,k,d);applyScheme(race.options);applyScheme(draft);
  selectShift(race.me,spec(race.me),race.options.tuning.shift);
  save=true;
}
function reset(next=mode,opts=race.options,transfer=null){
  if(coach){cam=coach.cam;coach=null}
  if(randomClimate(opts)&&!weekendDraw){
    weekendDraw=rollClimate();
    opts={...opts,compound:initialTyre(opts,weekendDraw)};
  }
  race.reset(next,opts,weekendDraw,transfer);positionGrid();handsView=false;trackside=false;previous=null;race.results=null;homeIndex=0;
  race.options.tuning=tuneOptions(opts.tuning);
  if(!race.demo)equip(race.me,spec(race.me),race.options.tuning);
  // Keep every F1 entrant on the same solver. The AI drives an automatic
  // baseline car, independent of the player's personal setup and assists.
  if(!race.demo&&race.me.rig&&spec(race.me).category==='f1'){
    for(const o of race.cars)if(o.id&&spec(o).category==='f1')equip(o,spec(o),tuneOptions({sim:true}));
  }
  ui='';radio=tele=false;rate=1;showLine=true;acc=0;voice=[];subtitle='';spokenTip=callPages=strategy=null;until=-1;summary=null;
  table=false;standingsAt=-1;engineer=teamRadio(race,{say,get choosing(){return radio},get busy(){return race.time<until},stopRadio(){until=-1;subtitle='';voice=[]}});prevState='';recordSet=false;
  lineKey='';guide=null;draft={...race.options,tuning:{...race.options.tuning}};lesson=1;numBuffer='';changed=true;
}
function say(text,words,tip=null,pages=null){
  spokenTip=tip;strategy=null;radio=false;
  const mapKeys=keys=>keys.map(word=>rim&&rimVoice[word]||String(word));
  const local=line=>rim?line.replaceAll('按 B','十字键向下').replaceAll('按 V','十字键向左'):line;
  const length=keys=>keys.reduce((sum,id)=>sum+(clips[id]?.[1]||0)/16000,0);
  voice=mapKeys(words);subtitle=local(text);
  until=race.time+Math.max(4.1,length(voice)+.65,subtitle.length*.122);
  let edge=race.time+.10;
  callPages=pages?.map(([line,ids])=>({text:local(line),end:edge+=length(mapKeys(ids))}))||null;
}
function openStrategy(){
  const proposal=pitPlan(race,engineer.window);
  say(...strategyCall(proposal));
  radio=true;strategy=proposal;
}
function chooseStrategy(num){
  const option=strategy?.options[num-1];
  if(!option)return;
  const reply=applyPlan(race,option);
  strategy=null;radio=false;
  if(reply)say(...reply);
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
  if(randomClimate(draft)){
    weekendDraw??=rollClimate();
    draft.compound=initialTyre(draft,weekendDraw);
  }else if(startsWet(draft))draft.compound=recommendedWet(draft);
  else if(['wet','inter'].includes(draft.compound))draft.compound='medium';
}
function config(i,d){
  if(mode!=='race'&&mode!=='qualifying'&&lobby.page!=='event'&&(i===1||i===2))return;
  menu=i;
  const k=settings[i],a=draft[k];
  if(mode==='qualifying'&&i===0)draft.qualFormat=draft.qualFormat==='full'?'short':'full';
  else if(mode==='practice'&&i===0)draft.minutes=rot(practiceMinutes,draft.minutes,d);
  else if(i<2){const min=i===0?1:mode==='qualifying'?3:0;draft[k]=clamp(Math.max(a,min)+d,min,i===0?20:11)}
  else if(i===2||i===3)draft[k]=rot(Object.keys(i===2?levels:tyres),a,d);
  else if(k==='weather'||k==='pattern'){
    selectClimate(k,rot(k==='weather'?['clear','overcast','drizzle','rain','dynamic']:patternTypes,a,d));
  }
  else if(k==='light')draft.light=rot(lights,a,d);
  else if(k==='line')draft.line=rot(['off','all','corners'],a,d);
  else if(k)draft[k]=!a;
}
function back(){
  ui='';draft={...race.options,tuning:{...race.options.tuning}};numBuffer='';radio=false;homeIndex=0;
}
function school(){
  if(!academy)academy={home:{mode,cam,options:race.options},topics:coachTopics(race.me),index:0};
  return academy;
}
function leaveSchool(){
  const home=academy.home;
  academy=drill=coach=null;mode=home.mode;cam=home.cam;
  reset(mode,home.options);
}
function selectChapter(){
  const a=school();
  a.parent=ui;a.parentMenu=menu;
  menu=a.index=Math.max(0,coach?.index??a.index);ui='chapters';
  radio=false;voice=[];subtitle='';until=-1;acc=0;
}
function guidedLap(index=0){
  const a=school();
  introVersion=1;save=true;coach=drill=null;cam=a.home.cam;
  reset('star',a.home.options);race.start();
  coach=beginCoach(race,cam);rate=coach.rate;
  a.index=clamp(index,0,a.topics.length-1);
  if(a.index){
    const jump=coach.length*coach.cue[a.index]/coach.cue.at(-1)+.015;
    race.time=jump;
    if(race.me.weather==='dynamic')race.me.starElapsed=race.me.starClock=jump;
    if(race.climate.dynamic){
      advanceClimate(race.climate,jump,[],offset);
      applyClimate(race.me,race.climate);
    }
    followStar(race.me,jump);
    if(race.climate.dynamic)applyClimate(race.me,race.climate);
    race.sectors=circuit.splits.filter(x=>x<=race.me.s&&x<LEN).map(()=>0);
  }
}
function handsOn(index=0){
  const a=school();
  a.index=clamp(index,0,a.topics.length-1);
  const id=a.topics[a.index][0],o=a.home.options;
  introVersion=1;save=true;coach=null;cam=a.home.cam;
  reset(id==='tow'?'race':'time',{...o,laps:3,opponents:id==='tow'?1:0,
    manual:false,tow:true,damage:true,wear:false,compound:'medium',
    line:'all',weather:id==='weather'?'drizzle':'clear',tuning:{...o.tuning,shift:false}});
  positionLesson(race,id);
  drill={...a,initialCam:cam};voice=['drill_'+id];
}
function chapterInput(key,n,d){
  const count=academy.topics.length;
  if(['Left','Right','Up','Down'].includes(key))menu=(menu+count+d)%count;
  if(key==='chapter'&&Number.isInteger(n))menu=clamp(n,0,count-1);
  if(key==='Escape'||key==='back'||key==='K'){
    ui=academy.parent;menu=academy.parentMenu;
    if(ui==='welcome')academy=null;
  }
  if(key==='home')leaveSchool();
  else if(key==='handsOn'||key==='Enter')handsOn(menu);
  else if(key==='SpaceBar'||key==='watch')guidedLap(menu);
}
function learningInput(key){
  if(key==='Escape'||key==='home'||key==='back'||key==='U'){leaveSchool();return}
  if(key==='practice'||key==='Enter'){handsOn(Math.max(0,coach.index));return}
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
  const grid=race.state==='ready'&&!ui&&!drill&&!moment&&!coach&&!deck.open;
  if(grid){
    if(a==='navHome'){showPage(lobby,'home',mode,3);return}
    if(a==='navEvent'&&lobby.page==='modes'){showPage(lobby,'event',mode,3);return}
    const incoming=a;
    a=lobbyInput(lobby,a,mode);
    if(!a)return;
    // Enter resolves a focused action just as a mouse press would.
    if(incoming==='Enter'&&['prepare','settings','display','more','shows','modes'].includes(a)){
      lobbyInput(lobby,a,mode);return;
    }
  }
  const [key,val,param]=a.split(':'),n=Number(val),left=key==='Left',right=key==='Right',up=key==='Up',down=key==='Down';
  const enter=key==='Enter',cancel=key==='Escape'||key==='back';
  const d=left||up?-1:1;
  if(race.state==='qualResults'){
    if(cancel||key==='home'){lobby=createLobby();weekendDraw=null;reset();return}
    if(key==='N'){qualified=null;reset('qualifying');race.start();return}
    if((enter||key==='nextQual')&&race.qual.advanced){
      const transfer=nextRound(race);
      reset('qualifying',{...race.options,compound:transfer.tyre},transfer);race.start();return;
    }
    if(key==='toRace'||enter){
      const entrants=race.qual.grid;
      const opts={...race.options,opponents:entrants.length-1};
      qualified={key:entryKey(opts),entries:entrants};
      mode='race';lobby=createLobby();showPage(lobby,'modes',mode,3);
      reset(mode,opts);save=true;return;
    }
    return;
  }
  if(race.qual?.waiting&&key!=='home'&&key!=='M'&&key!=='blur'&&key!=='Escape'&&key!=='P'&&key!=='Enter')return;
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
  if(ui==='chapters')return chapterInput(key,n,d);
  if(ui==='welcome'||ui==='learned'||coach||drill){
    if(key==='chapters'||key==='K'){selectChapter();return}
    if(key==='handsOn'){handsOn(ui==='learned'?0:Math.max(0,coach?.index??0));return}
  }
  if(drill){
    const g=race.me.goal;
    if(key==='home'||cancel&&!radio&&!table){leaveSchool();return}
    if(key==='N'){handsOn(drill.index);return}
    if(key==='SpaceBar'&&g.done){guidedLap(drill.index);return}
    if(g.done){
      if(enter||key==='next'){
        if(drill.index+1<drill.topics.length)handsOn(drill.index+1);
        else leaveSchool();
      }
      return;
    }
    if(enter&&(race.me.retired||race.state==='finished')){handsOn(drill.index);return}
    if(race.state==='running'&&['C','F4','H','T','I','V','B'].includes(key))g.wait=false;
    if((key==='1'||key==='3')&&radio&&race.state==='running')g.asked=true;
  }
  if(ui==='welcome'){
    if(key==='SpaceBar'){handsOn();return}
    if(left||up||right||down)menu=1-menu;
    if(key==='learn'||key==='U'||enter&&menu===0)guidedLap();
    else if(cancel||key==='skip'||enter&&menu===1){introVersion=1;save=true;back()}
    return;
  }
  if(ui==='learned'){
    if(key==='SpaceBar'){guidedLap();return}
    if(enter||key==='practice'){handsOn()}
    else if(key==='U'||key==='learn')guidedLap();
    else if(cancel||key==='home')leaveSchool();
    return;
  }
  if(coach)return learningInput(key);
  if(!ui&&race.state==='ready'&&(key==='U'||key==='learn')){guidedLap();return}
  if(ui==='tune'){
    const count=spec(draft).category==='f1'?tuneKeys.length:12;
    if(enter||cancel||key==='confirm'||key==='tuning'||key==='G'){ui='setup';menu=0;return}
    if(up||down)menu=(menu+d+count)%count;
    if(key==='tune'||left||right||key==='SpaceBar'){
      if(key==='tune'){
        if(!Number.isInteger(n)||n<0||n>=count)return;
        menu=n;
      }
      const k=tuneKeys[menu],v=draft.tuning;
      if(k==='bias'||k==='stick'||menu>=7){
        const step=k==='stick'||menu>=12?5:k==='frontP'||k==='rearP'?2:1;
        v[k]=(v[k]||0)+step*(key==='tune'?Number(param):d);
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
      // A confirmed edit returns to the forward card. Cancellation
      // retains the button that opened the overlay.
      if(lobby.page==='home'||lobby.page==='event')lobby.focus=3;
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
      if(key==='difficulty'&&(mode==='race'||mode==='qualifying'||lobby.page==='event')&&Object.hasOwn(levels,val)){draft.level=val;menu=2;return}
      if(key==='light'&&lights.includes(val)){draft.light=val;menu=12;return}
      if(key==='pattern'&&patternTypes.includes(val)){
        draft.weather='dynamic';selectClimate('pattern',val);menu=11;return;
      }
      if(up||down){const n=settings.length;menu=(menu+d+n)%n;if(menu===11&&draft.weather!=='dynamic')menu=(menu+d+n)%n;
        if(mode!=='race'&&mode!=='qualifying'&&lobby.page!=='event'&&(menu===1||menu===2))menu=d<0?0:3;}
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
  if((cancel&&['finished','retired'].includes(race.state))||key==='home'||key==='back'){
    if(race.state!=='ready'&&!race.demo){weekendDraw=null;lobby=createLobby()}
    reset();return;
  }
  if(race.qual&&(key==='sessionFinish'||key==='End'&&race.state==='paused')){
    withdrawQualifying(race);tele=table=radio=false;return;
  }
  if(race.practice&&(key==='sessionFinish'||key==='End'&&race.state==='paused')){
    race.finishPractice();tele=radio=table=false;return;
  }
  if(key==='N'&&race.state!=='ready'){if(race.qual)qualified=null;reset(race.mode);race.start();return}
  if(race.state==='ready'){
    if(key==='F6'&&spec(race.me).category==='f1'){
      const t={...race.options.tuning,sim:!race.options.tuning.sim};
      reset(mode,{...race.options,tuning:t});save=true;return;
    }

    if(key==='Y'||key==='weatherMenu'){
      ui='setup';draft={...race.options,tuning:{...race.options.tuning}};menu=10;return;
    }
    if(key==='K'||key==='G'||key==='J'){
      ui=({K:'track',G:'setup',J:'garage'})[key];menu=0;draft={...race.options,tuning:{...race.options.tuning}};return;
    }
    if(key==='choose'&&lobby.page==='modes'&&sessions.includes(val)){
      if(mode!==val)qualified=null;mode=val;save=true;reset();lobby.focus=3;return;
    }
    if(key==='duration'&&lobby.page==='modes'){
      const step=Number(val)<0?-1:1,opts={...race.options};
      if(mode==='practice')opts.minutes=rot(practiceMinutes,opts.minutes,step);
      else if(mode==='qualifying')opts.qualFormat=opts.qualFormat==='full'?'short':'full';
      else opts.laps=clamp(opts.laps+step,1,20);
      save=true;reset(mode,opts);return;
    }
    if(key==='O'||key==='L'){reset(key==='O'?'star':'demo');race.start();return}
    if(key==='start'&&lobby.page==='modes'&&(sessions.includes(mode)||mode==='time')){race.start();return}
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
  if(strategy){
    if(cancel||key==='T'||key==='P'){strategy=null;radio=false;return}
    if(/^[1-3]$/.test(key))return chooseStrategy(+key);
    if(key==='4')return openStrategy();
    if(['B','V','H','Tab','rank','home','N','6','7'].includes(key)){strategy=null;radio=false}
  }
  if(cancel&&table&&!radio){table=false;return}
  if(cancel&&radio){radio=false;return}
  if(cancel||key==='P'){race.pause();return}
  if(enter&&race.state==='paused'){race.pause();return}
  if(enter&&['finished','retired'].includes(race.state)){weekendDraw=null;reset(race.mode);race.start();return}
  if(key==='R'&&race.me.retired){race.rewindIncident();acc=0;return}
  if(key==='H'){table=false;tele=!tele;return}
  if(key==='Tab'||key==='rank'){table=!table;tele=false;standingsAt=-1;return}
  if(race.state!=='running'||race.demo)return;
  if(key==='E'||key==='Z')gearRequest(race.me,spec(race.me),key==='E'?1:-1);
  if(key==='X'){race.recover();if(!race.me.v&&(race.me.rig||race.me.box))(race.me.rig||race.me.box).ratio=1}
  if(key==='T')radio=!radio;
  if(radio&&key==='8'&&race.qual){
    const response=qualifyingControl(race);if(response)engineer.say(...response);
    else say('维修区内暂不切换圈次。',['qLane']);
    return;
  }
  if(key==='4'&&!drill){openStrategy();return}
  if(/^[1-5]$/.test(key)||radio&&(key==='6'||key==='7'))engineer.request(+key);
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
  if(!best){
    if(race.practice)summary={practice:true,laps:0,fast:0,valid:false,sectors:[],log:[],podium:[]};
    return;
  }
  const times=[0,...best.sectors];
  summary={pending:!!race.results,fast:best.time,valid:!!timed.length,sectors:times.slice(1).map((t,i)=>t-times[i]),podium:race.podium};
  if(race.practice)Object.assign(summary,{practice:true,laps:timed.length,log:timed.slice(-8).map((t,i)=>[i+Math.max(1,timed.length-7),t.time])});
  const k=saveKey();
  if(!race.demo&&timed.length&&(!record[k]||best.time<record[k])){
    recordSet=true;record[k]=best.time;save=true;
  }
}
// Route points are static across laps. Only the visible stations are sampled.
// Speed limits, braking and colours continue to use the live tyre/air forecast.
// The 52 quads fit in a single stable buffer. Preserve the JSON path for
// diagnostics and text-frame clients and return no update for an identical
// key. Visibility/off remains a separate decision in UE.
const guideData=new Float64Array(52*13);
globalThis.apexGuide=guideData.buffer;
const paintByTrack=new Map();
const guideLook=[0,28,55,-22];
function routeQuad(cache,s){
 const i=mod(s);
 if(cache[i])return cache[i];
 const a=offset[i],b=offset[mod(i+1)];
 return cache[i]={
    edge:guideLook.some(d=>Math.abs(frame(s+d).k)>.00155),
    vertices:[...point(s,a-.33,.065),...point(s,a+.33,.065),...point(s+1.75,b+.19,.065),...point(s+1.75,b-.19,.065)]
 };
}
function guideLine(packed=false){
  const type=race.demo?(showLine?'all':'off'):race.options.line;
  if(type==='off'||race.me.pit.stage||race.me.retired){lineKey='';return null}
  const car=race.me,start=Math.floor(car.s/3)*3;
  const v=spec(car),band=paceBand(car);
  const physical=car.rig&&v.category==='f1'?advisory(car,race.climate):null;
  const star=!physical&&race.star;
  const scale=physical?1:star?(race.climate.dynamic?Math.sqrt(paceGrip(car)):1):
    guideScale(car)*Math.sqrt(paceGrip(car)/band);
  const top=physical?390/3.6:(star?(v.category==='f1'?390:v.max*1.052):v.max)/3.6;
  const key=[start,car.v,scale,type,band,physical?.key,packed].join('/');
  if(lineKey===key)return null;
  lineKey=key;
  let cache=paintByTrack.get(circuit.id);
  if(!cache){cache=[];paintByTrack.set(circuit.id,cache)}
  const modelPlan=!physical&&!star?planForModel(v,band):null;
  const brake=physical?s=>physical.at(s+12)<physical.at(s)-.33:
    star?s=>starGuide(race.solution,s).braking:
    s=>modelPlan.speeds[mod(s+4)]<modelPlan.speeds[mod(s)]-.34;
  let count=0;
  for(let s=start;s<start+156;s+=3){
    const row=star?null:routeQuad(cache,s);
    if(type==='corners'&&!row?.edge&&!guideLook.some(d=>!row&&Math.abs(frame(s+d).k)>.00155||brake(s+d)))continue;
    const plan=star?starGuide(race.solution,s):null;
    const limit=physical?physical.at(s):star?plan.limit:modelPlan.brakingEnvelope[mod(s)];
    const rgb=guideColor(car.v,limit,top,scale,star);
    guideData[count++]=(Math.round(255*Math.sqrt(rgb[0]))<<16)|(Math.round(255*Math.sqrt(rgb[1]))<<8)|Math.round(255*Math.sqrt(rgb[2]));
    if(star){
      // Star Lap has its own optimised line, not the ordinary circuit offset.
      const a=plan.offset,b=starGuide(race.solution,s+1.75).offset;
      guideData.set(point(s,a-.33,.065),count);
      guideData.set(point(s,a+.33,.065),count+3);
      guideData.set(point(s+1.75,b+.19,.065),count+6);
      guideData.set(point(s+1.75,b-.19,.065),count+9);
    }else guideData.set(row.vertices,count);
    count+=12;
  }
  if(!count)guideData[count++]=-1;
  return packed?count:Array.from(guideData.subarray(0,count));
}
// Sample the last completed physics interval exactly once. The official timing,
// collision, tyre, pit and replay states above remain on the 120 Hz clock.
function sampleBeforeStep(c){
  return {s:c.s,x:c.x,pace:c.id?0:speedOverGround(c),handwheel:c.handwheel,aero:c.aero||0,yaw:c.yaw,v:c.v,angle:c.angle,acc:c.acc,latAcc:c.latAcc,steer:c.steer,
    pit:c.pit.stage,spin:c.wheels.map(w=>w.spin),collapse:c.wheels.map(w=>w.collapse||0)};
}
function visual(c){
  const a=previous?.[c.id];
  if(!a||race.history.active||c.finish||c.retired||a.pit!==c.pit.stage||
     Math.abs(a.s-c.s)>6||Math.abs(a.x-c.x)>1.6||c.v===0&&a.v>5)return c;
  const alpha=clamp(acc/STEP),delta=c.yaw-a.yaw;
  const q={...c,yaw:a.yaw+alpha*Math.atan2(Math.sin(delta),Math.cos(delta)),prevSpin:a.spin,prevCollapse:a.collapse,alpha};
  for(const k of ['s','x','v','angle','acc','latAcc','steer'])q[k]=a[k]+alpha*(c[k]-a[k]);
  if(!c.id)q.pace=a.pace+alpha*(speedOverGround(c)-a.pace);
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
  const visible=!c.id||(!(race.qual&&c.q.done)&&beyond<375&&d<600&&d>-350&&(!c.retired||c.retired.elapsed<4.8));
  const base={id:c.id,water:c.water||0,film:c.film||0,flow:c.flow||0,vehicle:c.vehicle,number:c.number,s:c.s,x:c.x,gap:d,stage:c.pit.stage,visible,finish:c.finish};
  if(c.retired)base.retired=true;
  if(c.shatter&&visible){
    base.shatter=c.shatter;
    base.shards=scatter(c.shatter);
  }
  if(c.q)base.lapKind=c.pit.stage?'pit':c.q.phase;
  if(!c.id){base.mechanical=c.mechanical;base.bay=pitStopView(c)}
  if(!visible)return base;
  const p=vehicleFrame(beyond?{...c,s:c.s+beyond}:c);
  const rolling=(race.state==='running'||race.state==='retiring'||race.state==='countdown')&&!race.history.active;
  const frontG=c.rig?c.rig.frontG:AERO*c.v*c.v*spec(c).aero*.454*frontEfficiency(c)*flowEfficiency(c)/9.81;
  if(packed&&c.id>0&&c.id<=11)return sendRival(c,p,base,rolling,frontG);
  const wheels=c.wheels.map((w,i)=>[wheelAngle(c,w,i),w.wear,w.damage,w.temp,w.usage,w.surface,w.load,w.slip,+w.flat,c.id?0:gripLoss(tyres[c.compound],w),+!!w.locked,w.water??c.water??0,w.onRoadX??c.x,w.onRoadS??c.s,angularVelocity(c,w,rolling),compression(c,w,i)]);
  return {...base,frontG,xyz:[-p.z*100,p.x*100,p.y*100+.8],pose:[Math.atan2(p.dx,-p.dz),Math.atan(p.grade),p.bank,c.yaw],
    wheels,sensors:c.rig&&tele?c.wheels.map(t=>[t.pressure||0,t.core??t.temp,t.travel||0,t.targetPressure||0,t.mu||0]):undefined,handwheel:c.handwheel??undefined,compound:c.compound,aero:c.aero||0,v:c.id?c.v:(c.pace??speedOverGround(c)),brake:c.brake,angle:c.angle,acc:c.acc,lat:c.latAcc,damage:c.damage,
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
const presetKnots=new Map(),drawKnots=new WeakMap();
function wiperTurns(weather,t,count){
  const hz=x=>.36+.76*x;
  const lead=START-count;
  if(!weather.dynamic)return (lead+t)*hz(weather.rain);
  const {duration}=weather,pattern=weather.sequence??weather.pattern,N=1000;
  const stormKnots=weather.sequence?drawKnots:presetKnots;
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
  if(drill&&!ui&&race.state==='running'&&(gas>.05||brake>.05||Math.abs(steer)>.07||wheel&&Math.abs(axis.applied)>.07||boost))race.me.goal.wait=false;
  if(!ui&&!race.me.goal?.wait&&['running','countdown','retiring'].includes(race.state)){
    acc+=clamp(dt,0,.2)*(race.qual?.waiting?3:race.demo&&!rewind?rate:1);
    const input={gas,brake,steer:wheel?axis.applied:steer,wheel,
      handwheel:axis.applied*axis.range*Math.PI/360,boost,clutch:clamp(data.clutch||0),rewind:!moment&&rewind};
    while(acc>=STEP-1e-9){
      if(acc<2*STEP-1e-9)previous=rewind||race.history.active?null:race.cars.map(sampleBeforeStep);
      if(!rewind&&race.history.active&&!race.demo)selectShift(race.me,spec(race.me),race.options.tuning.shift);
      const before=race.me.gear,command=moment&&!moment.drive?directedInputs(moment):input;
      race.step(command);acc-=STEP;
      if(race.state==='qualResults'){tele=radio=table=false;strategy=null;previous=null;acc=0;break}
      if(race.state==='running'&&!race.history.active){
        const c=race.me;
        sampleRevs(c,spec(c),race.time);
        driverTick(c,race.time,before,spec(c).manualERS&&(race.demo?c.boost||coach&&boost:command.boost));
        if(drill){
          const g=c.goal;
          sampleGoal(race,g,command,STEP,tele,radio,cam,drill.initialCam);
          if(g.done){
            learnedSet.add(g.stage);save=true;race.pause();previous=null;acc=0;break;
          }
        }
      }
      if(moment){
        const ended=advanceMoment(moment,race);
        if(moment.autoCam)cam=moment.cam;
        if(ended){ui='momentend';previous=null;acc=0;break}
      }
    }
  }
  if(!moment&&!drill)endRace();
  if(race.time>=until&&!voice.length)subtitle='';
  if(coach&&ui!=='chapters'){
    if(race.state==='finished')ui='learned';
    else if(race.state==='running')coachTick(coach,race,word=>{
      radio=tele=false;subtitle='';until=-1;voice=[rim&&rimVoice[word]||word];
    });
  }else if(!moment&&!coach&&!ui&&!drill)engineer.update();
  if(strategy&&(!radio||race.state!=='running'||race.history.active||race.me.pit.stage||strategy.lap!==Math.max(1,Math.floor(race.me.s/LEN)+1))){
    strategy=null;radio=false;
  }
  const viewed=race.cars.map(visual);
  const c=race.me,model=spec(c),hint=race.hint,p=frame(viewed[0].s+4);
  globalThis.apexWater=race.climate.grid?.buffer??null;
  const renderTime=Math.max(0,race.time-(viewed[0]!==c?STEP-acc:0));
  const weatherChoice=ui==='setup'?draft:race.options;
  const random=randomClimate(weatherChoice);
  const forecast=ui==='setup'&&!random?Array.from({length:61},(_,i)=>draft.weather==='dynamic'?rainfall(draft.pattern,i/60):fixedRain(draft)):null;
  const session=race.practice?{total:race.sessionTime,left:race.remaining,completed:race.laps.length,
    log:table?race.laps.slice(-8).map((t,i)=>[i+Math.max(1,race.laps.length-7),t.time]):undefined,
    best:race.laps.length?Math.min(...race.laps.map(t=>t.time)):0,previous:race.laps.at(-1)?.time||0}:null;
  const chapters=ui==='chapters'?academy.topics.map(([id,,title])=>({id,title,passed:learnedSet.has(id),
    description:goalSummary(id,spec(race.me))})):null;
  const info={state:race.state,qual:qualifyingView(race,table),gridPlace:c.grid||0,lobby:race.state==='ready'?viewLobby(lobby,mode):null,night:race.options.light==='night',
    strategy:radio?strategy:null,
    spokenLine:subtitle&&callPages?.length?(callPages.find(v=>v.end>race.time)??callPages.at(-1)).text:subtitle,
    weatherTip:radio&&!coach&&!moment&&!race.demo?forecastTip(race):subtitle&&spokenTip&&subtitle.endsWith(spokenTip.caption)?spokenTip:null,
    startTyre:initialTyre(weatherChoice,weekendDraw),startWeather:gridSky(weatherChoice,weekendDraw),revCue:revView(c,model,renderTime,race.state==='running',race.history.active),radar:!coach&&!moment&&race.climate.dynamic&&(!race.climate.sequence||race.state!=='ready')?radarView(race):null,session,chapters,drill:goalView(drill,race,rim),music:deckView(deck,race),venue:raceWeekend(race,renderTime),feedback:steeringFeel(race,controls,rim&&!ui&&!race.me.goal?.wait&&(!moment||moment.drive)),controls:{...controls,...axis,prompts:rim,present:!!data.wheelConnected,active:controls[controls.mode]},moment:momentView(moment,race),tutorial:coachView(coach,rim),pitWindow:engineer.window,ui,menu,homeIndex,forecast,mode:race.mode,cam:handsView?1:cam,handsView,hands:handsView||cam===1?grip(c,race.time):undefined,muted,quality,tele,radio,rate,subtitle,voice,showLine,lesson,
    trackCam:handsView?null:broadcast(viewed[0]),climate:{label:skyLabel(race.climate),screen:c.screen||0,spray:c.spray||0,streak:c.streak||0,sweep:wiperTurns(race.climate,renderTime,race.count),rain:c.rain,water:c.water,mean:race.climate.mean,cloud:c.cloud,tick:race.climate.tick,rows:race.climate.rows,
      line:race.climate.line,edge:race.climate.edge,dynamic:race.climate.dynamic,duration:race.climate.duration},
    traction:tele&&c.rig&&model.category==='f1'?tractionView(c):undefined,
    manualBox:c.box||null,rig:c.rig||null,rank:race.rank||0,blue:c.blue,order:race.qual?null:timing(),lastLap:c.lastLap,reset:changed,options:race.options,draft,rolling:race.rolling,track:circuit.id,category:model.category,
    cars:viewed.map(car=>renderCar(car,data.packed)),opponentStride:data.packed?rivalStride:undefined,renderTime,count:race.count,t:race.time,lap:race.qual?c.q.completed+1:race.lap,laps:session||race.qual?0:race.length/LEN,lapTime:race.qual?Math.max(0,race.time-c.q.began):race.lapTime,
    sector:race.sectors.length,lastSplit:race.lastSplit,flash:race.flash,best:record[saveKey()]||0,recordSet,summary,
    max:race.max,impact:race.impact,notice:race.notice,rpm:c.rpm,gear:String(c.gear),power:c.power,gas:c.gas,
    off:c.off,blocked:c.blocked||false,sliding:!!c.slide,slipAngle:Math.atan2(c.lateral||0,c.axial??c.v)*180/Math.PI,skid:c.skid,curb:c.curb,steer:viewed[0].steer,tow:c.tow,turbulence:c.turbulence,
    // A planner upper bound is not a driver speed recommendation.
    unrestricted:!!c.rig&&model.category==='f1'&&!hint.slow&&hint.target>=model.max,
    turn:hint.c[1],distance:hint.d,target:hint.target,slow:hint.slow,braking:!!c.braking,
    brakeDist:mod(hint.c[0]-(c.brakeStart||c.s)),pitDist:mod(pitEntry-c.s),guide:guideLine(data.guideBuffer),
    ahead:[Math.atan2(p.dx,-p.dz),p.grade,p.bank],demo:race.demo,star:race.star,
    rewind:race.history.active,available:race.history.frames.length*.05,
    twilight:race.options.light==='sunset'||race.options.light==='night'?1:race.options.light==='day'?0:model.category==='lemans'?clamp((session?race.time/race.sessionTime:race.qual?race.time/race.climate.duration:c.s/race.length)*1.46-.25):0};
  if(save)info.profile={mode,completed:[...learnedSet],controls,music:saveDeck(deck),cam:academy?.home.cam??moment?.home.cam??coach?.cam??cam,introVersion,muted,quality,options:academy?.home.options??moment?.home.options??race.options,records:record};
  return JSON.stringify(info);
}
globalThis.apexFrame=tick;
// Native verification uses the same actions and the same 1/120 s solver.
globalThis.apex={race,init,reset,act,step:STEP,spec};
