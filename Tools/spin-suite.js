// Rigid-body and collision regression checks through the actual race object.
(()=>{
 const r=apex.race,dt=apex.step,rad=Math.PI/180;
 const need=(v,label)=>{if(!v)throw Error('spin: '+label)};
 const input={gas:0,brake:0,steer:0,wheel:true,handwheel:0};
 const sample=(a=[],time=0,x={})=>JSON.parse(apexFrame(JSON.stringify({actions:a,dt:time,...x})));
 const road=c=>Math.hypot(c.axial??c.v,c.lateral||0);
 function begin({sim=false,vehicle='ferrari',beta=0,yaw=beta,rate=0,s=1440,x=0,kmh=235,opponents=0,damage=true,weather='clear',shift=true}={}){
   apex.init({mode:opponents?'race':'practice',introVersion:1,controls:{mode:'wheel',wheel:{manual:true,shift}},
      options:{vehicle,track:'spa',manual:true,weather,compound:'soft',opponents,damage,wear:true,laps:3,tuning:{sim,shift}}});
   r.state='running';r.time=30;r.count=0;
   const c=r.me;
   const v=kmh/3.6;
   Object.assign(c,{s,x,aim:x,v:v*Math.cos(beta*rad),lateral:-v*Math.sin(beta*rad),yaw:yaw*rad,rate,gear:5,rpm:10600});
   for(const t of c.wheels)t.temp=88;
   if(c.rig||c.box){const b=c.rig||c.box;b.ratio=Math.min(5,apex.spec(c).gears.length);b.rpm=10600}
   return c;
 }
 const summary={slides:[],walls:[],collisions:[],catches:[]};
 for(const sim of [false,true])for(const vehicle of ['ferrari','499p','gt86']){
   const c=begin({sim,vehicle,beta:76,rate:2.1});
   let peakLoss=0,prev=road(c),rearward=false;
   const initial=sample();
   need(Math.abs(initial.cars[0].v-prev)<.002,'wrong road speed entering spin '+initial.cars[0].v);
   let shown=initial.cars[0].v;
   for(let i=0;i<43;i++){
     r.step(input);const speed=road(c);
     need(!c.blocked&&!c.contact&&!c.retired&&Number.isFinite(speed),'clean sideways run '+vehicle);
     peakLoss=Math.max(peakLoss,(prev-speed)*3.6);prev=speed;
     if((c.axial??c.v)<0)rearward=true;
     if(i%6===0){
       const next=sample().cars[0];
       need(Math.abs(next.v-speed)<.02&&Math.abs(next.v-shown)<3.8,'HUD speed jump '+[next.v,speed,shown]);
       shown=next.v;
     }
   }
   need(peakLoss<2.0&&prev*3.6>181&&c.s-1440>17,'sideways inertia '+[vehicle,sim,peakLoss,prev*3.6,c.s]);
   need(rearward&&Math.abs(c.yaw)>Math.PI*.5,'natural rotation through 90 degrees '+vehicle);
   const f=sample();
   need(Math.abs(f.cars[0].v-prev)<.12,'speedometer uses speed across the ground');
   need(c.wheels.every(t=>Number.isFinite(t.spin+t.temp+t.load+t.usage)&&t.usage<=1.00001),'four contacts');
   summary.slides.push({vehicle,sim,kmh:prev*3.6,peakLoss,metres:c.s-1440,angle:c.yaw/rad});
 }
 for(const sim of [false,true]){
   for(const [key,opts,retained] of [
     ['brush',{x:10.19,kmh:268,yaw:5},.935],
     ['oblique',{x:9.33,kmh:226,yaw:31},.64],
     ['sideways',{x:9.05,kmh:248,beta:52,yaw:55,rate:1.27},.875]
   ]){
     const c=begin({sim,...opts});
     let before=road(c),struck=false,after=0;
     for(let j=0;j<19;j++){
       r.step(input);
       if(!struck&&c.contact>0){struck=true;after=road(c)}
       if(!struck)before=road(c);
       need(Math.abs(c.x)<11.6&&Number.isFinite(c.rate+c.v+c.x),'wall crossing '+key);
     }
     need(struck&&after>before*retained&&after<=before*1.002&&!c.blocked,key+' '+[sim,before,after,c.v,c.yaw]);
     summary.walls.push({key,sim,before,after});
   }
   const a=begin({sim,opponents:1,kmh:225,damage:false}),b=r.cars[1];
   Object.assign(b,{s:a.s+5.3,v:7,x:0,yaw:0,lateral:0,side:0,rate:0});
   const momentum=a.v+b.v,energy=a.v*a.v+b.v*b.v;
   r.collide(b,a);
   const sum=road(a)+road(b);
   need(a.v>25&&b.v>a.v&&Math.abs(sum-momentum)<.05&&a.v*a.v+b.v*b.v<energy,'rear-end momentum '+[a.v,b.v,momentum]);
   summary.collisions.push([sim,a.v,b.v,energy-a.v*a.v-b.v*b.v]);
   const hard=begin({sim,s:138,kmh:248});
   for(let i=0;i<450&&r.state==='running';i++)r.step({...input,gas:.5});
   need(hard.retired?.part==='车头'&&hard.damage.nose>=.9,'severe frontal retirement');
 }
 // Same controlled rear slip. Counter-steering is an explicit test driver,
 // never an automatic steering correction in the player model.
 for(const sim of [false,true]){
   const response=[];
   for(const delay of [0,30,180]){
     const c=begin({sim,s:1510,x:-1,kmh:178,beta:7,rate:1.1});
     let peak=0,stable=0,hit=false;
     for(let i=0;i<130;i++){
       const b=Math.atan2(c.lateral,Math.abs(c.axial??c.v))/rad;
       const steering=i<delay?0:Math.max(-1,Math.min(1,b*.12-c.rate*.62));
       r.step({...input,steer:steering,handwheel:steering*Math.PI});
       hit=!!(c.retired||c.contact>0);
       if(hit)break;
       peak=Math.max(peak,Math.abs(b));
       stable=Math.abs(b)<3&&Math.abs(c.rate)<.5?stable+1:0;
     }
     response.push({delay,hit,peak,stable,x:c.x});
   }
   need(!response[0].hit&&response[0].stable>25&&Math.abs(response[0].x)<7.55,'early correction '+JSON.stringify(response[0]));
   need(response.slice(1).every(q=>q.peak>22&&q.stable===0),'late catch should not straighten instantly '+JSON.stringify(response));
   summary.catches.push(response);
   const c=begin({sim,beta:76,rate:2.1});
   const snapshots=[];
   for(let i=0;i<40;i++){
      if(i===24)snapshots.push([c.s,c.x,c.axial,c.lateral,c.v,c.wheels[2].scrub]);
      r.step(input);
   }
   for(let i=0;i<5;i++)r.step({...input,rewind:true});
   const restored=r.me;
   need(JSON.stringify(snapshots[0])===JSON.stringify([restored.s,restored.x,restored.axial,restored.lateral,restored.v,restored.wheels[2].scrub]),'rewind across transverse slide');
   r.step(input);
   need(Number.isFinite(restored.v)&&restored.v>40&&restored.axial<0,'reverse body velocity preserved');
   r.recover();
   need(!r.me.v&&!r.me.slide&&r.me.axial==null&&r.me.lateral===0,'explicit reset clears vector');
   const hard=begin({sim,s:138,kmh:248});
   for(let i=0;i<450&&!hard.retired;i++)r.step({...input,gas:.5});
   const speed=road(hard);
   for(let i=0;i<70;i++){
     const prev=road(hard);r.step(input);
     need(road(hard)<=prev+.02&&Math.abs(road(hard)-hard.v)<.02,'retired velocity inconsistent '+[sim,prev,hard.v,road(hard)]);
   }
   need(road(hard)<speed,'retired car coast');
   for(let i=0;i<590;i++)r.step(input);
   need(r.state==='retired'&&road(hard)<.02,'retirement stopped '+[r.state,hard.v,road(hard)]);
 }
 return JSON.stringify(summary);
})()
