import {build} from 'esbuild';
import {fileURLToPath} from 'node:url';
import {readFileSync,writeFileSync,copyFileSync,mkdirSync,existsSync} from 'node:fs';
import {entries,series,drivers,vehicles} from '../Simulation/vehicles.js';
import {route,LEN,circuits,useCircuit} from '../Simulation/track.js';
import {surfaces,tyres} from '../Simulation/physics.js';
import {starPlan} from '../Simulation/optimal.js';
import {planForModel} from '../Simulation/sprint.js';

process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const dir='Content/Drive/';
mkdirSync(dir,{recursive:true});
const hubLayout={};
for(const key of Object.keys(vehicles)){
  const path=dir+'car_'+key+'.json';
  if(!existsSync(path))throw Error('Export '+key+' model before bundling');
  const {parts}=JSON.parse(readFileSync(path,'utf8'));
  hubLayout[key]=[0,1,2,3].map(i=>parts.find(p=>p.role==='wheel'+i).pivot.map(x=>Math.round(x*1000)/100000));
}
writeFileSync('Simulation/hubs.json',JSON.stringify(hubLayout,null,1));
const lapData={};
for(const row of readFileSync('Simulation/reference.csv','utf8').trim().split(/\r?\n/).slice(1)){
  const [track,model,coach,star]=row.split(',');
  lapData[track+'/'+model]=[+coach,+star];
}
const tracks=[],paths={};
for(const item of Object.values(circuits)){
  useCircuit(item.id);
  paths[item.id]=JSON.stringify(route.map(p=>[p.x,p.y,p.z,p.dx,p.dz,p.grade,p.bank]));
  for(const v of Object.values(vehicles)){
    lapData[item.id+'/'+v.key+'/drizzle']=[planForModel(v,'drizzle').time,starPlan(v,'drizzle').duration];
    lapData[item.id+'/'+v.key+'/rain']=[planForModel(v,'rain').time,starPlan(v,'rain').duration];
  }
  const rx=route.map(r=>r.x),rz=route.map(r=>r.z),x=Math.min(...rx),z=Math.min(...rz);
  const dx=Math.max(...rx)-x,dz=Math.max(...rz)-z;
  const norm=i=>[+(100*(rx[i]-x)/Math.max(dx,dz)).toFixed(4),+(100*(rz[i]-z)/Math.max(dx,dz)).toFixed(4)];
  const map=Array.from({length:360},(_,i)=>norm(Math.round(i*LEN/360)%LEN));
  tracks.push({...item,layout:map,w:dx/Math.max(dx,dz),h:dz/Math.max(dx,dz)});
}
const music=JSON.parse(readFileSync(dir+'Music/program.json','utf8'));
const catalog={music,tracks,series,groups:Object.keys(series),drivers,vehicles,arrays:Object.fromEntries(Object.entries(entries).map(([name,cars])=>[name,cars.map(c=>c.key)])),lapData,tyres,surfaces};
writeFileSync(dir+'catalog.json',JSON.stringify(catalog));
const spoken=readFileSync(dir+'voice.pcm'),inherited=spoken.subarray(0,5369420),extra=existsSync('Simulation/extra-voice.pcm')?readFileSync('Simulation/extra-voice.pcm'):spoken.subarray(5369420);
const clips=JSON.parse(readFileSync(dir+'voice.json','utf8'));
const edits=JSON.parse(readFileSync('Simulation/extra-voice.json','utf8').replace(/^\uFEFF/,''));
for(const [tag,[start,len]] of Object.entries(edits)){
 if(start<0||len<80||(start+len)*2>extra.length)throw Error('Bad voice '+tag);
 clips[tag]=[start+inherited.length/2,len];
}
writeFileSync(dir+'voice.pcm',Buffer.concat([inherited,extra]));
writeFileSync(dir+'voice.json',JSON.stringify(clips));
copyFileSync('Simulation/roads.json',dir+'roads.json');
const pace=JSON.parse(readFileSync('Simulation/pace.json','utf8'));
const result=await build({absWorkingDir:process.cwd(),entryPoints:['Tools/drive.mjs'],platform:'neutral',bundle:true,
 plugins:[{name:'native',setup(build){
   build.onLoad({filter:/[\\/]track\.js$/},({path})=>{
     const code=readFileSync(path,'utf8').replace('const samples=sampleRoute();',
       'const samples=JSON.parse(('+JSON.stringify(paths)+')[next.id]).map(([x,y,z,dx,dz,grade,bank])=>({x,y,z,dx,dz,grade,bank,k:0}));');
     return {contents:code,loader:'js'};
   });
 }}],
 target:'es2022',format:'iife',charset:'utf8',write:false,legalComments:'none',minifyWhitespace:true});
function makePace(index){
  return function(id,car,traction,len,level){
    const a=index[id+'/'+car+'/'+traction],data=globalThis.apexSpeedData;
    if(!a||!data)return;
    if(level==='ace')return {speeds:new Float64Array(data,a[0],len),brakingEnvelope:new Float64Array(data,a[1],len),time:a[2]};
    const at={easy:3,normal:4,pro:5,aceGrid:6}[level];
    if(at!==undefined&&a[at]!==undefined)return new Float32Array(data,a[at],len);
  };
}
writeFileSync(dir+'simulation.js','globalThis.apexPace=('+makePace.toString()+')('+JSON.stringify(pace)+');\\n'.replace('\\n','\n')+result.outputFiles[0].text);
console.log('ApexGT race logic:',result.outputFiles[0].text.length,'chars,',Object.keys(lapData).length,'dry/wet combinations');
