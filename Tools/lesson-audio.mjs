// Windows mixer proof, using the same signed 16-bit audio that feeds the
// speaker. During chapter selection the race and all voice cursors freeze.
import {readFileSync,writeFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const test=process.argv[2]||'LessonSoundFinal220';
const folder='Checks/'+test+'/Checks/';
const table=readFileSync(folder+'run.txt','utf8');
const clip=readFileSync(folder+'audiolesson.wav');
assert.equal(clip.readUInt32LE(24),48000);
assert.equal(clip.readUInt16LE(22),2);
const level=(frame,last)=>{
 let peak=0,sum=0,n=0;
 for(let j=800*(frame-12);j<800*(last-12);j++){
   const x=clip.readInt16LE(44+j*4)/32768;
   peak=Math.max(peak,Math.abs(x));sum+=x*x;n++;
 }
 return {rms:+Math.sqrt(sum/n).toFixed(5),peak:+peak.toFixed(4)};
};
const span=table.match(/lesson reply samples=(\d+) endFrame=(\d+)/);
const end=span?Number(span[2]):0;
if(span)assert.equal(end,426+Math.ceil(Number(span[1])*3/800));
const values={coach:level(24,55),chapters:level(81,144),resume:level(168,206),cue:level(224,339),waiting:level(394,418),reply:level(443,695),tail:level(596,674),after:span?level(end+11,end+36):level(737,758),exit:span?level(end+62,end+78):level(786,803)};
console.table(values);
assert.equal((table.match(/^PASS  voice lesson /gm)||[]).length,span?10:9);
if(span){
 values.replySamples=Number(span[1]);values.end=end;
 values.lastWords=level(end-90,end-3);
 assert.ok(values.lastWords.rms>.008&&values.lastWords.peak<.995,'reply interrupted');
}
for(const k of ['coach','resume','cue','reply','tail'])assert.ok(values[k].rms>.008&&values[k].peak<.995,k+' in mix');
for(const k of ['chapters','waiting','after','exit'])assert.ok(values[k].peak<.002,k+' leak');
assert.ok(!/^(FAIL  |ERROR )/m.test(table));
if(span&&process.argv[3]==='--compare-250'){
 // The frozen Win64 tester exits the lesson while this now-longer reply
 // is still in progress. Confirm the early cut and the shared audible
 // samples independently of its old timing assertion.
 const previous=readFileSync('Checks/Speech250/Checks/audiolesson.wav');
 const log=readFileSync('Checks/Speech250/Checks/run.txt','utf8');
 const missed=log.split(/\r?\n/).filter(t=>t.startsWith('FAIL  '));
 assert.deepEqual(missed,['FAIL  voice lesson frame=742 engine=0.0000 play=1 samples=84266']);
 assert(log.includes('PASS  voice lesson frame=788 engine=0.0000 play=0 samples='+values.replySamples));
 assert.equal(values.replySamples,186524);
 const section=(buffer,i)=>buffer.readInt16LE(44+4*i)/32768;
 let xx=0,yy=0,xy=0,peak=0;
 for(let k=(442-12)*800;k<(770-12)*800;k++){
   const a=section(previous,k),b=section(clip,k);
   xx+=a*a;yy+=b*b;xy+=a*b;
 }
 for(let k=(786-12)*800;k<(803-12)*800;k++)peak=Math.max(peak,Math.abs(section(previous,k)));
 values.exitDuringReply={peak,correlation:xy/Math.sqrt(xx*yy)};
 assert(peak<.002&&values.exitDuringReply.correlation>.995,'check that the same sentence was stopped by the user');
 console.log('Win64 early exit',values.exitDuringReply);
}
writeFileSync('Checks/'+test+'-speech.json',JSON.stringify(values,null,2));
