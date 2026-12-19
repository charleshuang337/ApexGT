(()=>{
 const r=apex.race,dt=apex.step;
 let peak=0,reach=0;
 for(const worn of [.41,.54,.67,.79]){
  apex.init({mode:'qualifying',introVersion:1,options:{vehicle:'mustang',track:'daytona',opponents:7,wear:true,damage:true,manual:false,level:'pro',compound:'soft',tuning:{sim:true}}});
  apexFrame(JSON.stringify({actions:['prepare','modes','start']}));
  const c=r.me;
  for(const other of r.cars.slice(1)){other.finish=10;other.q.done=true}
  r.state='running';r.count=0;r.time=190;
  Object.assign(c,{s:4023*3-52,v:77.35,x:.2,aim:.1,gear:5,rpm:7650});
  Object.assign(c.q,{phase:'hot',line:3,began:137.7,best:52.35});
  c.wheels.forEach(w=>{w.temp=101;w.wear=worn;w.rollSpeed=77.35;});
  if(c.rig)c.rig.ratio=5;
  for(let i=0;i<780;i++){
    const decision=r.robot(c,dt);
    r.step({...decision,steer:0});
    peak=Math.max(peak,Math.abs(c.yaw));reach=Math.max(reach,Math.abs(c.x));
    if(c.retired||c.contact>0||Math.abs(c.yaw)>.35)throw Error('unstable hot to cool transition '+[worn,c.x,c.v,c.yaw,i,c.q.phase]);
  }
  if(c.q.phase!=='cool'||c.x> -2.25||c.v>68)throw Error('failed to yield '+[worn,c.x,c.v,c.q.phase]);
 }
 apex.init({mode:'qualifying',introVersion:1,options:{vehicle:'mustang',track:'daytona',opponents:7,wear:true,damage:true,manual:false,level:'normal',compound:'soft',tuning:{sim:true}}});
 apexFrame(JSON.stringify({actions:['prepare','modes','start']}));
 r.state='running';r.count=0;r.time=r.qual.end-54;
 const a=r.cars.at(-1);
 Object.assign(a,{s:5*4023+3462.7,x:1,v:71,aim:1,compound:'soft'});
 Object.assign(a.q,{phase:'hot',line:6,began:r.time-46,best:53,flyStart:5*4023});
 a.wheels.forEach(w=>{w.temp=94;w.wear=.796;w.flyWear=.606;w.rollSpeed=71});
 r.step({gas:0,steer:0,brake:0});
 if(!a.pit.stage)throw Error('AI about to start a late flyer with a failing soft set');
 return JSON.stringify({peak,reach,tyreThreat:true});
})()
