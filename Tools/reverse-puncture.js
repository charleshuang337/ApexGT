// A collapsed tyre must always dissipate energy, including when the chassis
// is facing backwards. Check the raw body velocity and local contact work.
(()=>{
 const r=apex.race;
 let reps=0,topGain=0,minLoss=Infinity;
 for(const sim of [false,true])for(const model of ['mustang','ferrari','499p','gt86']){
  for(const [track,station] of [['daytona',3670],['spa',1440]])for(const flats of [1,2,3,4])for(const ang of [0,0.14,-.10]){
   apex.init({introVersion:1,mode:'practice',options:{track,vehicle:model,weather:'clear',manual:true,wear:true,damage:true,compound:'soft',tuning:{sim}}});
   const c=r.me,v=48;
   r.time=40;r.state='running';r.count=0;
   Object.assign(c,{s:station,v,axial:-v*Math.cos(ang),lateral:v*Math.sin(ang),x:0,yaw:Math.PI+ang,gear:4,slide:true});
   c.wheels.forEach((t,i)=>{t.temp=85;t.flat=i<flats;t.wear=t.flat?1:.32});
   for(let i=0;i<55;i++){
     const before=c.v;
     r.step({gas:0,brake:1,steer:0});
     const rate=(c.v-before)*120;
     topGain=Math.max(topGain,rate);
     if(rate>1.6||!Number.isFinite(rate)||c.v>v+.01)throw Error('reverse runaway '+[model,sim,track,flats,ang,i,before,c.v,rate]);
     if(c.contact||c.retired)break;
   }
   minLoss=Math.min(minLoss,v-c.v);
   reps++;
  }
 }
 if(minLoss<.25)throw Error('not slowing under full brake '+minLoss);
 return JSON.stringify({reps,topGain,minLoss});
})()
