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
const values={coach:level(24,55),chapters:level(81,144),resume:level(168,206),cue:level(224,339),waiting:level(394,418),reply:level(443,695),tail:level(596,674),after:level(737,758),exit:level(786,803)};
console.table(values);
assert.equal((table.match(/^PASS  voice lesson /gm)||[]).length,9);
for(const k of ['coach','resume','cue','reply','tail'])assert.ok(values[k].rms>.008&&values[k].peak<.995,k+' in mix');
for(const k of ['chapters','waiting','after','exit'])assert.ok(values[k].peak<.002,k+' leak');
assert.ok(!/^(FAIL  |ERROR )/m.test(table));
writeFileSync('Checks/'+test+'-speech.json',JSON.stringify(values,null,2));
