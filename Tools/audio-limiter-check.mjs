// Read the actual UE5 mix and the matching RPM/light log from a launcher's
// off-screen test, then compare the audible cut rate to its per-car setting.
import assert from 'node:assert/strict';
import {createHash} from 'node:crypto';
import {readFileSync,writeFileSync,existsSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const bucket=process.argv[2]||'EngineAudio240';
assert(/^[A-Za-z0-9_]+$/.test(bucket));
const dir='Checks/'+bucket+'/Checks/';
const read=s=>readFileSync(dir+s,'utf8');
const log=read('run.txt'),hash=data=>createHash('sha256').update(data).digest('hex');
const bank=JSON.parse(readFileSync(existsSync('Checks/limiter-bank-240.json')?'Checks/limiter-bank-240.json':'Simulation/limiter-map.json','utf8'));
const catalogue=JSON.parse(readFileSync('Content/Drive/limiter.json'));
const sounds=readFileSync('Content/Drive/limiter.pcm');
const proof=[];
assert.equal(Object.keys(bank).length,37);
const round=x=>+x.toFixed(4);
function analyse(buffer,first,last){
 assert.equal(buffer.toString('ascii',0,4),'RIFF');
 assert.equal(buffer.toString('ascii',8,12),'WAVE');
 assert.equal(buffer.readInt16LE(20),1);
 assert.equal(buffer.readInt16LE(22),2);
 assert.equal(buffer.readInt32LE(24),48000);
 assert.equal(buffer.readInt16LE(34),16);
 assert.equal(buffer.toString('ascii',36,40),'data');
 const frames=(buffer.length-44)/4;
 assert.equal(frames,193*800);
 const amp=[];let peak=0,rms=0,stereo=0,min=1;
 for(let j=0;j<frames;j+=120){
  let block=0;
  for(let i=j;i<Math.min(j+120,frames);i++){
    const a=buffer.readInt16LE(44+i*4)/32768,b=buffer.readInt16LE(46+i*4)/32768;
    peak=Math.max(peak,Math.abs(a),Math.abs(b));
    block+=(a*a+b*b)*.5;
    stereo+=(a-b)*(a-b);
  }
  rms+=block;
  if(j<frames-120)min=Math.min(min,Math.sqrt(block/120));
  if(j>=first*800&&j<last*800)amp.push(Math.sqrt(block/120));
 }
 const mean=amp.reduce((p,v)=>p+v,0)/amp.length;
 const envelope=amp.map((v,i)=>(v-mean)*(.5-.5*Math.cos(2*Math.PI*i/(amp.length-1))));
 let measured=0,contrast=0;
 for(let n=100;n<=420;n++){
    const hz=n/20,omega=2*Math.PI*hz/400;
    let x=0,y=0;
    for(let i=0;i<envelope.length;i++){x+=envelope[i]*Math.cos(i*omega);y+=envelope[i]*Math.sin(i*omega)}
    const strength=4*Math.hypot(x,y)/envelope.length/mean;
    if(strength>contrast){contrast=strength;measured=hz}
 }
 return {peak:round(peak),rms:round(Math.sqrt(rms/frames)),side:round(Math.sqrt(stereo/frames)),min:round(min),measured,contrast:round(contrast)};
}
for(const [key,source] of Object.entries(bank)){
 const name='audiolimit_'+key;
 const [offset,size,rate]=catalogue[key];
 assert.equal(hash(sounds.subarray(offset*2,(offset+size)*2)),source.sha256,key+' source');
 assert.equal(rate,source.rate);
 assert.equal(log.split('\n').filter(t=>t.startsWith('PASS  '+name+' ')).length,2);
 const [header,...data]=read(name+'.csv').trim().split(/\r?\n/);
 const rows=data.map(s=>Object.fromEntries(s.split(',').map((x,i)=>[header.split(',')[i],Number(x)])));
 assert.equal(rows.length,192);
 assert(rows.every((r,i)=>r.frame===i&&r.redline===source.redline&&Math.abs(r.cut-rate)<.001&&r.at<=r.target&&r.target<r.redline&&Math.abs(r.t-rows[0].t-i/60)<.00001));
 const first=rows.filter(r=>r.band===1),full=rows.filter(r=>r.band===2);
 const dark=first.filter(r=>!r.bright).length;
 const shift=rows.find(r=>r.gear===2).frame;
 const lit=full.filter((r,i)=>i&&r.bright!==full[i-1].bright).length;
 const onset=full[0].frame;
 const tail=full.at(-1).frame;
 const flash=lit*30/full.length;
 assert(first[0].frame<onset&&onset<shift&&shift<172&&full.length>60,key);
 assert(full.every(r=>r.rpm>=.991*r.redline)&&full.filter(r=>r.frame<140).every(r=>r.limit===1&&(r.frame<onset+2||r.gain>.98)),key);
 assert(rows.slice(140).every(r=>!r.limit&&r.gain<.011),key+' lift must silence the limiter before gear engages');
 assert(Math.abs(flash-5)<.52,key+' flash '+flash);
 assert(rows.slice(shift+4).every(r=>!r.limit&&!r.band&&r.gain<=.003)&&rows.at(-1).rpm<.8*source.redline,key+' after shift');
 const wav=readFileSync(dir+name+'.wav');
 const mix=analyse(wav,onset+4,tail-2);
 const result={key,gear:rows[0].gear,warning:first[0].frame,firstRpm:first[0].rpm,dark,onset,tail,shift,flash:round(flash),
  redline:source.redline,rate,...mix,hash:hash(wav)};
 proof.push(result);
 console.log(key,dark+'f',rate,mix.measured,mix.contrast,mix.rms,mix.peak,mix.min);
}
assert.equal(new Set(proof.map(v=>v.hash)).size,37);
for(const q of proof){
 assert(q.peak<.98&&q.rms>.06&&q.rms<.26&&q.min>.0002&&q.side>.0003,q.key+' missing or clipped audio');
 // The ignition clock follows RPM with a small, deliberate cyclic detune.
 assert(Math.abs(q.rate-q.measured)<.48&&q.contrast>.24,q.key+' missing limiter in rendered mix');
 assert(q.dark>=2&&q.onset-q.warning-q.dark>=3,q.key+' first shift lamp must go dark before full redline');
}
writeFileSync('Checks/'+bucket+'-limiter.json',JSON.stringify(proof,null,2)+'\n');
console.log('Verified',proof.length,'distinct 48 kHz stereo cuts, release, shift and both lamp stages');
