// Reference illumination along the spline. This estimates relative direct
// light only. Pixel contrast and performance are measured separately in UE.
import {useCircuit,point,LEN} from '../Simulation/track.js';
import {readFileSync,writeFileSync} from 'node:fs';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const coord=([x,y,z])=>[-z,x,y],sub=(a,b)=>a.map((v,i)=>v-b[i]),dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0);
const norm=a=>{const d=Math.hypot(...a);return a.map(x=>x/d)};
const radii=[];
for(const id of ['spa','sarthe','daytona']){
  useCircuit(id);
  const get=k=>JSON.parse(readFileSync('Content/Drive/'+k+'_'+id+'.json','utf8')).lights;
  const list=[...get('track'),...get('night')].map(v=>({s:v[0],pos:v.slice(1,4).map(c=>c/100),aim:norm(sub(v.slice(4,7),v.slice(1,4))),pit:v[7],throwMetres:Math.hypot(...sub(v.slice(4,7),v.slice(1,4)))/100}));
  const rows=Array.from({length:LEN},(_,s)=>{
    const p=coord(point(s,0)),u=norm(sub(coord(point(s,0,.1)),p));
    const lum=[];
    for(const {pos,aim,pit,throwMetres} of list){
       const x=p[0]-pos[0];if(Math.abs(x)>100)continue;
       const d=sub(p,pos),r2=dot(d,d);
       const range=pit?47:Math.max(58,Math.min(100,32+1.42*throwMetres));
       const power=pit?870:id==='daytona'?1930:1320*Math.min(11,Math.max(.84,(throwMetres/19.8)**2.45));
       const old=pit?1120:id==='daytona'?2310:1630;
       if(r2<100**2)lum.push({range,inv:power/r2,legacy:old/r2,d:Math.sqrt(r2),n:Math.max(-dot(u,norm(d)),0),cos:dot(norm(d),aim)});
    }
    return lum;
  });
  for(const [inner,outer,radius] of [[25,62,58.5],[47,74,null]]){
    const u=Math.cos(inner*Math.PI/180),v=Math.cos(outer*Math.PI/180);
    const L=rows.map(a=>a.reduce((q,t)=>q+(radius?t.legacy:t.inv)*t.n*Math.max(0,1-(t.d/(radius??t.range))**4)**2*Math.min(1,Math.max(0,(t.cos-v)/(u-v)))**2,0));
    const ordered=L.slice().sort((a,b)=>a-b),p=f=>ordered[Math.floor(f*(LEN-1))];
    const change=L.map((x,k)=>Math.max(x,L[(k+10)%LEN])/Math.max(.02,Math.min(x,L[(k+10)%LEN])));
    radii.push({id,inner,outer,radius,min:p(0),p05:p(.05),median:p(.5),p95:p(.95),high:p(1),lowAt:L.indexOf(p(0)),ratio:Math.max(...change),dark:L.filter(x=>x<.7).length});
  }
}
console.table(radii.map(r=>Object.fromEntries(Object.entries(r).map(([k,v])=>[k,typeof v==='number'?+v.toFixed(3):v]))));
assert(radii.filter(r=>!r.radius).every(r=>r.dark===0&&r.ratio<5&&r.p95<6));
writeFileSync('Checks/night-illumination-'+(process.argv.includes('--260')?'260':'250')+'.json',JSON.stringify(radii,null,2)+'\n');
