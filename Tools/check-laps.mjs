import {readFileSync,writeFileSync,existsSync,mkdirSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import {execFileSync} from 'node:child_process';
import {createHash} from 'node:crypto';

process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const cat=JSON.parse(readFileSync('Content/Drive/catalog.json'));
const vm='Content/Drive/simulation.js';
mkdirSync('Checks',{recursive:true});
const light=process.argv.includes('--drizzle');
const series=light?'drizzle-laps':'laps';
const report=['track,car,weather,steps,web_seconds,desktop_seconds,error_ms,finish_kmh'];
const hash=createHash('sha256').update(readFileSync(vm)).digest('hex');
for(const track of cat.tracks){
  const tests=Object.keys(cat.vehicles).flatMap(key=>light?[['drizzle',key,cat.lapData[track.id+'/'+key+'/drizzle'][1]]]:[['clear',key,cat.lapData[track.id+'/'+key][1]],['rain',key,cat.lapData[track.id+'/'+key+'/rain'][1]]]);
  const file='Intermediate/'+series+'-'+track.id+'.js';
  writeFileSync(file,'('+suite.toString()+')('+JSON.stringify(track.id)+','+JSON.stringify(tests)+')');
  const output=execFileSync('Tools/probe.exe',[vm,file],{encoding:'utf8',maxBuffer:2048*1024});
  const rows=JSON.parse(output.trim().split('\n').at(-1));
  console.log(track.id,rows.length,'verified');
  report.push(...rows.map(row=>row.join(',')));
  writeFileSync('Checks/'+series+'-progress.csv',report.join('\n'));
}
if(report.length!==(light?112:223))throw Error('Not all vehicles finished');
writeFileSync('Checks/'+series+'.csv',report.join('\n')+'\n');
console.log((report.length-1)+' laps passed. SHA-256',hash);
function suite(track,tests){
  const rows=[],r=apex.race,neutral={gas:0,brake:0,steer:0};
  for(const [weather,vehicle,target] of tests){
    apex.init({options:{vehicle,track,weather}});apex.act('O');
    let tick=0;
    while(r.state==='running'&&tick<100000){r.step(neutral);tick++;}
    if(r.state!=='finished'||!Number.isFinite(r.me.finish)||Math.abs(r.me.finish-target)>.00051)
      throw Error(track+' '+vehicle+' finished '+r.me.finish+' expected '+target);
    const metrics=JSON.parse(apexFrame('{}'));
    if(!metrics.summary||metrics.recordSet||metrics.cars[0].vehicle!==vehicle)throw Error(vehicle+' bad classification');
    if(weather==='drizzle'&&(metrics.cars[0].compound!=='inter'||Math.abs(metrics.climate.water-.36)>.001))throw Error('bad I session');
    rows.push([track,vehicle,weather,tick,target,r.me.finish.toFixed(6),((r.me.finish-target)*1000).toFixed(3),(r.me.v*3.6).toFixed(2)]);
  }
  return JSON.stringify(rows);
}
