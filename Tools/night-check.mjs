// Measure the actual mast feet against the PC driving corridor. Lighting
// structures are scenery only, never collision primitives on the racing line.
import {LEN,frame,point,mod,wallAt,pitFrame,pitPoint,circuit,useCircuit} from '../Simulation/track.js';
import {readFileSync,writeFileSync,existsSync,mkdirSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
mkdirSync('Checks',{recursive:true});
const json=(key)=>{
 if(!existsSync('Tools/Baked/'+key+'.apx'))return JSON.parse(readFileSync('Content/Drive/'+key+'.json','utf8'));
 const buffer=readFileSync('Tools/Baked/'+key+'.apx');
 return JSON.parse(buffer.toString('utf8',8,8+buffer.readUInt32LE(4)));
};
const stats=[];
for(const id of ['spa','daytona','sarthe']){
 useCircuit(id);
 const t=json('night_'+id),track=json('track_'+id);
 const main=t.lights.filter(k=>!k[7]).concat(track.lights);
 const locations=main.map(a=>a[0]).sort((a,b)=>a-b);
 const gap=Math.max(...locations.map((s,i)=>(locations[i+1]??LEN)-s));
 const road=[],lane=[];
 for(let s=0;s<LEN;s+=.5)road.push({...frame(s),s});
 for(let s=-circuit.entry;s<circuit.exit;s+=.5)lane.push({...pitFrame(s),s});
 function nearest(cells,x,y,z){
   let min=Infinity,ref;
   for(const q of cells){
     if(Math.abs(q.y-y)>5||Math.abs(q.x-x)>85||Math.abs(q.z-z)>85)continue;
     const d=(x-q.x)**2+(z-q.z)**2;
     if(d<min){ref=q;min=d}
   }
   if(!ref)return {gap:1e4,side:1,s:-4000};
   const side=Math.sign(ref.dx*(z-ref.z)-ref.dz*(x-ref.x))||1;
   return {gap:Math.sqrt(min),side,s:ref.s};
 }
 let margin=100,pitMargin=100;
 const issues=[];
 for(const [s,d,x,y,z,pit] of t.bases){
   const p=nearest(road,x,y,z),l=nearest(lane,x,y,z);
   const r=p.gap-wallAt(p.s,p.side)-.23;
   const near=l.s>=-circuit.entry&&l.s<circuit.exit;
   const b=near?l.gap-(l.side===circuit.side&&l.s>=-circuit.stall-155&&l.s<=-circuit.stall+20?7.76:2.27):100;
   margin=Math.min(margin,r);pitMargin=Math.min(pitMargin,b);
   if(r<-.025||b<-.025)issues.push([s,d,pit,p.s,r,b].map(q=>+q.toFixed(2)));
 }
 const rec={id,total:locations.length,pits:t.lights.length+track.lights.length-locations.length,gap,margin,pitMargin,issues};
 stats.push(rec);
 console.log(id,'poles',locations.length,rec.pits,'max gap',gap,'closest margins',margin.toFixed(2),pitMargin.toFixed(2),'issues',issues.length,issues.slice(0,5));
 assert(t.lights.every(l=>l.length===8&&l.every(Number.isFinite)));
}
writeFileSync('Checks/night-masts-'+(process.argv.includes('--260')?'260':'250')+'.json',JSON.stringify(stats,null,2)+'\n');
assert(stats.every(q=>q.pits>=8&&q.gap<=76&&q.issues.length===0));
