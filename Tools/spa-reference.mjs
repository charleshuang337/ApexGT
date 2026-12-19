// Offline analysis only. Raw OpenF1 samples are outside the game and source release.
// Six different drivers' fastest classified dry soft-tyre laps, Spa 2026 qualifying.
import assert from 'node:assert/strict';
import {readFileSync,writeFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
process.chdir(fileURLToPath(new URL('../Checks/Research230/',import.meta.url)));
const load=k=>JSON.parse(readFileSync('spa-'+k+'.json','utf8'));
const [session]=load('session'),weather=load('weather'),stints=load('stints');
assert.equal(session.session_key,11330);assert.equal(session.session_name,'Qualifying');
const good=load('laps').filter(x=>x.date_start&&x.lap_duration>100&&!x.is_pit_out_lap)
 .sort((a,b)=>a.lap_duration-b.lap_duration);
const drivers=[12,3,16,44,63,81];
assert.equal(good[0].lap_duration,104.361);
const seconds=t=>Date.parse(t)*.001;
const round=x=>+x.toFixed(3);
const ranges={hairpin:[285,500],descent:[800,1010,true],raidillon:[1080,1310],kemmel:[1450,2170,true],chicane:[2300,2670],bruxelles:[2900,3180],pouhon:[3640,4280],fagnes:[4420,4690],blanchimont:[6090,6390],busStop:[6540,6930]};
function lap(number){
 const raw=load('car'+number),q=good.find(t=>t.driver_number===number),start=seconds(q.date_start),finish=q.lap_duration;
 const stint=stints.find(s=>s.driver_number===number&&s.lap_start<=q.lap_number&&s.lap_end>=q.lap_number);
 assert.equal(stint.compound,'SOFT');
 const sky=weather.filter(s=>seconds(s.date)>=start-45&&seconds(s.date)<start+finish);
 assert.ok(sky.length&&sky.every(k=>k.rainfall===0));
 const sample=raw.map(d=>({time:seconds(d.date)-start,v:d.speed,rpm:d.rpm,gear:d.n_gear,tps:d.throttle,brake:d.brake}));
 assert.ok(sample[0].time<0&&sample.at(-1).time>finish);
 let distance=0,maxGap=0;
 const segment=[];
 for(let j=1;j<sample.length;j++){
  const a=sample[j-1],b=sample[j],h=b.time-a.time;
  if(b.time<0||a.time>=finish)continue;
  // Feed has isolated 1.24 s gaps; the speed-crossing samples below have a stricter gate.
  assert.ok(h>0&&h<1.3);maxGap=Math.max(h,maxGap);
  const t=Math.max(0,a.time),u=Math.min(b.time,finish);
  const before=a.v+(b.v-a.v)*(t-a.time)/h,after=a.v+(b.v-a.v)*(u-a.time)/h;
  distance+=(before+after)*(u-t)/7.2;
  segment.push({...b,distance,time:u,v:after});
 }
 assert.ok(Math.abs(1-distance/7004)<.016);
 for(const s of segment)s.s=s.distance*7004/distance;
 function gate([start,end,high]){
   const candidates=segment.filter(t=>t.s>=start&&t.s<end);
   return candidates.reduce((a,b)=>(high?a.v>b.v:a.v<b.v)?a:b);
 }
 const marks=Object.fromEntries(Object.entries(ranges).map(([k,w])=>[k,gate(w)]));
 // Interpolate threshold times. Do not infer a steering angle, G force or
 // individual contact loads from low-rate speed readings.
 const exit=segment.filter(p=>p.time>=marks.hairpin.time&&p.s<1000);
 function crossing(target){
  const j=exit.findIndex(p=>p.v>=target);
  assert.ok(j>0);const a=exit[j-1],b=exit[j];assert.ok(b.time-a.time<.5);return a.time+(target-a.v)*(b.time-a.time)/(b.v-a.v);
 }
 const u=crossing(100);
 const data={number,lap:q.lap_number,time:finish,samples:segment.length,maxGap:round(maxGap),distance:round(distance),speed:Math.max(...segment.map(t=>t.v))};
 for(const [k,t] of Object.entries(marks))data[k]=round(t.v);
 for(const speed of [200,250,300])data['t'+speed]=round(crossing(speed)-u);
 return {data,segment};
}
const laps=drivers.map(lap);
const summary={};
for(const id of Object.keys(laps[0].data)){
 const a=laps.map(r=>r.data[id]).sort((a,b)=>a-b);
 summary[id]={min:a[0],median:round((a[2]+a[3])*.5),max:a.at(-1)};
}
const curves=[];
for(let x=10;x<7004;x+=10){
 const v=laps.map(({segment:a})=>{const i=a.findIndex(p=>p.s>x),p=a[Math.max(0,i-1)],q=a[i];
   return i===0?p.v:p.v+(q.v-p.v)*(x-p.s)/(q.s-p.s);
 }).sort((a,b)=>a-b);
 curves.push([x,v[0],(v[2]+v[3])*.5,v[5]].map(round));
}
const doc={session:session.session_key,source:'https://openf1.org/docs/',ranges,summary,laps:laps.map(l=>l.data),curves};
console.table(summary);
writeFileSync('spa-study.json',JSON.stringify(doc,null,2));
