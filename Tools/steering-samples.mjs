import assert from 'node:assert/strict';
import {readFileSync,writeFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const id=process.argv[2]||'MotionLab220';
const live=/^v[0-9]/.test(id);
const txt=readFileSync(live?'Checks/'+id+'-motion.txt':'Checks/'+id+'/Checks/run.txt','utf8');
assert.ok(!/^FAIL | ERROR /m.test(txt));
const rows=label=>txt.split(/\r?\n/).filter(k=>k.startsWith('steering '+label+' ')).map(t=>t.split(' ').slice(2).map(Number));
const dry=rows('motionrack'),wet=rows('motionrackwet');
assert.equal(dry.length,wet.length);assert.ok(dry.length>=405);
const proof={};
for(const [n,list] of [['dry',dry],['wet',wet]]){
 const trace=readFileSync('Checks/'+(live?'':id+'/Checks/')+'motionrack'+(n==='dry'?'':'wet')+'.csv','utf8').trim().split(/\r?\n/).slice(18).map(t=>t.split(',').map(Number));
 const values=key=>list.map(r=>r[key]);
 const maxAbs=k=>Math.max(...values(k).map(Math.abs));
 const mean=v=>v.reduce((a,b)=>a+b,0)/v.length;
 const magnitudes=[],jerks=[];let last=null;
 const rms=a=>Math.sqrt(mean(a.map(x=>x*x)));
 for(let k=1;k<trace.length;k++){
   const a=trace[k],b=trace[k-1];
   const step=at=>[at,at+1,at+2].map(i=>(a[i]-b[i])*.01/a[1]);
   const d=step(8);
   if(last)jerks.push(Math.hypot(...d.map((v,i)=>v-last[i])));
   last=d;
   const v=(a[4]+b[4])*.5;
   assert.ok(Math.hypot(...step(5))>.9*v&&Math.hypot(...d)>.80*v);
   magnitudes.push(Math.hypot(...d)/v-1);
 }
 const angle=maxAbs(1),signal=mean(values(2)),off=maxAbs(4),v=Math.max(...values(5))*3.6;
 assert.ok(angle>2.2&&angle<=2.31&&off<5&&v>287&&signal>.10);
 assert.ok(list.every(x=>x[2]>0&&x[2]<1&&x[3]>=.78&&x[3]<.8));
 const jump=jerks.sort((a,b)=>a-b)[Math.floor(jerks.length*.99)];
 assert.ok(jump<5.5&&rms(magnitudes)<.06);
 proof[n]={frames:trace.length,angle,off,v,signal,jump,eyeRMS:rms(magnitudes)*100};
}
assert.ok(dry.every((q,i)=>q[1]===wet[i][1]));
assert.ok(proof.wet.signal<.89*proof.dry.signal);
console.log(proof);
writeFileSync('Checks/'+id+'-rack.json',JSON.stringify(proof,null,2));
