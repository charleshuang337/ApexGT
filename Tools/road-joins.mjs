// Detect transverse reflection seams across clear parts of both sides of
// the racing surface. Ignore the car, kerbs, sky and on-screen readouts.
import {readFileSync,writeFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import {createCanvas,loadImage} from '@napi-rs/canvas';
import assert from 'node:assert/strict';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const id=process.argv[2]||'Lab200B',ship=id.startsWith('v');
const folder=ship?'Previews/'+id+'/':'Checks/'+id+'/Checks/';
const log=readFileSync(ship?'Checks/'+id+'-bootstrap.txt':folder+'run.txt','utf8');
const names=[...new Set([...log.matchAll(/^(atmospastorm\w*|atmospa|atmosparain) \d+x\d+ OK /gm)].map(m=>m[1]))];
const g=createCanvas(1920,1080).getContext('2d'),all={};
for(const name of names){
 const im=await loadImage(folder+name+'.png');
 g.drawImage(im,0,0,1920,1080);const data=g.getImageData(0,0,1920,1080).data;
 const result=[];
 for(let y=655;y<845;y++){
   const samples=[],band=new Map();
   for(let x=0;x<1920;x+=2){
     if(x<249||x>=721&&x<=1199||x>1670)continue;
     const offset=4*(1920*(y-1)+x)+1;
     const value=data[offset+7680]-data[offset];samples.push(value);
     const block=Math.floor(x/96);band.set(block,(band.get(block)||0)+value);
   }
   samples.sort((a,b)=>a-b);
   const mid=samples[Math.floor(samples.length/2)];
   result.push({y,broad:+Math.max(...[...band.values()].map(v=>Math.abs(v)/48)).toFixed(3),median:mid,p25:samples[Math.floor(.25*samples.length)],p75:samples[Math.floor(.75*samples.length)],mean:+(samples.reduce((a,b)=>a+b,0)/samples.length).toFixed(3)});
 }
 result.sort((a,b)=>b.broad-a.broad);
 all[name]=result.slice(0,4);console.log(name,result[0]);
}
writeFileSync('Checks/'+id+'-road-joins.json',JSON.stringify(all,null,2));
if(process.argv.includes('--verify')){
 assert.ok(names.includes('atmospastorm'));
 assert.ok(all.atmospastorm[0].broad<7.5,'transverse reflection band');
}
