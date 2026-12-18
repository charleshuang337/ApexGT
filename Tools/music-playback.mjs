// Read the PCM output of FMix before it reaches any system audio device.
import {readFileSync,writeFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const id=process.argv[2]||'Music200',folder='Checks/'+id+'/Checks/';
const log=readFileSync(folder+'run.txt','utf8');
const profile={},samples={};
function levels(data,a,b){
 let sq=0,peak=0,side=0,steps=0;
 const start=2*Math.round(a*48000),end=Math.min(data.length,2*Math.round(b*48000));
 for(let j=start;j<end;j+=2){
   const L=data[j]/32768,R=data[j+1]/32768;
   peak=Math.max(peak,Math.abs(L),Math.abs(R));side+=(L-R)**2;sq+=(L*L+R*R)*.5;
   if(j>start)steps=Math.max(steps,Math.abs(data[j]-data[j-2])/32768);
 }
 return {rms:Math.sqrt(sq/((end-start)*.5)),peak,side:Math.sqrt(side/((end-start)*.5)),maxStep:steps};
}
for(const name of ['menu','switch','race','duck','mute','off','end']){
 const stem='audiomusic'+name;
 const bytes=readFileSync(folder+stem+'.wav');
 assert.equal(bytes.toString('ascii',0,4),'RIFF');
 assert.equal(bytes.readUInt16LE(22),2);assert.equal(bytes.readUInt32LE(24),48000);
 assert.ok(bytes.length>465*3200);
 const data=new Int16Array(bytes.buffer,bytes.byteOffset+44,(bytes.length-44)/2);
 const reports=log.split(/\r?\n/).filter(s=>s.startsWith('PASS  '+stem+' frame=')).map(t=>Object.fromEntries(t.split(' ').slice(3).map(e=>e.split('='))));
 assert.equal(reports.length,6,stem+' decoder initialization');
 const summary=levels(data,.87,7.79);
 samples[name]=data;
 profile[name]={samples:data.length/2,...summary,reports};
 console.log(stem,profile[name].samples,summary);
 assert.ok(summary.peak<=.91,'clipping');
 if(['mute','off'].includes(name))assert.equal(summary.peak,0,'unexpected audio in silent menu');
 else assert.ok(summary.rms>.0014&&summary.side>.0001,'missing stereo material');
}
assert.ok(profile.duck.reports.some(t=>+t.duck<.39),'engineering speech did not duck music');
assert.equal(profile.menu.reports.at(-1).song,'dawn');
assert.equal(profile.end.reports.at(-1).song,'parade','natural transition');
assert.equal(profile.switch.reports.at(-1).song,'parade','manual switch');
const silent=levels(samples.switch,4.83,5.46);assert.ok(silent.rms<.00004);
assert.ok(levels(samples.switch,6.35,7.55).rms>.001);
assert.ok(profile.menu.maxStep<.35);
writeFileSync('Checks/'+id+'-music.json',JSON.stringify(profile,null,2));
console.log('Playback, mute, fade, natural transition and voice priority passed');
