// Analyse every driving frame, not just the busiest samples. One time
// series covers the whole session, including the pit lane and the finish.
import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';
import {readFileSync,writeFileSync} from 'node:fs';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const [version,label,scenario]=process.argv.slice(2);
assert(/^\d{3}$/.test(version)&&/^[A-Za-z0-9]+$/.test(label)&&/^fulllapspa6[a-z0-9]*$/.test(scenario));
const base=version==='240'?'Intermediate/Soak240/Checks/Spa6'+label+'/Checks/':'Checks/Spa6'+version+label+'/Checks/';
const read=f=>readFileSync(base+f,'utf8');
const report=read('run.txt'),[head,...raw]=read(scenario+'.csv').trim().split(/\r?\n/);
assert(!report.includes('FAIL  ')&&report.includes('PASS  spa 6 laps')&&report.includes('PASS  realtime mix'));
const keys=head.split(','),rows=[];
for(const line of raw){
  const r=line.split(',');
  assert.equal(r.length,keys.length);
  const entry={};
  for(let i=0;i<r.length;i++)entry[keys[i]]=keys[i]==='gear'?r[i]:Number(r[i]);
  // Only the v2.4.0 diagnostic copy recorded raw 10 MHz Windows QPC ticks.
  if(version==='240')entry.gpu/=10000;
  assert(Number.isFinite(entry.sim+entry.wall+entry.scene+entry.time+entry.s+entry.mix+entry.avail)&&entry.wall>0);
  const last=rows.at(-1);
  if(last){
    assert(entry.frame===last.frame+1&&entry.time>=last.time);
    entry.travel=Math.hypot(entry.x-last.x,entry.y-last.y,entry.z-last.z)*.01;
    entry.still=entry.kmh>90&&entry.travel<.0001;
  }
  rows.push(entry);
}
const all=rows.length,finish=rows.at(-1),intro=rows[0];
const sum=(r,f)=>r.reduce((s,a)=>s+f(a),0);
const mean=(r,f)=>sum(r,f)/r.length;
const quant=(x,p)=>x[Math.round((x.length-1)*p)];
const sort=x=>x.sort((a,b)=>a-b);
function stats(r){
 const ms=sort(r.map(x=>x.wall));
 const average=k=>mean(r,v=>v[k]);
 const worst=r.reduce((a,b)=>a.wall<b.wall?b:a);
 return {frames:r.length,from:r[0].time,to:r.at(-1).time,lap:r.at(-1).lap,fps:1000/average('wall'),p50:quant(ms,.5),p95:quant(ms,.95),p99:quant(ms,.99),
         p999:quant(ms,.999),worst:worst.wall,at:worst.time,over25:ms.filter(t=>t>25).length,over50:ms.filter(t=>t>50).length,over100:ms.filter(t=>t>100).length,
         still:r.filter(t=>t.still).length,sim:average('sim'),scene:average('scene'),mix:average('mix'),wetfx:average('wetfx'),game:average('game'),render:average('render'),rhi:average('rhi'),gpu:average('gpu'),field:average('field'),
         working:average('working'),private:average('private'),free:average('avail'),wet:average('wet'),mean:average('mean'),rain:average('rain'),cloud:average('cloud'),dusk:average('dusk'),pits:r.at(-1).pits};
}
const laps=Array.from({length:6},(_,i)=>rows.filter(r=>r.lap===i+1)).filter(t=>t.length).map(stats);
const bins=new Map();
for(const r of rows){
 const j=Math.floor(r.time/5)*5;
 if(!bins.has(j))bins.set(j,[]);
 bins.get(j).push(r);
}
const parts=Array.from(bins.values()).map(stats),total=stats(rows);
const worst=parts.filter(q=>q.to-q.from>=4).sort((a,b)=>a.fps-b.fps).slice(0,15);
assert(finish.s>=42000&&finish.lap===6&&total.mix>0&&total.sim>0);
if(!scenario.includes('tail'))assert(laps.length===6&&intro.time<5);
// Match the same stretch of track, not two clocks after different stops.
const segments=new Map();
for(const row of rows){
  const metres=Math.max(0,Math.min(7004,row.s-7004*(row.lap-1)));
  const sector=Math.min(69,Math.floor(metres/100));
  const key=[row.lap,sector].join('/');
  if(!segments.has(key))segments.set(key,[]);
  segments.get(key).push(row);
}
const distances=[...segments.entries()].map(([key,t])=>{
  const [lap,sector]=key.split('/').map(Number);
  const wall=sort(t.map(v=>v.wall)),avg=mean(t,v=>v.wall);
  return {lap,sector,fps:1000/avg,p99:quant(wall,.99),max:wall.at(-1),over50:wall.filter(v=>v>50).length,
    frames:t.length,kmh:mean(t,v=>v.kmh),wet:mean(t,v=>v.wet),sun:36-28*mean(t,v=>v.dusk),gpu:mean(t,v=>v.gpu)};
});
assert.equal(distances.reduce((n,b)=>n+b.frames,0),all);
const mode=report.match(new RegExp(scenario+' ([0-9]+x[0-9]+) OK state=finished track=spa car=499p'));
assert(mode&&report.includes('PASS  six-lap start '+scenario+' seat='+(scenario.includes('chase')?0:1)+' quality='+(scenario.includes('hd')?1:2)+' controls=1'));
const widthHeight=mode[1];
if(!scenario.includes('tail')&&!scenario.includes('fast')){
  assert.equal(distances.length,420);
  assert(Math.abs(sum(rows,r=>r.wall)*.001/(finish.time-intro.time)-1)<.03,'wall time does not match simulation clock');
}
const result={version,label,scenario,widthHeight,distances,source:report.split(/\r?\n/).filter(l=>l.startsWith('PASS')),total,laps,worst,parts};
writeFileSync('Checks/spa-six-'+version+label+'.json',JSON.stringify(result,(_,v)=>typeof v==='number'?+v.toFixed(5):v,2)+'\n');
console.log('Lap, time, fps, p95, p99, over25, over50, sim, scene, audio, working, private, rain, mean water, dusk, pits');
for(const q of laps)console.log(q.lap,...[q.to-q.from,q.fps,q.p95,q.p99,q.over25,q.over50,q.sim,q.scene,q.mix,q.working,q.private,q.rain,q.mean,q.dusk,q.pits].map(k=>+k.toFixed(2)));
console.log('total',all,'frames, still',total.still,'worst 5s sections [lap, from, fps, p99, sim, scene]');
for(const q of worst.slice(0,5))console.log([q.lap,q.from,q.fps,q.p99,q.sim,q.scene].map(k=>+k.toFixed(2)));
