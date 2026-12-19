// The forecast reads the same precipitation schedule as the race and starts
// from measured line water. All times are simulation seconds. It never runs
// a second race, clears a surface cell or writes a tyre/pit decision.
import {rainfall,skyLabel,climateRate,stormTime} from './conditions.js';
import {clamp} from './track.js';

const templates=new Map(),draws=new WeakMap(),projections=new WeakMap();
const wetLine=.12,deepLine=.55,dryLine=.085;
function events(pattern){
  const schedules=typeof pattern==='object'?draws:templates;
  if(schedules.has(pattern))return schedules.get(pattern);
  const times={on:-1,off:-1,heavy:-1};
  for(const [key,threshold,rising] of [['on',.015,true],['off',.015,false],['heavy',.68,true]]){
    const above=t=>rainfall(pattern,t)>threshold;
    for(let i=1;i<=80;i++){
      let a=(i-1)/80,b=i/80;
      if(above(a)===rising||above(b)!==rising)continue;
      for(let j=0;j<22;j++){
        const mid=(a+b)/2;
        if(above(mid)===rising)b=mid;else a=mid;
      }
      times[key]=b;break;
    }
  }
  schedules.set(pattern,times);return times;
}
function predict(climate,now,end,samples=false){
 const {duration}=climate,pattern=climate.sequence??climate.pattern;
 const clock=events(pattern);
 const on=clock.on*duration,off=clock.off*duration,heavy=clock.heavy*duration;
 const h=.25*climateRate(duration);
 const step=Math.max(1,Math.ceil(duration*4/540));
 const flux=Math.exp(-clamp(climate.sweepRate||0,0,.03)*.25);
 const flow=climate.lineFlow||1.0,groove=climate.lineGroove??1;
 const span=Math.max(1,Math.min(end-now,Math.max(65,Math.min(300,.35*duration))));
 const plot=[];
 const water=samples?[climate.line]:null;
 let w=climate.line,damp=-1,deep=-1,dry=-1;
 let wetted=w>dryLine;
 let t=now;
 const stop=Math.max(end,now+span);
 // Solve the mean-cell recurrence analytically in short blocks. Recalculate
 // from the live grid repeatedly to account for traffic and local drainage.
 for(let j=0;j<25;j++)plot.push([rainfall(pattern,(now+span*j/24)/duration),w]);
 let i=1;
 while(t<stop-.0001){
    const next=Math.min(t+step*.25,stop),dt=next-t;
    const rain=rainfall(pattern,(t+(.5*dt+.125))/duration);
    const loss=rain*.046*.36+.011*flow+.007*groove;
    const inFlow=rain*.046-(1-rain)*(.0024+.0105*groove*(1-rain));
    const a=flux*(1-h*loss),decay=Math.pow(a,4*dt);
    const v=clamp(w*decay+flux*h*inFlow*(1-decay)/(1-a));
    const at=q=>t+dt*(q-w)/(v-w);
    if(w<wetLine&&v>=wetLine&&damp<0){damp=at(wetLine);wetted=true}
    if(w<deepLine&&v>=deepLine&&deep<0)deep=at(deepLine);
    if(wetted&&w>dryLine&&v<=dryLine&&dry<0)dry=at(dryLine);
    while(i<25&&now+span*i/24<=next+.00001){
      plot[i][1]=clamp(w+(v-w)*(now+span*i/24-t)/dt);i++;
    }
    if(water)water.push(v);
    w=v;t=next;
    if(i>=25&&t>duration&&v<=dryLine)break;
 }
 return {pattern,duration,on,off,heavy,damp,deep,dry,span,plot,water,step:step*.25,at:now,original:climate.line,limit:end};
}

// Project the same 4 Hz line-water recurrence used in the radar. The
// cached array is bounded independently of lap count and belongs to the
// climate instance, so rewinding never retains a forecast from the future.
export function waterOutlook(c,now){
 if(!c.dynamic)return ()=>c.line;
 let p=projections.get(c);
 const interval=clamp(c.duration/280,.75,6);
 if(!p||p.pattern!==(c.sequence??c.pattern)||p.duration!==c.duration||now<p.at||now-p.at>=interval||
    Math.abs(p.original-c.line)>.028||p.dry>0&&p.dry<=now&&c.line>dryLine){
    p=predict(c,now,Math.max(c.duration,now+150),true);
    projections.set(c,p);
 }
 return seconds=>{
   const k=Math.min(p.water.length-1,Math.max(0,now+seconds-p.at)/p.step);
   const i=Math.floor(k);
   return p.water[i]+(k-i)*((p.water[i+1]??p.water[i])-p.water[i]);
 };
}

export function radarView(race){
 const c=race.climate;
 if(!c?.dynamic||race.demo)return null;
 const now=race.time;
 const end=race.practice?race.sessionTime:Math.max(c.duration,now+150);
 waterOutlook(c,now);
 const p=projections.get(c);
 const left=t=>t>now&&t<=end?t-now:-1;
 const raining=c.rain>.015;
 const on=raining?-1:left(p.on),off=left(p.off),heavy=c.rain>.68?-1:left(p.heavy);
 const damp=c.line>=wetLine?-1:left(p.damp);
 const deep=c.line>=deepLine?-1:left(p.deep);
 const dry=left(p.dry);
 const after=p.off>0&&now>=p.off&&!raining;
 const kind=on>0?'on':raining&&off>0?'off':raining&&heavy>0?'heavy':
    after&&c.line>dryLine?'stopped':raining?'continues':'clear';
 return {kind,on,off,heavy,damp,deep,dry,after,span:p.span,plot:p.plot,
   sky:skyLabel(c),water:c.line,sinceStop:after?now-p.off:-1};
}
const phase={on:1,off:2,heavy:4,stopped:8,continues:16,clear:32};
function duration(sec){
 const base=sec<20?1:sec<65?5:sec<185?10:30;
 const ticks=Math.max(1,Math.round(sec/base)*base);
 const m=Math.floor(ticks/60),s=ticks%60;
 return [(m?m+' 分钟':'')+(s?(m?' ':'')+s+' 秒':''),[...(m?[m,'practiceMin']:[]),...(s?[s,'wxSec']:[])]];
}
export function radarCall(race,view=radarView(race)){
 if(!view){
   const fixed={clear:['本场晴天，赛道干燥。','wxSun'],overcast:['本场阴天，赛道干燥。','wxCloud'],
    drizzle:['小雨持续，路面有浅水。','wxLight'],rain:['大雨持续，路面有深水。','wxPour']};
   const [line,voice]=fixed[race.options.weather]??['天气固定，本场不会切换。','wxFixed'];
   return [line,[voice]];
 }
 const q=view,words=[];
 let line='';
 const add=(str,id)=>{line+=str;words.push(id)};
 const eta=sec=>{const [text,voice]=duration(sec);line+=text;words.push(...voice)};
 if(q.kind==='on'||q.kind==='off'||q.kind==='heavy'){
    add('雷达预计约 ','wxRadar');eta(q[q.kind]);
    if(q.kind==='on')add('后开始下雨。','wxRain');
    if(q.kind==='off')add('后停雨。','wxStop');
    if(q.kind==='heavy')add('后转为大雨。','wxHeavy');
 }else if(q.kind==='stopped')add('雨已停。','wxStopped');
 else if(q.kind==='continues')add('雷达显示雨势仍将持续。','wxContinues');
 else add('雷达暂未发现新降雨。','wxClear');
 if(q.kind==='on'){
   if(q.damp>q.on){
      add('再过约 ','wxAfterRain');eta(q.damp-q.on);add('，赛车线开始湿滑。','wxDamp');
   }else if(q.water>=wetLine)add('赛车线已经湿滑。','wxDampNow');
   else add('暂时不会形成明显积水。','wxShallow');
 }else if(q.kind==='off'||q.kind==='stopped'){
   if(q.dry>0){
     if(q.kind==='off'&&q.dry>q.off){add('停雨后还需约 ','wxAfterStop');eta(q.dry-q.off)}
     else {add('预计约 ','wxAbout');eta(q.dry)}
     add('，赛车线才会转干。','wxDry');
   }else if(q.water<=dryLine&&q.damp<0)add('赛车线已经转干。','wxDryNow');
   else add('赛车线仍有积水，暂不适合干胎。','wxStayWet');
 }else if(q.deep>0&&q.kind!=='clear'){
   add('从现在起约 ','wxFromNow');eta(q.deep);add('后，赛车线积水加深。','wxDeep');
 }else if(q.water>=deepLine)add('赛车线积水较深，注意水滑。','wxWater');
 else if(q.water>dryLine)add('赛车线已经湿滑。','wxDampNow');
 else if(q.damp>0&&q.kind!=='clear'){
    add('从现在起约 ','wxFromNow');eta(q.damp);add('，赛车线开始湿滑。','wxDamp');
 }else add('赛车线已经转干。','wxDryNow');
 return [line,words];
}
function lead(race){return clamp(.24*race.climate.duration,35,120)}
// Store only scalar call history in the car. Flashback copies these values
// with the tyre records and discards future forecasts on a new branch.
export function noteRadar(race,q){
 if(!q)return;
 const p=race.me;
 if(!(q[q.kind]>lead(race)))p.radarFlags=(p.radarFlags||0)|phase[q.kind];
 p.radarLast=race.time;
}
export function radarAuto(race){
 if(!race.climate.dynamic||race.demo||race.time<.65)return null;
 const p=race.me;
 if(p.pit.stage||p.retired||race.history.active||race.time-(p.radarLast??-60)<12)return null;
 const q=radarView(race);
 if(!q||(p.radarFlags||0)&phase[q.kind])return null;
 if(q.kind==='stopped'){
    if(q.sinceStop>45||q.dry<2)return null;
 }else if(!['on','off','heavy'].includes(q.kind)||q[q.kind]>lead(race)||q[q.kind]<.75)return null;
 noteRadar(race,q);
 return radarCall(race,q);
}

// A set ordered now is fitted later. During a clearing phase an intermediate
// can be obsolete before a car even reaches its box. Estimate this separately
// from the current surface label, which must still reflect live water.
const drying=new WeakMap();
export function dryByService(climate,time,seconds){
 if(!climate.dynamic||climate.pattern==='front'||climate.rain>.19||climate.line>.59)return false;
 if(stormTime(climate.sequence??climate.pattern,time/climate.duration)<(climate.pattern==='clearing'?.13:.46))return false;
 if(climate.line<=dryLine)return true;
 let q=drying.get(climate);
 if(!q||time<q.at||time-q.at>=1||Math.abs(climate.line-q.original)>.027){
    q=predict(climate,time,time+75);drying.set(climate,q);
 }
 return q.dry>0&&q.dry<=time+seconds;
}
