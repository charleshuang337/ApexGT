// Regression: a constant-speed car must not alternate between motion and frozen frames
// when render frequency is not a divisor of the fixed 120 Hz race clock.
(()=>{
const output=[],bad=[];
const inspect=(fps,camera,driving)=>{
  apex.init({mode:'time',cam:camera,options:{manual:false,vehicle:'ferrari'}});
  const r=apex.race;
  if(driving){
    r.state='running';r.count=0;r.me.s=1450;r.me.v=90;r.time=19;
  }else{
    apex.act('O');while(r.me.s<1460)r.step({});
  }
  let old=null,total=0,count=0,still=0,worst=0,sum=0,avg=0;
  const start=r.time;
  for(let i=0;i<240;i++){
    const dt=fps>0?1/fps:[.0086,.0135,.0064,.0093,.0186,.0102,.0089,.0124][i%8];
    total+=dt;
    const f=JSON.parse(apexFrame(JSON.stringify({dt,gas:1,boost:true}))),c=f.cars[0];
    if(old&&i>4){
      let d=Math.hypot(...c.xyz.map((p,k)=>p-old.xyz[k]))/100;
      const expected=(old.v+c.v)*.5*dt;
      const error=Math.abs(d/expected-1);
      if(d<1e-4)still++;
      worst=Math.max(worst,error);sum+=error*error;avg+=c.v*3.6;count++;
    }
    old=c;
  }
  const label=(driving?'input':'star')+' '+fps+'Hz C'+camera;
  output.push([label,'km/h '+Math.round(avg/count),'frozen '+still,'rms '+(100*Math.sqrt(sum/count)).toFixed(2)+'%','max '+(100*worst).toFixed(2)+'%'].join('   '));
  if(still||worst>.035||Math.abs(r.time-start-total)>.00835)bad.push(label);
};
for(const hz of [60,75,90,120,144,0])inspect(hz,0,true);
for(const c of [0,1,2])inspect(0,c,false);
if(bad.length)throw Error(output.join('\n')+'\nFailed: '+bad.join(', '));
return output.join('\n');
})()
