// Evaluate the desktop planner once at build time. Native code exposes this immutable blob
// to the VM at startup. The slices retain Float64 precision wherever the original did.
import {build} from 'esbuild';
import {readFileSync,writeFileSync,openSync,writeSync,closeSync,mkdirSync} from 'node:fs';
import {createRequire} from 'node:module';
import {fileURLToPath} from 'node:url';
import {resolve} from 'node:path';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
mkdirSync('Intermediate',{recursive:true});
await build({absWorkingDir:process.cwd(),platform:'node',bundle:true,format:'cjs',outfile:'Intermediate/native-plan.cjs',
  stdin:{contents:"export {envelope,levels} from './Simulation/race.js';export {planForModel} from './Simulation/sprint.js';export {vehicles} from './Simulation/vehicles.js';export {useCircuit} from './Simulation/track.js';",resolveDir:process.cwd()},
  plugins:[{name:'reference',setup(b){
    b.onLoad({filter:/[\\/]race\.js$/},({path})=>({contents:readFileSync(path,'utf8').replace('function envelope(level','export function envelope(level'),loader:'js'}));
  }}]});
const {envelope,levels,planForModel,vehicles,useCircuit}=createRequire(import.meta.url)(resolve('Intermediate/native-plan.cjs'));
const stream=openSync('Content/Drive/plans.bin','w'),ref={};
let index=0;
function put(a,Type){
  if(index%8){writeSync(stream,Buffer.alloc(8-index%8));index+=8-index%8}
  const t=Type.from(a);
  if(t.some(x=>!Number.isFinite(x)||x<0))throw Error('Invalid planned speed');
  writeSync(stream,Buffer.from(t.buffer));
  const begin=index;index+=t.byteLength;return begin;
}
for(const track of ['spa','sarthe','daytona']){
  useCircuit(track);
  for(const v of Object.values(vehicles)){
    for(const band of [1,.954,.86,.71,.52,.34]){
      const {speeds,time,brakingEnvelope}=planForModel(v,band);
      const offsets=[put(speeds,Float64Array),put(brakingEnvelope,Float64Array),time];
      for(const skill of ['easy','normal','pro'])offsets.push(put(envelope(levels[skill],v,band),Float32Array));
      if(v.category==='f1')offsets.push(put(envelope(levels.ace,v,band),Float32Array));
      ref[track+'/'+v.key+'/'+band]=offsets;
    }
  }
  console.log(track,Object.keys(ref).length,index);
}
closeSync(stream);
writeFileSync('Simulation/pace.json',JSON.stringify(ref));
