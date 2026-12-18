import {readFileSync,writeFileSync} from 'node:fs';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
process.chdir(fileURLToPath(new URL('../../',import.meta.url)));
const program=JSON.parse(readFileSync('Content/Drive/Music/program.json'));
const result={};
for(const t of program){
 const b=readFileSync('Intermediate/AudioLab/'+t.key+'.wav');
 assert.equal(b.toString('ascii',8,12),'WAVE');assert.equal(b.readUInt16LE(22),2);
 assert.equal(b.readUInt32LE(24),48000);assert.equal(b.length-44,4*t.samples);
 const values=new Int16Array(b.buffer,b.byteOffset+44,2*t.samples);
 const bars=Array.from({length:180},(_,i)=>{
  const a=Math.floor(i/180*t.samples)*2,z=Math.floor((i+1)/180*t.samples)*2;
  let sq=0,peak=0;
  for(let k=a;k<z;k++){const v=values[k]/32768;sq+=v*v;peak=Math.max(peak,Math.abs(v))}
  return .84*Math.sqrt(sq/(z-a))+.075*peak;
 });
 const max=Math.max(...bars);
 result[t.key]=bars.map(n=>Math.round(255*Math.pow(n/max,1.45)));
}
writeFileSync('Content/Drive/Music/levels.json',JSON.stringify(result));
console.log(program.length,'track envelopes,',Object.values(result).flat().length,'samples');
