(()=>{
 const r=apex.race;
 const rows=[];
 for(const heavy of [true,false]){
  apex.init({introVersion:1,mode:'race',quality:1,cam:0,controls:{mode:'keyboard'},options:{track:'spa',vehicle:'ferrari',opponents:heavy?2:3,laps:10,level:'pro',light:'night',weather:'dynamic',pattern:'front',compound:heavy?'inter':'medium',manual:false,wear:true,tuning:{sim:true}}});
  r.state='running';r.count=0;r.time=138.46;r.laps=[{time:111.92,sectors:[37,69,111.92]}];r.lapStart=111.92;
  r.cars.forEach((c,i)=>{Object.assign(c,{s:7004+[1541,1634,1450,1611][i],x:0,aim:0,v:59,lastLap:[111.92,113.25,110.67,112.42][i],lapMark:1,gear:5,rpm:9100});
   if(c.rig){c.rig.ratio=5;c.rig.rpm=9100}});
  if(heavy){
   r.time=.604*r.climate.duration;r.lapStart=r.time-27.6;
   r.laps=Array.from({length:6},()=>({time:111.92,sectors:[37,69,111.92]}));r.cars.forEach(c=>{c.s+=5*7004;c.lapMark=6});
  }
  r.step({gas:.41,steer:0,brake:0});
  if(!heavy)r.me.wheels.forEach(w=>w.wear=.487);
  const c=r.me,trace=[];
  let peak=0,first=null,minKmh=330;
  const actual=()=>3.6*Math.hypot(c.axial??c.v,c.lateral);
  for(let i=0;i<1560;i++){
    const v=actual(),prev=r.lastHit;
    r.step({gas:.56,steer:0,brake:0});
    const now=actual();
    if(prev!==r.lastHit&&!first)first={frame:i/2,before:v,after:now,nose:c.damage.nose,wing:c.damage.front};
    if(i%60===0||v-now>8)trace.push([i/2,now,c.v*3.6,c.s%7004,c.x,c.yaw,Number(c.blocked)]);
    minKmh=Math.min(minKmh,now);peak=Math.max(peak,v-now);
  }
  rows.push({heavy,first,peak,minimum:minKmh,end:actual(),state:r.state,trace});
 }
 for(const row of rows){
   if(row.first?.wing!==1||row.minimum<65||row.peak>92||row.trace.some(t=>t[6]!==0||!Number.isFinite(t[1])))throw Error('lost momentum or missed wing damage '+row.heavy);
 }
 return JSON.stringify({filmincidents:rows},(_,x)=>typeof x==='number'?+x.toFixed(4):x);
})()
