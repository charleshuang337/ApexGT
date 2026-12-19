import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
import {readFileSync,writeFileSync,statSync} from 'node:fs';
process.chdir(fileURLToPath(new URL('../Checks/',import.meta.url)));
const input=process.argv.slice(2).filter(k=>!k.startsWith('--bucket='));
const bucket=process.argv.find(k=>k.startsWith('--bucket='))?.slice(9);
if(bucket){assert.match(bucket,/^[A-Za-z0-9_-]+$/);process.chdir(bucket+'/Checks')}
const summary=[];
for(const key of input){
  if(!/^fulllap\w*$/.test(key))throw Error('Expected a fulllap test name');
  // A successful screenshot is not proof that the trace was written.
  // Reject leftover files from a previous, differently named package.
  if(Math.abs(statSync(key+'.csv').mtimeMs-statSync(key+'.png').mtimeMs)>5000)
    throw Error('Frame trace is stale for '+key+'. Capture in a new test bucket.');
  const rows=readFileSync(key+'.csv','utf8').trim().split(/\r?\n/);
  const header=rows.shift().split(',');
  const data=rows.map(row=>Object.fromEntries(row.split(',').map((v,i)=>[header[i],Number(v)])));
  const speeds=data.map(p=>p.kmh),dt=data.map(p=>p.wall_ms).sort((x,y)=>x-y);
  const num=n=>Number(n.toFixed(3));
  const mean=a=>a.reduce((x,y)=>x+y,0)/a.length;
  const last=data.at(-1),length=key.includes('long')?13626:key.includes('oval')?4023:7004;
  assert.ok(data.length>400&&data[0].time<1&&last.s>length-40,key+' incomplete timing trace '+JSON.stringify(last));
  const p=percent=>num(dt[Math.round(percent*.01*(dt.length-1))]);
  const rain=Math.max(...data.map(x=>x.rain));
  let stuck=0,warps=0,peakD=0;
  for(let i=1;i<data.length;i++){
    const x=data[i],y=data[i-1];
    const delta=Math.hypot(x.x-y.x,x.y-y.y,x.z-y.z)*.01;
    if(x.kmh>180&&delta<.001)stuck++;
    const missed=Math.abs(delta-(x.time-y.time)*(x.kmh+y.kmh)/7.2);
    if(missed>2.1)warps++;
    peakD=Math.max(peakD,missed);
    assert.ok(x.frame===y.frame+1&&x.time>y.time&&Number.isFinite(x.wall_ms));
  }
  const worst=data.slice().sort((a,b)=>b.wall_ms-a.wall_ms).slice(0,15);
  const bins=Array.from({length:Math.ceil((key.endsWith('practice')?last.s:length)/100)},(_,idx)=>{
    const batch=data.filter(p=>p.s>=idx*100&&p.s<(idx+1)*100);
    return {s:idx*100,frames:batch.length,fps:batch.length?num(1000/mean(batch.map(p=>p.wall_ms))):null};
  });
  const row={key,frames:dt.length,lap:num(last.time),maxKmh:num(Math.max(...speeds)),fps:num(1000/mean(dt)),
    p50:p(50),p95:p(95),p99:p(99),p999:p(99.9),worstMs:p(100),over25:dt.filter(d=>d>25).length,
    over50:dt.filter(d=>d>50).length,rain,stuck,warps,maxEyeError:num(peakD)};
  summary.push(row);
  writeFileSync(key+'-report.json',JSON.stringify({row,worst,bins},null,2));
  if(key.includes('storm'))assert.ok(rain>.9&&last.rain<.03,'has not traversed the storm');
  if(stuck||warps)process.exitCode=1;
}
console.table(summary);
assert.ok(input.length);
