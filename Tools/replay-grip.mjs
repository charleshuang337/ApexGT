// Deterministic QA replay. Only the four raw inputs enter the shipping game.
// The expected data stays outside the player and only validates the trace.
import {lap,display} from './corner-driver.mjs';
import {readFileSync,writeFileSync,mkdirSync} from 'node:fs';
import assert from 'node:assert/strict';
import {createHash} from 'node:crypto';
const bucket=process.argv[2]||'GripLap230';
assert.match(bucket,/^[a-zA-Z][a-zA-Z0-9_-]{0,40}$/);
const out='Checks/'+bucket+'/Checks/';
mkdirSync(out,{recursive:true});
const mode=process.argv[3];
if(!mode){
  const settings={"low":2.03,"air":0.00815,"margin":1.035,"stop":0.853,"line":0.835,"progressive":true,"tuning":{"tc":false,"abs":false},"pickup":3,"minimum":0.368,"ramp":0.019,"exit":0.54,"pressure":0.452,"wear":true};
  const q=lap(settings);
  display(q);
  assert(q.complete&&q.metres===7004&&!q.off&&q.lap<114);
  const csv=q.inputs.map(([s,a,b,d])=>[s,a,b,+!!d].join(',')).join('\n')+'\n';
  const digest=createHash('sha256').update(csv).digest('hex');
  const trace={settings,lap:q.lap,peak:q.peak,maxBeta:q.maxBeta,maxG:q.maxG,maxX:q.maxX,frames:q.inputs.length,digest,groups:q.groups,traces:q.traces};
  writeFileSync(out+'formula-lap.csv',csv);
  writeFileSync(out+'expected.json',JSON.stringify(trace)+'\n');
  console.log('60 Hz steering, throttle, brake, boost',q.inputs.length,'frames',digest);
}else{
  assert(['attack230','filmattack230'].includes(mode));
  const expected=JSON.parse(readFileSync(out+'expected.json','utf8'));
  const inputs=readFileSync(out+'formula-lap.csv','utf8');
  assert.equal(createHash('sha256').update(inputs).digest('hex'),expected.digest);
  const rows=readFileSync(out+mode+'.csv','utf8').trim().split(/\r?\n/);
  const keys=rows.shift().split(',');
  const log=rows.map(row=>Object.fromEntries(row.split(',').map((s,j)=>[keys[j],+s])));
  assert.equal(log.length,expected.frames,'capture length');
  const frames=inputs.trim().split('\n').map(s=>s.split(',').map(Number));
  let distance=0,peak=0,lat=0,slip=0,peakX=0,torque=0,down=0,front=0,rear=0,dErr=0,vErr=0,xErr=0;
  for(const [i,r] of log.entries()){
    assert.equal(r.frame,i);
    assert.equal(Object.keys(r).length,keys.length);
    assert(Object.values(r).every(Number.isFinite));
    assert(r.valid===1&&r.s>=distance&&r.s<=7004.01,'invalid lap at '+JSON.stringify(r));
    assert(r.front>=0&&r.front<=1&&r.rear>=0&&r.rear<=1,'tyre force');
    assert.deepEqual([r.wheel,r.gas,r.brake,r.boost],frames[i],'input at '+i);
    distance=r.s;
    peak=Math.max(peak,r.kmh);lat=Math.max(lat,Math.abs(r.lat));slip=Math.max(slip,Math.abs(r.beta));
    peakX=Math.max(peakX,Math.abs(r.x));torque=Math.max(torque,r.torque);down=Math.max(down,r.load);
    front=Math.max(front,r.front);rear=Math.max(rear,r.rear);
    if(i%3===0){
      // Render interpolation trails the contact state by at most one 120 Hz step.
      const [time,s,v,,,,,,x]=expected.traces[i/3];
      assert(Math.abs(time-r.t)<.0002,'clock at '+i);
      dErr=Math.max(dErr,Math.abs(s-r.s));vErr=Math.max(vErr,Math.abs(v-r.kmh));xErr=Math.max(xErr,Math.abs(x-r.x));
    }
  }
  const last=log.at(-1),cams=[...new Set(log.map(r=>r.cam))];
  const wall=log.slice(60,-2).map(r=>r.ms).sort((a,b)=>a-b);
  const summary={mode,frames:log.length,digest:expected.digest,cams,distance,finish:last.finish,
    peak,lat,slip,peakX,torque,down,front,rear,renderError:{dErr,vErr,xErr},
    ...(mode==='attack230'?{wallMs:{median:wall[Math.floor(wall.length*.5)],p95:wall[Math.floor(wall.length*.95)],p99:wall[Math.floor(wall.length*.99)],max:wall.at(-1),mean:wall.reduce((a,v)=>a+v,0)/wall.length}}:{})};
  console.log(JSON.stringify(summary,null,2));
  if(mode==='attack230')assert(summary.wallMs.median>1,'clock must include a rendered frame');
  assert.equal(distance,7004);
  assert(Math.abs(last.finish-expected.lap)<.003,'native finish vs JS');
  assert(dErr<1.15&&vErr<1.65&&xErr<.11,'render position vs reference');
  assert(peak>320&&peak<342&&lat>4.3&&lat<6&&peakX<5.5&&slip<8);
  assert(torque>2800&&down>2&&front>.965&&rear>.965);
  assert(mode!=='filmattack230'||cams.includes(0)&&cams.includes(1));
  writeFileSync(out+mode+'-report.json',JSON.stringify(summary,null,2)+'\n');
}
