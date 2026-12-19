// Bounded integration tests for weather and the team radio. Each field
// travels across the 15-column grid at 4 Hz, using the real water solver.
import {rollClimate,rainfall,advanceClimate,applyClimate} from '../Simulation/conditions.js';
import {Race} from '../Simulation/race.js';
import {radarView} from '../Simulation/radar.js';
import {teamRadio,forecastTip} from '../Simulation/radio.js';
import {offset} from '../Simulation/sprint.js';
import {LEN,mod} from '../Simulation/track.js';
import {weatherStop} from '../Simulation/pit.js';
import {fileURLToPath} from 'node:url';
import {readFileSync,writeFileSync,mkdirSync} from 'node:fs';
import assert from 'node:assert/strict';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const voices=JSON.parse(readFileSync('Content/Drive/voice.json','utf8'));
function seconds(ids){
 return ids.reduce((s,id)=>{assert(voices[id]?.[1]>0,'unvoiced '+id);return s+voices[id][1]/16000},0)
}
const data=[];
for(const track of ['spa','sarthe','daytona'])for(let i=0;i<12;i++){
 const seed=Math.floor((i+.25)/12*4294967296);
 const a=rollClimate(seed),b=rollClimate(seed);
 assert.deepEqual(a,b);
 const r=new Race('practice',{track,vehicle:track==='spa'?'ferrari':track==='daytona'?'mustang':'499p',minutes:10,weather:'dynamic',light:'night',pattern:'random',wear:false});
 r.reset('practice',r.options,a);
 const c=r.climate,m=r.me;
 const count=[1,4,12][i%3],span=[300,600,300][i%3];c.duration=r.sessionTime=c.sessionSeconds=span;
 m.compound=c.startTyre;m.pit.next=c.startTyre;r.state='running';r.count=0;
 const field=[m,...Array.from({length:count-1},(_,k)=>({id:k+1,s:50*k,x:0,v:46+k,pit:{stage:''},compound:'medium'}))];
 let speaking=0,peak=0,highest=0,maxLag=0,firstWet=-1,stopped=-1;
 const reports=[];
 const tr=teamRadio(r,{say(text,words,tip){
    if(!tip)return;
    assert(/适合当前路面/.test(text)&&words.some(k=>k==='wxFit'||k==='wxWrong'),text);
    assert(words.includes('wxStay')||words.includes('wxBoxNow')||words.includes('wxBoxNext')||words.includes('wxBoxTwo')||words.includes('wxLater')||words.includes('wxFinish'),text);
    reports.push({at:r.time,text,now:tip.now,next:tip.next,when:tip.when,keys:words.filter(k=>String(k).startsWith('wx'))});
    speaking=r.time+seconds(words);
  },get busy(){return r.time<speaking},choosing:false,stopRadio(){}});
 const forecasts=[];
 const grid=c.grid.slice();
 const initialCopy=JSON.stringify(radarView(r));
 for(let q=0;q<25;q++)forecastTip(r);
 assert.deepEqual(c.grid,grid);assert.equal(initialCopy,JSON.stringify(radarView(r)));
 for(let j=0;j<span*4;j++){
   const t=r.time=j*.25,prev=c.rain;
   for(const [k,car] of field.entries()){
     car.v=k?46+k:LEN/c.nominalLap;
     car.s+=car.v*.25;car.x=offset[mod(Math.floor(car.s))]+(k%2?.72:-.42);
   }
   advanceClimate(c,t,field,offset);applyClimate(m,c);
   assert(Math.abs(c.rain-rainfall(b,t/span))<1e-9);
   assert(c.line>=0&&c.line<=1&&Number.isFinite(c.cloud));
   if(firstWet<0&&c.rain>.015)firstWet=t;
   if(stopped<0&&prev>.015&&c.rain<=.015)stopped=t;
   if(j%60===0)forecasts.push([t,radarView(r)]);
   peak=Math.max(peak,c.rain);highest=Math.max(highest,c.line);
   weatherStop(m,c,t,r.strategyLength);
   tr.update();
 }
 for(const [t,q] of forecasts){
   for(const [key,value] of [['on',firstWet],['off',stopped]])if(q[key]>0){
     assert(value>=0);maxLag=Math.max(maxLag,Math.abs(t+q[key]-value));
   }
 }
 assert(maxLag<.26);
 const actual=reports.filter(q=>q.keys.some(k=>['wxNowHeavy','wxNowLight','wxNowRain','wxStopped'].includes(k)));
 assert(actual.length,'no proactive change '+[track,i]);
 assert(peak>.2&&reports.length>1);
 data.push({track,i,seed,kind:a.kind,seconds:span,field:count,start:c.startTyre,firstWet,stopped,peak,highest,maxLag,calls:reports.length,changes:actual.length,sample:reports[0].text});
}
console.log('Varied weather and automatic messages',data.length,'sessions,',data.reduce((s,v)=>s+v.calls,0),'reports,',data.reduce((s,v)=>s+v.changes,0),'after air changes');
for(const kind of ['shower','front','clearing']){
 const q=data.filter(v=>v.kind===kind);assert.equal(q.length,12);
 assert(new Set(q.map(q=>q.peak.toFixed(3))).size>=3);
}
mkdirSync('Checks',{recursive:true});writeFileSync('Checks/random-cycles-250.json',JSON.stringify(data,(_,x)=>typeof x==='number'?+x.toFixed(4):x,2)+'\n');
