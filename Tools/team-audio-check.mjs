// Verify timing and content in the actual stereo mix, including the tail
// of a long compound call. Counting keys alone cannot detect an interruption.
import {readFileSync,writeFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';
import './drive.mjs';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const bucket=process.argv[2]||'TeamAudio250';
assert(/^[a-zA-Z0-9]+$/.test(bucket));
const dir='Checks/'+bucket+'/Checks/';
const log=readFileSync(dir+'run.txt','utf8');
const voice=JSON.parse(readFileSync('Content/Drive/voice.json','utf8'));
const pcm=readFileSync('Content/Drive/voice.pcm');
const samples=new Int16Array(pcm.buffer,pcm.byteOffset,pcm.length/2);
const qualifying=process.argv.includes('--qualifying');
function play(key){
 if(qualifying){
   const line=log.split(/\r?\n/).find(l=>l.startsWith('PASS  audioqual260_'+key+' sample_count='));
   const clips=line?.match(/sample_count=(\d+) clips=([^ ]+) subtitle=(.*)$/);
   assert(clips,'missing qualifying call '+key);
   const words=clips[2].split(',');
   const data=new Float32Array(+clips[1]);
   const expected={behind:'qFastBehind',ahead:'qSlowAhead',hold:'qHold',abort:'qAbort',gap:'qToPole',cut:'qOutside',invalid:'qInvalid',flag:'qFlag'};
   assert(words.includes(expected[key]),key+' wrong speech');
   let at=1750;
   for(const k of words){
     assert(voice[k]?.[1]>0,'missing clip '+k);
     const [start,n]=voice[k];
     for(const v of samples.subarray(start,start+n))data[at++]=Math.tanh(v/12800);
   }
   assert.equal(at,data.length,key+' sample count');
   return {data,text:clips[3],words};
 }
 const heavy=key==='heavy',plan=key==='plan',tyres=key==='tyres',gap=key==='gap';
 const r=apex.race;
 apex.init({introVersion:1,mode:'race',quality:1,cam:0,controls:{mode:'keyboard'},options:{track:'spa',vehicle:'ferrari',
    opponents:plan?3:2,laps:10,level:'pro',light:'night',weather:key==='fixed'||tyres?'drizzle':'dynamic',pattern:'front',
    compound:heavy?'inter':'medium',manual:false,wear:true,tuning:{sim:true}}});
 r.state='running';r.count=0;r.time=112;r.laps=[{time:111.92,sectors:[37,69,111.92]}];r.lapStart=111.92;
 r.cars.forEach((c,i)=>{Object.assign(c,{s:7004+[1541,1634,1450,1611][i],x:0,aim:0,v:59,lastLap:[111.92,113.25,110.67,112.42][i],lapMark:1,gear:5,rpm:9100});
    if(c.rig){c.rig.ratio=5;c.rig.rpm=9100}});
 if(heavy)r.time=.604*r.climate.duration;
 if(key==='later'){r.time=0;r.laps=[];r.lapStart=0;r.cars.forEach(c=>{c.s-=7004;c.lapMark=0;c.lastLap=0})}
 r.step({gas:.41,steer:0,brake:0});
 if(tyres){r.me.damage.nose=.11;r.me.wheels[0].wear=.41}
 if(plan)r.me.wheels.forEach(w=>w.wear=.487);
 apexFrame('{}');
 const f=JSON.parse(apexFrame(JSON.stringify({dt:1/60,actions:['T',tyres?'3':gap?'2':plan?'4':'7']})));
 const clips=f.voice.map(k=>{
   assert(voice[k]?.[1]>0,'missing speech clip '+k);
   const [i,n]=voice[k];
   return samples.subarray(i,i+n);
 });
 const data=new Float32Array(1750+clips.reduce((n,c)=>n+c.length,0));
 let at=1750;
 for(const segment of clips)for(const v of segment)data[at++]=Math.tanh(v/12800);
 return {text:f.subtitle,data,words:f.voice};
}
function correlate(signal,mix,offset,from,to,stride){
 let xx=0,xy=0,yy=0;
 for(let i=from;i<to;i+=stride){
   const j=(i*3+offset)*2;
   if(j<0||j+1>=mix.length)continue;
   const x=signal[i],y=(mix[j]+mix[j+1])/65536;
   xx+=x*x;yy+=y*y;xy+=x*y;
 }
 return xy/Math.max(1e-9,Math.sqrt(xx*yy));
}
const rows=[];
const cases=qualifying?['behind','ahead','abort','hold','gap','cut','flag','invalid']:['tyres','gap','heavy','later','fixed','plan'];
for(const k of cases){
 const id=(qualifying?'audioqual260_':'audioteam250_')+k;
 const {text,data,words}=play(k),file=readFileSync(dir+id+'.wav');
 assert.equal(file.toString('ascii',0,4),'RIFF');assert.equal(file.readUInt32LE(24),48000);
 assert.equal(file.readUInt16LE(22),2);assert.equal(file.readUInt16LE(34),16);
 assert.equal(file.length,44+file.readUInt32LE(40));
 const start=log.split(/\r?\n/).find(l=>l.startsWith('PASS  '+id+(qualifying?' sample_count=':' start samples=')));
 assert(start&&log.includes('PASS  '+id+(qualifying?' ended at frame':' speech complete')),id+' sequence missing');
 assert.equal(+start.match(/(?:samples|sample_count)=(\d+)/)[1],data.length,id+' duration '+text);
 assert(start.endsWith(text),id+' caption differs');
 const mix=new Int16Array(file.buffer,file.byteOffset+44,(file.length-44)/2);
 let best=-1,begin=-1;
 for(const n of [0,800,1600,2400])for(let offset=n-4;offset<=n+4;offset++){
    const corr=correlate(data,mix,offset,1750,Math.min(data.length,55000),5);
    if(corr>best){best=corr;begin=offset}
 }
 const total=correlate(data,mix,begin,1750,data.length,3);
 const end=correlate(data,mix,begin,data.length-Math.min(28000,data.length-1750),data.length,2);
 let peak=0;for(const x of mix)peak=Math.max(peak,Math.abs(x)/32768);
 const round=n=>+n.toFixed(4);
 const row={k,clips:words.length,seconds:round(data.length/16000),offset:begin,initial:round(best),all:round(total),last:round(end),peak:round(peak),text};
 rows.push(row);
 console.log(k,...Object.values(row).slice(1,-1));
 assert(mix.length/2+4>=data.length*3+begin,id+' truncated');
 assert(Math.min(total,best,end)>.48&&peak<.992,id+' missing voice in mix or clipping');
}
writeFileSync('Checks/'+bucket+'-speech.json',JSON.stringify(rows,null,2)+'\n');
