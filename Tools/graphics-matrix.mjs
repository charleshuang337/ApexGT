import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';
import {readFileSync,writeFileSync} from 'node:fs';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const label=process.argv[2];
assert(/^[a-zA-Z0-9]+$/.test(label));
const dir=(process.argv.includes('--current')?'':'Intermediate/Soak240/')+'Checks/'+label+'/Checks/';
const log=readFileSync(dir+'run.txt','utf8');
const results=[];
for(const line of log.split(/\r?\n/)){
 const m=/^(diag499\w+) 1920x1080 OK /.exec(line);
 if(!m)continue;
 const id=m[1];
 const [head,...lines]=readFileSync(dir+id+'.csv','utf8').trim().split(/\r?\n/);
 const keys=head.split(',');
 const rows=lines.map(l=>Object.fromEntries(l.split(',').map((v,j)=>[keys[j],Number(v)])));
 const mean=k=>rows.reduce((a,r)=>a+r[k],0)/rows.length;
 const quant=(k,r)=>rows.map(v=>v[k]).sort((a,b)=>a-b)[Math.round((rows.length-1)*r)];
 assert(rows.length>=64&&rows[0].s===rows.at(-1).s,id);
 const q={id,wall:mean('wall'),p50:quant('wall',.5),p95:quant('wall',.95),fps:1000/mean('wall'),gpu:mean('gpu'),sim:mean('sim'),scene:mean('scene'),render:mean('render'),station:mean('s')%7004};
 results.push(q);
 console.log(q.id.padEnd(25),...['fps','wall','p50','p95','gpu','sim','scene','render','station'].map(k=>q[k].toFixed(2)));
}
assert(results.length>1);
writeFileSync('Checks/'+label+'.json',JSON.stringify(results,null,2)+'\n');
