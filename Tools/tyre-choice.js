// Reproduce the shipping steering doublet through the actual controller, with
// the chosen tyre as a separate input. Track position alone is not yaw rate.
(()=>{
 const {init,race:r}=apex;
 function run(tyre,weather,speed=86,gas=1,boost=true,amp=2.3){
   init({introVersion:1,mode:'practice',quality:1,controls:{mode:'wheel',wheel:{manual:true,range:360,source:900,feedback:80}},options:{minutes:5,manual:true,track:'spa',weather,compound:tyre,tuning:{sim:true}}});
   r.state='running';r.time=60;r.count=0;const c=r.me;
   Object.assign(c,{s:1640,v:speed,x:0,aim:0,gear:7});c.rig.ratio=7;
   const dt=[.0086,.0135,.0064,.0093,.0186,.0102,.0089,.0124];
   const out={tyre,weather,speed,gas,boost,amp,beta:0,yawRate:0,def:0,front:0,sideG:0,ffb:0,off:false};
   for(let i=0;i<414;i++){
     const p=Math.max(0,Math.min(1,(i-80)/240));
     const wheel=amp/450*Math.sin(2*Math.PI*p)*Math.cos(4*Math.PI*p);
     const f=JSON.parse(apexFrame(JSON.stringify({dt:dt[i%8],gas,wheel,wheelConnected:true,boost:boost&&i>=89&&i<274})));
     out.def=Math.max(out.def,Math.abs(f.cars[0].x));
     out.beta=Math.max(out.beta,Math.abs(Math.atan2(c.lateral,c.v)*180/Math.PI));
     out.yawRate=Math.max(out.yawRate,Math.abs(c.rate)*180/Math.PI);
     out.front=Math.max(out.front,Math.abs(c.angle)*180/Math.PI);
     out.sideG=Math.max(out.sideG,Math.abs(c.latAcc)/9.81);
     if(i>=2)out.ffb+=f.feedback?.coefficient||0;
     if(c.off||c.blocked){out.off=true;break}
   }
   out.ffb/=412;out.endRate=c.rate*180/Math.PI;out.heading=c.yaw*180/Math.PI;out.endDistance=c.s;
   return out;
 }
 const matched=[];
 for(const speed of [35,48,57,66,72,80,86,94])for(const [tyre,weather] of [['medium','clear'],['wet','rain'],['inter','drizzle']]){
    const test=run(tyre,weather,speed);
    if(test.off||test.def>=5||Math.abs(test.endRate)>.02||test.beta>.6||test.ffb<=.1||!Number.isFinite(test.endRate))throw Error('unexpected response '+JSON.stringify(test));
    matched.push(test);
 }
 const mismatch=run('medium','rain'),noBoost=run('medium','rain',86,1,false);
 const neutral=run('medium','rain',86,1,true,0),reduced=run('medium','rain',86,.76);
 const dry=matched.find(x=>x.weather==='clear'&&x.speed===86);
 const wet=matched.find(x=>x.weather==='rain'&&x.speed===86);
 if(mismatch.off||mismatch.def<=wet.def||mismatch.ffb>=wet.ffb||
   noBoost.def>=mismatch.def||reduced.def>=noBoost.def||neutral.yawRate>1e-7||
   Math.abs(mismatch.endRate)>=mismatch.yawRate*.12)throw Error('grip changes or centring response missing');
 return JSON.stringify({matched,dry,wet,mismatch,noBoost,reduced,neutral,legacyLimit:5,legacyPass:mismatch.def<5});
})()
