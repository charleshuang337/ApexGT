// Cross-check the UE actor transforms and the independent steering trace.
// One record per 60 Hz rendered frame, in centimetres in the box frame.
import {readFileSync,writeFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const bucket=process.argv[2]||'FilmHQ240';
assert(/^[A-Za-z0-9_]+$/.test(bucket));
const base='Checks/'+bucket+'/Checks/';
const log=readFileSync(base+'run.txt','utf8').trim().split(/\r?\n/);
const model=JSON.parse(readFileSync('Content/Drive/car_ferrari.json','utf8'));
const hubs=[0,1,2,3].map(j=>model.parts.find(p=>p.role==='wheel'+j).pivot);
const report=[];
for(const name of ['filmbay240','filmbay240late','filmbay240seat']){
 const lines=log.filter(r=>r.startsWith('carry '+name+' ')).map(s=>{
   const [frame,phase,time,axis,angle,hands,x,y,z,speed]=s.split(' ').slice(2);
   return {frame:+frame,phase,time:+time,axis:+axis,angle:+angle,hands:+hands,speed:+speed};
 });
 assert(lines.length>650&&lines.every((r,i)=>i===r.frame));
 const motion=lines.filter(q=>q.phase==='in'),box=lines.filter(q=>q.phase==='box'),out=lines.filter(q=>q.phase==='out');
 assert(motion.length>65&&box.length>=152&&out.length>60);
 assert(Math.max(...motion.map(v=>v.axis))>1&&Math.min(...motion.map(v=>v.axis))< -1);
 assert(Math.max(...out.map(v=>v.axis))>1&&Math.min(...out.map(v=>v.axis))< -1);
 assert(box.every(r=>Math.abs(r.axis)<.01&&Math.abs(r.angle)<.001&&r.speed===0));
 const delay=-box[0].time,late=name.endsWith('late');
 assert(late?delay>=1&&delay<=3:delay===0);
 const onSite=lines.filter(r=>r.time!==-9);
 assert(onSite.every((r,i)=>r.frame===i&&r.hands===8)&&onSite.at(-1).time>6.1);
 const timeStep=Math.max(...onSite.slice(1).map((r,i)=>r.time-onSite[i].time));
 const samples=[];
 for(const s of readFileSync(base+name+'.csv','utf8').trim().split(/\r?\n/).slice(1)){
  const [f,t,k,...xyz]=s.split(',');(samples[+f]??={t:+t})[k]=xyz.map(Number);
 }
 const max={},min={};let wrong=0;
 const show=(key,v,t,mod)=>{if(max[key]===undefined||max[key].v<v)max[key]={v:+v.toFixed(2),t,mod}};
 const low=(key,v,t,mod)=>{if(min[key]===undefined||min[key].v>v)min[key]={v:+v.toFixed(2),t,mod}}
 const len=(a,b,d=3)=>Math.hypot(...a.slice(0,d).map((x,i)=>x-b[i]));
 for(const [idx,s] of samples.entries()){
  assert(Object.keys(s).length===21,'All legs, gloves and tyres must be present');
  const {t}=s;let prev=samples[idx-1];
  for(let j=0;j<8;j++){
    let o=s['bayleg'+(j>3?j+2:j)];
    if(!o){wrong++;continue;}
    if(prev)show('body',len(o,prev['bayleg'+(j>3?j+2:j)]),t,j);
    for(let k=0;k<j;k++)low('two',len(o,s['bayleg'+(k>3?k+2:k)],2),t,[j,k]);
    if(j>=4)continue;
    const tyre=s['bayrubber'+j],body=s['bayleg'+(j+6)];
    if(t<-.42||t>2.54)for(const w of ['L','R']){const dist=len(tyre,s['baygrip'+w+(j+6)]);
     show('grip',dist,t,j);low('grip',dist,t,j);
    }
    if(prev){
     if(prev.t<1.31&&t>=1.31){
       // At exchange, ownership of the rim on each side of the hub swaps
       // between the detailed car mesh and the spare held by the technician.
       const [x,y,z]=hubs[j],old=prev['bayrubber'+j];
       const to=d=>[x+d*68,y+Math.sign(y)*65,z+8];
       show('handoff',Math.max(len(tyre,to(-1)),len(old,to(1))),t,j);
     }
     else show('free',len(tyre,prev['bayrubber'+j]),t,j);
     if(t<-.38||t>2.55)show('carrying',len(tyre,prev['bayrubber'+j]),t,j);
     if(t<-.38||t>2.55)show('turn',Math.abs((body[3]-prev['bayleg'+(j+6)][3]+540)%360-180),t,j)
    }
  }
 }
 assert.equal(samples.length,onSite.length);assert.equal(wrong,0);
 const stopped=box[0].frame;
 const parkingStep=Math.max(...[0,1,2,3].map(j=>len(samples[stopped]['bayrubber'+j],samples[stopped-1]['bayrubber'+j])));
 const row={name,frames:lines.length,visible:samples.length,delay,timeStep,parkingStep,min,max};
 console.log(name,samples.length,delay,timeStep.toFixed(4),parkingStep.toFixed(2),min.two.v,max.body.v,max.free.v,max.handoff.v);
 assert(timeStep<.029&&parkingStep<12,'crew skipped on parking frame');
 assert(max.body.v<10.5&&max.free.v<14&&max.turn.v<10,'teleport or abrupt turn');
 assert(max.handoff.v<.5&&min.two.v>60,'swap positions or feet overlap');
 assert(min.grip.v>33&&max.grip.v<36,'hand contact off the tyre');
 report.push(row);
}
writeFileSync('Checks/'+bucket+'-service.json',JSON.stringify(report,null,2)+'\n');
