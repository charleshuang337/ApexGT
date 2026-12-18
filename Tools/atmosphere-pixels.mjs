import {createCanvas,loadImage} from '@napi-rs/canvas';
import {fileURLToPath} from 'node:url';
import {readFileSync,writeFileSync} from 'node:fs';
import assert from 'node:assert/strict';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const series=process.argv[2]||'Lab200B',ship=/^v\d/.test(series);
const root=ship?'Previews/'+series+'/':'Checks/'+series+'/Checks/';
const cap=createCanvas(960,540),ctx=cap.getContext('2d');
const labels=['atmospa','atmospalater','atmospacloud','atmospastorm','atmospadusk','atmosarthe','atmosarthedusk','atmodaytona','atmodaytonadusk','atmosparain'];
const data={},stats={};
async function capture(key){
 const im=await loadImage(root+key+'.png');assert.equal(im.width*9,im.height*16);
 ctx.drawImage(im,0,0,960,540);return ctx.getImageData(0,0,960,540).data;
}
for(const name of labels){
 const d=data[name]=await capture(name);
 let dark=0,hot=0,red=0,blue=0,q=0,s=0;
 for(let i=0;i<d.length;i+=4){
    const y=.213*d[i]+.715*d[i+1]+.072*d[i+2];s+=y;q+=y*y;
    dark+=y<2;hot+=y>253;red+=d[i];blue+=d[i+2];
 }
 const n=d.length/4,l=s/n;
 stats[name]={lum:+l.toFixed(2),spread:+Math.sqrt(q/n-l*l).toFixed(2),warm:+((red-blue)/n).toFixed(3),dark:+(dark/n).toFixed(4),hot:+(hot/n).toFixed(4)};
}
const gap=(a,b,low,high)=>{
 let changed=0,abs=0;
 for(let i=low*3840;i<high*3840;i+=4){
   const t=Math.abs(data[a][i]-data[b][i])+Math.abs(data[a][i+1]-data[b][i+1])+Math.abs(data[a][i+2]-data[b][i+2]);
   abs+=t;changed+=t>6;
 }
 return {mean:+(abs/((high-low)*2880)).toFixed(4),changed};
};
const drift=gap('atmospa','atmospalater',0,125),rain=gap('atmospastorm','atmosparain',12,243);
console.table(stats);console.log({drift,rain});
writeFileSync('Checks/'+series+'-sky.json',JSON.stringify({stats,drift,rain},null,2));
for(const [key,s] of Object.entries(stats))assert.ok(s.spread>18&&s.dark<.34&&s.hot<.14&&s.lum>20&&s.lum<220,key+' out of range');
for(const key of ['atmospa','atmosarthe','atmodaytona'])assert.ok(stats[key+'dusk'].warm>stats[key].warm+3,'sunset colour shift '+key);
assert.ok(drift.changed>200&&rain.changed>4000,'sky or weather did not update');
