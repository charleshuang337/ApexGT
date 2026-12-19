// End-to-end driving. No advance of the field clock, wheel or position
// except through the same race.step() used by the game.
import './drive.mjs';
import {spec} from '../Simulation/vehicles.js';
import {mod} from '../Simulation/track.js';
import {qualifyingView} from '../Simulation/qualifying.js';
import {writeFileSync,mkdirSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const cases=[
 ['spa','ferrari','clear',false,11,'short','normal'],
 ['spa','ferrari','rain',true,11,'short','normal'],
 ['sarthe','499p','clear',false,6,'short','normal'],
 ['daytona','mustang','clear',true,11,'short','normal'],
 ['spa','ferrari','dynamic',true,11,'short','normal'],
 ['spa','ferrari','clear',true,11,'full','normal'],
 ['sarthe','gt86','rain',false,6,'short','easy'],
 ['daytona','mustang','clear',true,7,'full','normal'],
 ['spa','gt86','clear',false,11,'short','normal'],
 ['spa','ferrari','clear',true,11,'short','ace'],
 ['sarthe','499p','dynamic',true,11,'full','normal']
];
const picks=(process.argv[2]??'0,1,2,3,4,5').split(',').map(Number);
const tag=process.argv[3]||'field';
assert(/^[A-Za-z0-9]+$/.test(tag));
const screen=actions=>JSON.parse(apexFrame(JSON.stringify({actions})));
const output=[];
const r=apex.race;
mkdirSync('Checks',{recursive:true});
for(const k of picks){
 const [track,vehicle,weather,sim,opponents,qualFormat,level]=cases[k];
 const record={k,track,vehicle,weather,sim,opponents,level,qualFormat,rounds:[]};
 apex.init({introVersion:1,mode:'qualifying',options:{qualFormat,level,opponents,manual:false,track,vehicle,wear:true,damage:true,
  light:'night',weather,pattern:'shower',compound:weather==='rain'?'wet':'soft',tuning:{sim}}});
 let frame=screen(['prepare','modes','start']);
 for(let period=1;period<=3;period++){
  assert.equal(r.state,'countdown');assert.equal(r.qual.round,period);
  const q=r.qual,car=r.me;
  let steps=0,blue=0,yields=0,given=0,drive=0,hot=0,cool=0,max=0,release=0,pass=0,maxWait=0;
  const statuses=new Set(),lastTarget=new Map(),traffic=new Set(),voice=new Set();
  const cap=Math.ceil((q.budget+Math.max(160,2.35*r.stintPace)+4)*120);
  while(r.state!=='qualResults'&&steps++<cap){
    let input={gas:0,brake:0};
    if(r.state==='running'&&!car.finish){
      const before=car.q.phase;
      if(!car.pit.stage&&!car.retired){
        r.options.level='pro';
        input=r.robot(car,apex.step);
        r.options.level=level;
      }
      statuses.add(before);
      drive++;if(before==='hot')hot++;if(before==='cool')cool++;
      if(!release&&!car.pit.stage)release=Math.max(.0001,r.time-q.start);
    }
    r.step({...input,steer:0});
    if(steps%24===0){
      frame=screen([]);
      assert.equal(frame.qual.round,period);
      for(const key of frame.voice)if(key.startsWith('q'))voice.add(key);
      for(const c of r.cars){
       assert([c.s,c.x,c.v,c.rate,c.yaw,c.power].every(Number.isFinite),'non-finite car');
       // Out-of-control cars cannot gain energy from a flat tyre when
       // sliding backwards. Keep a physically generous per-model guard.
       assert(c.v*3.6<Math.max(400,1.15*spec(c).max),'unphysical speed '+[k,c.id,c.v*3.6]);
       if(c.blue)blue++;
       if(c.q.giveTo>=0){
         if(c.id===0)given++;else yields++;
         const key=c.id+'/'+c.q.giveTo,old=lastTarget.get(key);
         if(old>3&&c.q.yieldGap<0)pass++;
         lastTarget.set(key,c.q.yieldGap);traffic.add(key);
       }
       if(c.q.phase==='hot'&&c.q.invalid)maxWait++;
       max=Math.max(max,c.v*3.6);
      }
    }
  }
  assert.equal(r.state,'qualResults','session stalled '+k+' '+period+' t='+r.time);
  const a=qualifyingView(r,true);
  assert(a.finished&&a.left===0&&a.grid.length===opponents+1&&blue===0);
  const ranked=a.rows.filter(t=>!t.retired);
  assert(ranked.every((t,j)=>!t.best||((j===0||ranked[j-1].best>0&&Math.round(ranked[j-1].best*1000)<=Math.round(t.best*1000))&&t.best>20&&t.laps>0)));
  assert(a.rows.every((c,i)=>!c.retired||i>=ranked.length));
  if(!a.complete)assert(a.rows.slice(0,a.cutoff).every(c=>c.best&&!c.retired));
  const times=a.rows.filter(t=>t.best>0).map(t=>t.best);
  const stage={period,steps,time:r.time-q.start,release,statuses:[...statuses],push:hot/120,cool:cool/120,yields,given,
    interactions:traffic.size,pass,voice:[...voice],max,grid:a.grid.map(t=>t.number),actual:a.rows.length,
    classified:times.length,dnfs:a.rows.filter(t=>t.retired).length,rank:a.rank,best:a.best,cutoff:a.cutoff,advanced:a.advanced,rows:a.rows};
  record.rounds.push(stage);
  console.log(k,'Q'+period,'P'+a.rank,times.length+'/'+a.rows.length,'timed','DNF',stage.dnfs,'best',+a.best.toFixed(3),'max',+max.toFixed(1),'give',given,'yield',yields,'release',+release.toFixed(1));
  if(!a.advanced)break;
  const check=r.time;
  frame=screen(['Enter']);
  assert(r.time===check&&r.cars.every(c=>c.q.best===0)&&r.cars.length===a.cutoff);
 }
 const last=record.rounds.at(-1);
 const before=screen([]).qual;
 frame=screen(['toRace']);
 assert(frame.gridPlace===before.rank&&frame.state==='ready'&&frame.mode==='race');
 const actual=r.cars.slice().sort((a,b)=>b.s-a.s).map(t=>t.number);
 assert.deepEqual(actual,last.grid);
 record.grid=actual;
 output.push(record);
 writeFileSync('Checks/qualifying-'+tag+'-260.json',JSON.stringify(output,(_,v)=>typeof v==='number'?+v.toFixed(5):v,2)+'\n');
}
assert(output.every(t=>t.rounds.every(q=>q.classified>=Math.ceil(q.actual*.6))),'too few completed timed laps');
console.log('Completed field tests',picks.length,output.reduce((n,a)=>n+a.rounds.reduce((s,q)=>s+q.steps,0),0),'steps');
