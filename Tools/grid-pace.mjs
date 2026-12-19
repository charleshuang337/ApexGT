// Flying judge's test. Isolate the opponents by parking the player outside
// classification. Advance actual field physics at 120 Hz under normal AI inputs.
import './drive.mjs';
import {writeFileSync,mkdirSync} from 'node:fs';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const levels=['easy','normal','pro','ace'],tracks=['spa','sarthe','daytona'],weather=['clear','drizzle','rain'];
export function test(level,track='spa',sky='clear',opponents=1,sim=true){
 apex.init({mode:'race',introVersion:1,options:{vehicle:'ferrari',track,opponents,level,weather:sky,
   manual:true,laps:1,damage:true,wear:true,tuning:{sim}}});
 const r=apex.race,a=r.cars[opponents],cars=r.cars.slice(1);
 r.start();r.state='running';r.count=0;r.me.finish=.01;
 const dt=1/120;
 let peak=0,maxG=0,timeOff=0,first=null,side=0,active=0,demand=0,maxCount=0;
 for(let k=0;k<120*385&&!cars.every(c=>c.finish||c.retired);k++){
   r.time+=dt;r.advanceField({gas:0,brake:0,steer:0},dt);
   peak=Math.max(peak,a.v*3.6);maxG=Math.max(maxG,Math.abs(a.latAcc/9.81));if(a.off)timeOff+=dt;
   side=Math.max(side,Math.abs(a.x));
   if(!first&&(a.off||a.blocked||a.retired))first=a.s;
   active+=a.boost&&!a.finish?dt:0;demand=Math.max(demand,a.rig?.drawKW||0);
   if(k%10===0){
     const count=cars.filter(c=>c.off||c.blocked).length;
     maxCount=Math.max(maxCount,count);
     assert.ok(cars.every(c=>Number.isFinite(c.s+c.v+c.power+c.x)&&c.power<=1&&c.power>=0));
   }
 }
 const summary={level,track,weather:sky,opponents,sim,first,peak,maxG,timeOff,maxX:side,active,demand,
   finish:a.finish||0,fieldTimes:cars.map(c=>c.finish||0).sort((a,b)=>a-b),
   offCount:maxCount,completed:cars.filter(c=>c.finish).length,dnf:cars.filter(c=>c.retired).length};
 const n=a=>Math.round(a*100)/100;
 console.log(track,sky,level,opponents,sim?'full':'classic',n(summary.finish),n(peak),n(maxG),n(side),n(timeOff),summary.completed,summary.dnf,summary.offCount);
 return summary;
}
const single=[],grids=[];
if(process.argv.includes('--pack')){
 for(const [track,sky,level,count] of [['spa','clear','ace',11],['spa','rain','normal',11],['sarthe','clear','ace',5],['daytona','rain','pro',11],['spa','drizzle','ace',11],['daytona','clear','ace',11],['sarthe','drizzle','normal',11]])grids.push(test(level,track,sky,count));
}else{
 for(const track of tracks)for(const sky of weather)for(const level of levels)single.push(test(level,track,sky));
 single.push(test('ace','spa','clear',1,false));
}
mkdirSync('Checks',{recursive:true});
writeFileSync('Checks/grid-'+(grids.length?'pack':'solo')+'-230.json',JSON.stringify({single,grids},(_,v)=>typeof v==='number'?+v.toFixed(5):v,2)+'\n');
for(const q of single.filter(q=>q.sim)){
 assert.ok(q.completed===1&&q.timeOff<.3&&q.peak<347&&q.maxG<6.3&&q.demand>0&&q.demand<=350.001,JSON.stringify(q));
}
if(single.length){
 for(const t of tracks)for(const w of weather){
   const a=single.filter(q=>q.sim&&q.track===t&&q.weather===w);
   assert(a[0].finish>a[1].finish&&a[1].finish>a[2].finish&&a[1].finish>a[3].finish);
 }
 assert(single.at(-1).peak>single[3].peak+10);
}
for(const q of grids)assert(q.completed===q.opponents&&q.dnf===0,'unresolved field '+JSON.stringify(q));
