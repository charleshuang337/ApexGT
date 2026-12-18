import {LEN,circuit,mod} from './track.js';
import {paceBand} from './physics.js';
import {pitCommit,stopDuration} from './pit.js';
import stops from './pit-loss.json' with {type:'json'};

// A player's passage times, including sector transitions and previous laps.
// The ring travels with the car in flashbacks. Speed at the current corner is
// never used to convert a kilometre-long time gap.
const count=321;
function passage(c,now){
 const h=c.passage??={i:-1,n:0,stamp:-1,marks:new Float64Array(count*2)};
 if(now-h.stamp<.24999&&h.n)return h;
 h.stamp=now;h.i=(h.i+1)%count;h.n=Math.min(h.n+1,count);
 h.marks[2*h.i]=c.s;h.marks[2*h.i+1]=now;
 return h;
}
function gapAt(h,s,now){
 if(!h||h.n<2)return 0;
 const m=h.marks;
 let x=m[h.i*2],t=m[h.i*2+1];
 if(s>=x)return 0;
 for(let j=1;j<h.n;j++){
   const i=2*((h.i-j+count)%count),x0=m[i],t0=m[i+1];
   if(s>=x0&&x>x0)return now-(t0+(t-t0)*(s-x0)/(x-x0));
   x=x0;t=t0;
 }
 // Without a recorded crossing a stationary vehicle could appear to have
 // a huge lead simply because the clock kept ticking.
 return 0;
}
function duration(ms){
 const s=Math.floor(ms/1000),fraction=(ms%1000).toString().padStart(3,'0');
 const digits=s>=100?[...String(s)]:[s];
 return [...digits,'decimal',...fraction,'second'];
}
export function orderOf(race){
 return race.cars.filter(c=>!c.retired).sort((a,b)=>b.s-a.s||(a.finish||Infinity)-(b.finish||Infinity));
}
function rivals(race){
 const m=race.me;
 let ahead,behind;
 for(const c of race.cars){
   if(c===m||c.retired||c.finish)continue;
   if(c.s>m.s&&(!ahead||c.s<ahead.s))ahead=c;
   if(c.s<m.s&&(!behind||c.s>behind.s))behind=c;
 }
 return [ahead,behind];
}
export function updateTiming(race){
 const m=race.me;
 if(race.state!=='running'||race.demo||m.retired||race.cars.length<=1||race.history.active)return null;
 const h=passage(m,race.time);
 const [ahead,behind]=rivals(race);
 const book=m.director??={front:-1,rear:-1,closed:true};
 if(m.pit.stage||m.pit.count!==book.stint){
   book.stint=m.pit.count;book.closed=true;book.pending=false;
 }
 const eligible=!!behind&&!behind.pit.stage&&!m.pit.stage&&race.lap<race.options.laps&&mod(m.s)<pitCommit;
 const loss=(stops[circuit.id+'/'+m.vehicle][paceBand(m)]??stops[circuit.id+'/'+m.vehicle][1])+stopDuration(m)-2.6;
 if(book.at!==h.stamp||book.rival!==behind?.id){
   book.at=h.stamp;book.rival=behind?.id;
   book.gap=behind?gapAt(h,behind.s,race.time):0;
 }
 const gap=book.gap,open=eligible&&gap>=loss+.5;
 if(!eligible||gap<loss-2){book.closed=true;book.pending=false}
 if(open&&book.closed){book.pending=true;book.closed=false}
 return {open,gap,loss,margin:gap-loss,front:ahead?.id??-1,rear:behind?.id??-1};
}
export function paceCall(race,window){
 const c=race.me,book=c.director;
 if(!window||!book||c.pit.stage||c.retired)return;
 if(window.open&&book.pending){
  book.pending=false;
  const tenths=n=>{const u=Math.round(n*10);return [Math.floor(u/10),'decimal',u%10,'second']};
  return ['进站窗口已打开。领先后车 '+window.gap.toFixed(1)+' 秒，预计进站损失 '+window.loss.toFixed(1)+' 秒。',
    ['windowOpen',...tenths(window.gap),'stopCost',...tenths(window.loss)]];
 }
 if(!(c.lastLap>0&&c.lapMark>0))return;
 for(const which of ['front','rear']){
   const other=race.cars[window[which]];
   if(!other||other.pit.stage||other.finish||other.retired||!(other.lastLap>0)||other.lapMark!==c.lapMark||book[which]===c.lapMark)continue;
   const d=Math.round(other.lastLap*1000)-Math.round(c.lastLap*1000);
   if(Math.abs(d)<=1000||which==='rear'&&d>0)continue;
   const tag=which==='rear'?'rearGain':d>0?'frontGain':'frontLoss';
   const text=which==='rear'?'后车上圈比你快':d>0?'上圈你比前车快':'上圈你比前车慢';
   book[which]=c.lapMark;
   return [text+' '+(Math.abs(d)/1000).toFixed(3)+' 秒。',[tag,...duration(Math.abs(d))]];
 }
}
