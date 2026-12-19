// Run a normal, changing-weather field from the grid with no skipped laps.
// A virtual driver can call the same pit request that a player can cancel.
import './drive.mjs';
import {writeFileSync,mkdirSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const r=apex.race,dt=1/120;
const audits=[];
for(const [track,laps,pattern] of [['daytona',7,'shower'],['spa',5,'front'],['spa',4,'clearing']]){
  const wet=pattern==='clearing';
  apex.init({introVersion:1,mode:'race',options:{track,vehicle:'ferrari',opponents:2,laps,level:'normal',weather:'dynamic',pattern,
    manual:false,wear:true,damage:true,compound:wet?'wet':'medium',tuning:{sim:true}}});
  r.start();
  const p=r.me,rows=r.cars.map(c=>({id:c.id,compounds:[c.compound],changes:[],laps:[],incidents:0}));
  let low=1,high=0,peak=0,off=0;
  for(let i=0;i<120*1200&&['running','countdown'].includes(r.state);i++){
    if(r.state==='running'&&p.pit.weatherChoice&&!p.pit.planned&&!p.pit.stage)r.togglePit();
    const cmd=r.state==='running'&&!p.pit.stage?{...r.robot(p,dt),steer:0}:{gas:1,steer:0,brake:0};
    r.step(cmd);
    for(const c of r.cars){
      const row=rows[c.id];
      assert(c.rig&&Number.isFinite(c.power+c.s+c.x+c.rig.frontG+c.rig.rearG));
      assert(c.power>=0&&c.power<=1&&c.water>=0&&c.water<=1);
      if(c.compound!==row.compounds.at(-1)){
        row.changes.push([r.time,c.s,c.water,r.climate.rain,c.compound]);
        row.compounds.push(c.compound);
      }
      if(c.lapMark>row.laps.length)row.laps.push(c.lastLap);
      if(c.blocked)row.incidents++;
    }
    if(p.off)off++;
    low=Math.min(low,p.water);high=Math.max(high,p.water);
    peak=Math.max(peak,3.6*p.v);
  }
  const report={track,pattern,laps,low,high,peak,off:off/120,clock:r.time,state:r.state,rows};
  audits.push(report);
  console.log(track,pattern,r.state,+r.time.toFixed(3),+low.toFixed(3),+high.toFixed(3),rows.map(k=>k.compounds.join('/')).join(' '));
  mkdirSync('Checks',{recursive:true});
  writeFileSync('Checks/dynamic-audit-240.json',JSON.stringify(audits,(_,v)=>typeof v==='number'?+v.toFixed(4):v,2)+'\n');
}
assert(audits.every(a=>a.rows.every(c=>!c.incidents)&&a.state==='finished'&&a.rows[0].laps.length===a.laps&&a.high-a.low>.36));
assert(audits[0].rows[0].compounds.some(t=>t==='wet'||t==='inter'));
assert(!['wet','inter'].includes(audits[0].rows[0].compounds.at(-1)));
const tyres=audits[1].rows[0].compounds;
assert(tyres.includes('inter')&&tyres.indexOf('wet')>tyres.indexOf('inter'));
assert(!['wet','inter'].includes(audits[2].rows[0].compounds.at(-1)));
