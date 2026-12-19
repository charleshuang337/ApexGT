// Read the engine's actual car and camera transforms. A spike in frame displacement
// divided by elapsed seconds must not be hidden by a good average frame time.
import {fileURLToPath} from 'node:url';
import {readFileSync,writeFileSync,existsSync,copyFileSync,statSync} from 'node:fs';
process.chdir(fileURLToPath(new URL('../Checks',import.meta.url)));
const mode=process.argv[2]||'after',report=[];
const rms=a=>Math.sqrt(a.reduce((s,t)=>s+t*t,0)/a.length);
const percentile=(a,k)=>a.slice().sort((x,y)=>x-y)[Math.floor((a.length-1)*k)];
const failures=[];
const bucket=process.argv.find(k=>k.startsWith('--bucket='))?.slice(9);
if(bucket&&!/^[A-Za-z0-9_-]+$/.test(bucket))throw Error('Invalid bucket');
const charts=['motion','motion90','motionbank','motionhill','motionlive'];
if(process.argv.includes('--wheel'))charts.push('motionrack','motionrackwet');
for(const name of charts){
  const prefix=bucket?bucket+'/Checks/':'';
  const file=prefix+name+'.csv';
  if(bucket&&Math.abs(statSync(file).mtimeMs-statSync(prefix+name+'.png').mtimeMs)>5000)throw Error('Stale trace '+file);
  if(!existsSync(file))throw Error('No trace for '+name);
  const save=name+'-'+mode+'.csv';
  if(mode!=='before'||!existsSync(save))copyFileSync(file,save);
  const rows=readFileSync(save,'utf8').trim().split(/\r?\n/);
  const header=rows.shift().trim().split(',');
  const list=rows.map(l=>Object.fromEntries(l.split(',').map((v,i)=>[header[i],Number(v)])));
  const data=list.slice(15);
  let err=[],eye=[],fov=[],pitch=[],yaw=[],speed=[],dt=[],jolts=[],prevD=[0,0,0],axis=0;
  let freeze=0;
  for(let i=1;i<data.length;i++){
    let c=data[i],p=data[i-1],t=c.dt,v=.5*(c.speed_ms+p.speed_ms);
    const xyz=k=>['x','y','z'].map(a=>(c[k+a]-p[k+a])*.01/t);
    const diff=xyz('e'),step=xyz('c');
    if(i>2)jolts.push(Math.hypot(...diff.map((a,k)=>a-prevD[k])));
    prevD=diff;
    const pace=Math.hypot(...step),cameraSpeed=Math.hypot(...diff);
    if(pace<.1&&v>8)freeze++;
    err.push(Math.abs(pace/v-1));eye.push(Math.abs(cameraSpeed/v-1));speed.push(c.speed_ms*3.6);
    fov.push(Math.abs(c.hfov-p.hfov));pitch.push(Math.abs(c.pitch-p.pitch));
    yaw.push(Math.abs(((c.yaw-p.yaw+540)%360)-180));dt.push(c.actual_s*1000);
  }
  const row={name,frames:err.length,kmh:Math.round(percentile(speed,.5)),freeze,
    fps:Math.round(1000*dt.length/dt.reduce((a,b)=>a+b,0)),p95ms:percentile(dt,.95),
    carRMS:100*rms(err),eyeRMS:100*rms(eye),eyeP99:100*percentile(eye,.99),peakFOV:Math.max(...fov),
    pitchP99:percentile(pitch,.99),yawP99:percentile(yaw,.99),cameraJump99:percentile(jolts,.99)};
  for(const k in row)if(typeof row[k]==='number')row[k]=Number(row[k].toFixed(3));
  report.push(row);
  if(freeze||row.peakFOV>.6||row.eyeRMS>6||row.carRMS>3||row.cameraJump99>5.5)failures.push(name);
}
console.table(report);
writeFileSync('motion-'+mode+'.json',JSON.stringify(report,null,2));
if(failures.length){console.error('Motion discontinuities:',failures.join(', '));process.exitCode=1;}
