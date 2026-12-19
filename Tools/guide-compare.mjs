// Keep the v2.4 public path as an independent reference. Only the geometry
// transport may change. Every RGB, corner mask and coordinate must match.
import {writeFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';
import './drive.mjs';
import {racingLine,guideScale,guideColor} from '../Simulation/sprint.js';
import {paceBand,paceGrip} from '../Simulation/physics.js';
import {point,frame,LEN} from '../Simulation/track.js';
import {advisory} from '../Simulation/grip-guide.js';
import {starGuide} from '../Simulation/optimal.js';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const r=apex.race;
function reference(type){
 const c=r.me,v=apex.spec(c),band=paceBand(c),start=Math.floor(c.s/3)*3,p=[];
 const physical=c.rig&&v.category==='f1'?advisory(c,r.climate):null;
 const scale=physical?1:r.star?(r.climate.dynamic?Math.sqrt(paceGrip(c)):1):guideScale(c)*Math.sqrt(paceGrip(c)/band);
 const top=physical?390/3.6:(r.star?(v.category==='f1'?390:v.max*1.052):v.max)/3.6;
 const sample=t=>r.star?starGuide(r.solution,t):racingLine(v,t,band);
 for(let s=start;s<start+156;s+=3){
   const a=sample(s),b=sample(s+1.75);
   const brake=t=>physical?physical.at(t+12)<physical.at(t)-.33:sample(t).braking;
   if(type==='corners'&&![0,28,55,-22].some(d=>Math.abs(frame(s+d).k)>.00155||brake(s+d)))continue;
   const rgb=guideColor(c.v,physical?physical.at(s):a.limit,top,scale,r.star&&!physical).map(x=>Math.round(255*Math.sqrt(x)));
   p.push((rgb[0]<<16)|(rgb[1]<<8)|rgb[2],...point(s,a.offset-.33,.065),...point(s,a.offset+.33,.065),
     ...point(s+1.75,b.offset+.19,.065),...point(s+1.75,b.offset-.19,.065));
 }
 return p.length?p:[-1];
}
let samples=0,doubles=0,matched=0;
for(const track of ['spa','sarthe','daytona']){
 for(const [vehicle,sim] of [['499p',false],['gt86',true],['mustang',true],['ferrari',false],['ferrari',true]]){
  for(const weather of ['clear','rain','drizzle','dynamic']){
   apex.init({mode:'time',options:{track,vehicle,weather,pattern:'shower',tuning:{sim},line:'all'}});
   r.state='running';r.count=0;
   for(const type of ['all','corners']){
    r.options.line=type;
    for(const s of [-4,2,90,879,1406,2215,3225,3999,5002,LEN-81,LEN-1,LEN+3,5*LEN+90,5*LEN+5732]){
     const c=r.me;
     c.s=s;c.v=[62,205,245,312,354][samples%5]/3.6;c.damage.front=.22*(samples%5);c.turbulence=(samples%7)*.064;
     c.water=.16*(samples%7);for(const w of c.wheels)w.wear=(samples%9)*.11;
     const g=JSON.parse(apexFrame('{"guideBuffer":true}')).guide;
     const want=reference(type),data=new Float64Array(globalThis.apexGuide);
     assert.equal(g,want.length,[track,vehicle,weather,type,s].join('/'));
     for(let i=0;i<g;i++)if(data[i]!==want[i])throw Error('guide mismatch '+[track,vehicle,weather,type,s,i,data[i],want[i]]);
     samples++;doubles+=g;matched+=Math.floor(g/13);
    }
   }
  }
 }
}
const stats={samples,doubles,matched};
console.log(stats);
writeFileSync('Checks/guide-comparison-'+(process.argv.includes('--260')?'260':'250')+'.json',JSON.stringify(stats,null,2)+'\n');
